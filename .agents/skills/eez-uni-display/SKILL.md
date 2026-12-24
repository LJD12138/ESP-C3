---
name: eez-uni-display
description: EEZ Studio + LVGL + UniDisplay 显示任务架构约束与开发流程。当用户要求开发、修改、分析嵌入式显示任务（EEZ Studio 生成 UI 骨架）、新增页面或自绘组件、处理显示任务与其它任务交互、或将该显示架构移植到其他项目时使用。Do not use for 纯 LVGL 原生工程（无 EEZ/UniDisplay 骨架）或非显示类需求。
---

# EEZ Studio + UniDisplay 显示任务架构

参考实现：ESP-C3 工程 `Hardware\MD_Display` + `Middlewares\UniDisplay`（同构参考：HS800 APP 工程）。

## 1. 架构总览

显示任务 = **UniDisplay 调度核心（通用件）+ 项目显示模块（项目件）+ EEZ Studio 生成 UI（只读件）+ 用户自绘 UI（手写件）** 四部分协作。

```
其他任务 (Sys/Key/WiFi/Print/Update...)
   │  只允许: bDisp_PostEvent / vDisp_RequestPage / bDisp_Switch / bDisp_IsBacklightOn / bDisp_IsDisplayActive / vDisp_TickTimer
   ▼
显示任务外壳 md_display_task.c (FreeRTOS, 帧周期补偿等待)
   └─ usDisp_EnginePoll() 引擎 [uni_disp_core.c, 只含五步时序; 返回值=建议下次轮询间隔ms]
        1.快照指针获取 → 2.场景调度 → 3.事件分发 → 4.切页生命周期 → 5.显示门控渲染
             │              │                            │
      xxx_display_data.c   uni_disp_event.c         xxx_display_page_*.c
      (项目件: 快照+场景表)   (事件环形队列, 深度4)       (页面契约 DispPage_T 五回调)
             │                                            │
             └────────── 快照 p_data 逐层传入 ─────────────┤
                                                        │
                                            ┌────────────┴────────────┐
                                       eez_ui/ 只读              user_ui/ 手写
                                       (EEZ Studio 生成)         (自绘组件/动画)
   渲染出口(经项目 ops vFlush): ui_tick() → 自绘 ManualTick() → lv_timer_handler()
```

引擎按域拆分（2026-10-19）：`uni_disp_core`（五步时序+ops 注册/获取+事件默认处理）/ `uni_disp_scene`（场景状态机, 唯一导航权威）/ `uni_disp_nav`（页面注册表+页面表批量注册+导航）/ `uni_disp_power`（背光息屏+显示活动判定+强制刷新标志）/ `uni_disp_event`（事件队列）/ `uni_disp_page`（页面/场景/ops 契约头）。项目侧只实现一个 `DispOps_T` + 一张页面表。

通用性增强（2026-10-19）：① 容量宏均可被项目 board 头覆盖（`dispPAGE_REG_MAX`/`dispPAGE_STACK_DEPTH`/`dispEVT_QUEUE_DEPTH`）；② 断码屏极简形态裁剪开关 `boardDISP_SCENE_EN`/`boardDISP_NAV_STACK_EN`（置 0 裁掉场景状态机/页面栈，API 保留桩实现，页面源码零修改）；③ 页面上下文 `DispPage_T.pUser` + `pDisp_GetPageUser()`（模板页复用挂数据源）；④ 切页钩子 `DispOps_T.vOnPageSwitch`（LVGL 切屏动画挂点）；⑤ 事件溢出计数 `ulDisp_GetEventDropCnt()`（按键丢失定位）；⑥ `usDisp_EnginePoll()` 返回建议轮询间隔，显示任务直接用作帧节拍。

详细目录职责、设计依据、移植步骤见 [references/architecture.md](references/architecture.md)。

## 2. 硬性约束（红线，违反即返工）

1. **eez_ui/ 目录只读**：其内文件由 EEZ Studio 构建生成，再次构建会被整体覆盖。改 UI 只有两途径：
   - 改 EEZ Studio 工程（eez_project/）后重新构建生成；
   - 在 user_ui/ 用原生 LVGL API 写自绘代码。
   唯一例外：`eez_ui/vars.c`（Native 变量 get/set 实现，手写维护，不在 `.eez-project-build` 生成清单内）。
2. **LVGL 单上下文**：所有 LVGL API（含 `loadScreen`、控件操作）只能在显示任务上下文调用。其它任务一律经事件队列 / 页面请求 API 中转，禁止直接调页面回调和 LVGL。
3. **页面回调禁止阻塞**：vOnEnter/vOnUpdate/bOnEvent/vOnExit 在渲染主循环内执行，禁止 vTaskDelay、等待信号量、耗时循环。
4. **通用件零项目依赖**：UniDisplay 通用件（core/nav/power/scene/page/event）禁止 include 项目头或引用项目符号；对项目的全部访问（快照、渲染出口、背光、息屏参数、overlay、提示音、时基、临界区、默认帧周期）必须经 `DispOps_T`（`uni_disp_page.h` 定义）。项目侧只装配 `DispOps_T` + 页面表，通用件零修改。
5. **快照消费模式**：页面渲染链（page 回调 → user_ui 函数）只读帧快照 `p_data`，禁止直读其它任务的全局变量（`tSysInfo`/`tBms` 等）；数据需求通过扩展快照字段解决。
6. **帧周期下限**：页面 `usRefreshMs` 低于 20ms 会被引擎钳位（`dispFRAME_PERIOD_MIN_MS`）。
7. **快照原子性**：抓快照必须临界区保护多字节字段（如 64 位故障字）；低频量可临界区外经访问函数直读（显示任务单读者）。

## 3. 线程安全矩阵（API 调用规约，代码评审依据）

| 接口 | 允许调用上下文 | 机制 |
| :--- | :--- | :--- |
| bDisp_PostEvent | 任意任务（不建议 ISR） | 临界区入队 + 任务通知唤醒 |
| vDisp_RequestPage | 任意任务 | 目标页槽临界区写 + 通知唤醒 |
| vDisp_RequestPageEx | 任意任务 | 目标页+参数成对临界区写 + 通知唤醒 |
| bDisp_PagePush / bDisp_PagePop | 仅显示任务（页面回调内） | 页面栈操作，单上下文 |
| bDisp_PageCanPop | 仅显示任务 | 单读（栈顶单写） |
| ulDisp_GetNavParam | 仅显示任务（vOnEnter 内） | 单读（写者临界区） |
| pDisp_GetPageUser | 仅显示任务（页面回调内） | 单读（切页单写） |
| bDisp_Switch | 任意任务（禁止 ISR） | 内部状态临界区写 + 通知唤醒 |
| bDisp_IsBacklightOn | 任意任务 | 布尔量单读 |
| bDisp_IsDisplayActive | 任意任务 | 布尔量单读（背光或后端判定） |
| vDisp_TickTimer | 任意任务/软件定时器（禁止硬件 ISR） | 息屏 1S 周期递减（读侧临界区快照） |
| ulDisp_GetEventDropCnt | 任意任务 | 单调递增计数单读 |
| usDisp_EnginePoll | 仅显示任务 | 单上下文；返回建议下次轮询间隔 ms |
| usDisp_GetFramePeriod | 任意任务 | 单读（切页单写） |
| 页面五回调（含 bOnDone） | 仅显示任务（框架调用） | 单上下文 |

## 4. 项目操作集 `DispOps_T`（项目耦合唯一汇聚点）

项目在 `md_display_task.c` 装配一个 `static const DispOps_T`，经 `vDisp_CoreInit(&t_ops)` 一次注册；未赋值项使用框架默认行为：

| 字段 | 作用 | ESP-C3 实现 |
| :--- | :--- | :--- |
| pGetSnapshot | 返回项目持有的快照指针（框架不栈拷贝） | `pDisp_DataSnapshot()` |
| ucGetDevState | 快照 → 设备状态 | `ucDisp_DataGetDevState()` |
| eMapDevStateToScene | 状态 → 场景 | `eDisp_MapDevStateToScene()` |
| pGetSceneSteps | 场景 → 步骤表 | `pDisp_GetSceneSteps()` |
| ucSceneEntryStep | 场景入口步 | `ucDisp_SceneEntryStep()` |
| bAutoOffArmed | 哪些状态参与息屏倒计时 | `bDisp_DataAutoOffArmed()`（DS_WORK） |
| vFlush | 渲染输出一轮 | `vDisp_PortUiRefresh()`（ui_tick→自绘→lv_timer_handler） |
| vPostSwitchAudit | 切页完成后审计（NULL=跳过） | `vDisp_PortMemAudit()`（LVGL 水位/碎片率） |
| vOnPageSwitch | 切页钩子（OnExit 后/OnEnter 前，NULL=无） | 本工程 NULL；LVGL 项目可挂切屏动画 |
| vBacklight | 背光硬件开关 | `vDisp_PortSetBacklight()` |
| bDisplayActive | 显示是否活动（NULL=跟随背光） | TFT 置 NULL；断码屏可恒 true |
| ulGetTickMs | 毫秒时基（NULL=按帧周期累计驻留） | `ulDisp_PortGetTickMs()`（OS tick） |
| vEnterCritical / vExitCritical | 通用件临界区映射（NULL=空实现） | `vDisp_PortEnterCritical` / `vDisp_PortExitCritical` |
| usDefaultFramePeriodMs | 页面未声明周期/空页回退值（0=框架 50ms） | `boardDISP_REFRESH_TIME` |
| bOverlayActive | overlay 激活判定（项目可扩展任意快照条件） | 就绪 ∧ 设备状态==DS_ERR |
| eOverlayPage | overlay 页 ID | `PAGE_ID_FAULT` |
| usGetAutoOffTime | 持久化息屏时间（0=常亮） | `tAppMemParam.tDISP.usAutoOffTime` |
| vWakeTask | 任务唤醒钩子 | FreeRTOS 任务通知；裸机 NULL |
| vBeepOnLightOn | 常亮亮屏提示钩子 | `bBuz_Tweet(LONG_1)` |

页面注册改为 `vDisp_PageRegisterAll(S_apDispPages, count)`，新增页面只改页面表一行。`bDisp_PortIsSystemReady()` 属项目件内部判定，不再进入通用层。

## 5. 页面契约（DispPage_T）

```c
const DispPage_T G_tPageXxx =
{
    .ePageId     = PAGE_ID_XXX,
    .vOnEnter    = v_page_xxx_enter,    /* 进页: 加载 EEZ Screen/重置页面变量/启动重组件 */
    .vOnExit     = v_page_xxx_exit,     /* 退页: 停动画/清标志/存临时参数 */
    .vOnUpdate   = v_page_xxx_update,   /* 帧刷新: 依据 Snapshot 渲染; 周期=usRefreshMs */
    .bOnEvent    = b_page_xxx_event,    /* 事件: 返回 true=已消费, false=透传框架默认 */
    .bOnDone     = b_page_xxx_done,     /* (可选) 页面内在流程完成自报 (如动画走满); NULL=无自完成语义 */
    .usRefreshMs = 20,                  /* 0=框架默认(boardDISP_REFRESH_TIME), 下限20ms钳位 */
    .pUser       = NULL,                /* (可选) 页面上下文: 模板页复用时挂数据源/状态块, pDisp_GetPageUser 读取 */
};
```

步骤推进合成语义：场景步进条件 = 步骤 `bDone`（项目策略：快照/驻留）∧ 步骤页 `bOnDone`（页面自完成），**各自 NULL 视为满足，两者均 NULL 为常驻步**；驻留超时 `usMaxHoldMs` 兜底独立于完成条件。页面未注册时仅看 `bDone`。

生命周期要点：
- **vOnEnter**：① 若活动屏不对先 `vDisp_LoadScreen()`；② 需要首帧渲染数据时本地调 `vDisp_DataCaptureSnapshot(&t_snapshot)` 抓一份快照；③ 先刷新静态框架（`lv_refr_now(NULL)` 同步首帧，缩短切屏感知）；④ 再创建重组件（能量环/动画）；⑤ 需要亮屏时 `bDisp_Switch(ST_ON, false)`。
- **vOnUpdate(p_data, b_force)**：只读快照渲染，把 `p_data` 逐层传给 user_ui 更新函数；自绘更新内部用静态缓存比对，变化才写控件（减少脏区）。注意 `p_data` 可为 NULL（项目未提供快照或快照未就绪），页面须判空后渲染。
- **bOnEvent**：页面专属按键逻辑返回 true；通用行为（按键重置息屏）透传 return false。消费按键事件时需自行重置息屏倒计时。
- **vOnExit**：释放/停止本页动画与组件，复位"已初始化"标志。
- **bOnDone（可选）**：页面内在流程完成自报（如开机动画走满、关机提示音播完），场景步骤推进时与步骤 `bDone` 与合成；仅读页面自身 static 状态，禁止直读全局；动画类页面以此驱动步进而非额外导出全局查询函数。

## 6. 引擎轮询时序（usDisp_EnginePoll，优先级从高到低）

0. **返回值**：引擎返回建议下次轮询间隔 ms（当前页帧周期），显示任务直接用作帧节拍；事件/导航/背光请求经 `vWakeTask` 即时唤醒，不受该间隔限制。
1. **快照指针**：项目 `ops->pGetSnapshot()` 返回项目持有的快照，框架只读指针、不做栈拷贝；场景调度与渲染共用同一帧数据。设备状态经 `ucGetDevState` 提取一次，电源/场景两域共用。
2. **场景调度**（uni_disp_scene，唯一导航权威）：overlay 以电平每帧评估（激活条件由 `DispOps_T.bOverlayActive` 项目侧定义，如 DS_ERR；压入保存场景/步骤/页 ID/已驻留时间现场，弹出恢复现场；overlay 页未注册时自动忽略，避免主流程冻结）→ 场景边界仲裁（`DispOps_T.eMapDevStateToScene`，状态只在边界决定场景，场景内状态边沿无权直接切页；目标场景无有效步骤表不进入，`ucSceneEntryStep` 返回值越界自动钳位到 0）→ 步骤推进（步骤 `bDone` ∧ 步骤页 `bOnDone` 与合成——各自 NULL 视为满足、均 NULL 常驻，驻留超时 `usMaxHoldMs` 兜底，末步常驻）；驻留计时优先用 `DispOps_T.ulGetTickMs` 墙钟差值，未提供时退回按帧周期累计（名义时间，事件唤醒会加速累计，精度敏感项目应提供 tick）。overlay 期间主流程冻结（步进/驻留计时暂停，弹出后按已驻留时间恢复计时），事件分发与渲染不受影响。
3. **事件分发**：逐条出队，先给当前页 bOnEvent，未消费走框架默认（REQ_PAGE 调试后门、按键重置息屏）。队列深度 `dispEVT_QUEUE_DEPTH`（默认 4，可被 board 头覆盖），单帧最多 深度-1 条——事件风暴天然受限于队列容量；队满丢弃累计进 `ulDisp_GetEventDropCnt()`（按键没反应/事件丢失的首选观测点）。
4. **切页生命周期**（uni_disp_nav）：目标页 ≠ 当前页时 OnExit → `vOnPageSwitch` 钩子（ops 可选，LVGL 切屏动画挂点）→ OnEnter → 加载页面帧周期；发生切页由引擎置强制刷新。
5. **显示门控渲染**（uni_disp_power）：`bDisp_IsDisplayActive() || 强刷` 才渲染；显示后端由 `DispOps_T.vFlush` 输出（LVGL 为 `ui_tick()` → 自绘动画 ManualTick → `lv_timer_handler()`）；显示关闭边沿补一帧清显存。

导航语义（场景=流程权威，页面栈=页内返回链）：
- `vDisp_RequestPage`：显式导航，任意任务可调；不清页面栈，生产流程切换由场景调度负责；
- `vDisp_RequestPageEx`：带参显式导航，目标页 `vOnEnter` 内经 `ulDisp_GetNavParam()` 读取参数；
- `bDisp_PagePush(e_page, ul_param)`：页内钻取，当前页入栈后跳转目标页（仅显示任务，栈深 4）；
- `bDisp_PagePop(ul_result)`：弹栈返回父页，`ul_result` 经导航参数槽回传父页；空栈返回 false 由调用方兜底；
- 本工程用法：WORK → 天气/设置用 `bDisp_PagePush`，应用页返回/长按用 `bDisp_PagePop(1)`（结果 1 = 主页应用网格），空栈时退化为 `vDisp_RequestPageEx(PAGE_ID_WORK, 1)`；
- 故障抢占走场景 overlay（DS_ERR 电平评估），overlay 压入时清空页面栈，弹出时恢复故障前页面；故障恢复不再依赖 `DISP_EVT_FAULT_*` 事件。

## 7. 任务节拍（FreeRTOS）

- 显示活动（`bDisp_IsDisplayActive()`）：等待 = `usDisp_EnginePoll()` 返回帧周期 − 本帧已耗渲染时间（耗时补偿，已超时立刻进下一帧）；
- 显示关闭：2 秒低频心跳挂起（CPU 0%），靠任务通知提前唤醒；断码屏可经 `DispOps_T.bDisplayActive` 恒 true 保持常开；
- 大屏创建：EEZ 生成的大屏（如设置屏）对象数量大。80KB LVGL 池曾在设置屏创建末尾耗尽，`lv_obj_create` 返回 NULL 后命中 `LV_ASSERT_NULL` 的 `while(1)`，表现为显示任务卡死并触发 Task WDT。当前池提升到 96KB；`vDisp_Init()` 在息屏 INIT 阶段一次性预创建全部屏幕（避免首次进入卡顿），创建期间把显示任务临时降为 IDLE 同优先级（时间片轮转喂狗），完成后恢复；`vDisp_LoadScreen()` 仅保留惰性兜底。新增页面后必须查看 `lvgl before/after settings` 日志的 free/frag 水位；
- 息屏倒计时由外部 1S 定时器调 `vDisp_TickTimer()` 独立递减，与轮询次数解耦；仅 `DispOps_T.bAutoOffArmed` 判定通过的状态（本工程为 DS_WORK）参与递减；
- LVGL 时基：`lv_tick_set_cb(xTaskGetTickCount)` 复用 FreeRTOS 节拍，不用 lv_tick_inc 喂值。

## 8. 快照数据模式（项目件核心契约）

- `DispDataSnapshot_T` 首字段必须是 `ucDevState`（框架 opaque 契约），其余字段项目自定义；
- 数据需求三原则：多字节/一致性敏感字段在临界区内捕获；低频量临界区外经访问函数直读（单读者安全）；端口状态聚合为位图（激活位图稳态点亮 + 闪烁位图错误态，错误/保护态优先判闪烁）；
- 端口图标显隐统一由 `v_disp_apply_port_flags(p_data)` 从位图刷新（500ms 统一闪烁相位，多端口故障同步闪烁），不再按端口分散计时；
- user_ui 对外更新函数一律带 `const DispDataSnapshot_T *p_data` 入参并做 NULL 防御（如 `vDisp_UpdateDevParam(p_data)` / `bDisp_Main1DataUpdate(p_data)`）。

## 9. EEZ Studio 数据桥（变量绑定模式）

- EEZ 工程 Native 变量 → 生成 `vars.h` 的 `get_var_xxx/set_var_xxx` 声明 → 用户在 `vars.c` 手写实现（strncpy 带边界）。
- 数据流：页面/user_ui `set_var_xxx(字符串)` → `ui_tick()` 内 EEZ Flow 自动比对刷新绑定控件。
- EEZ Flow 做不了的效果（图标闪烁、可见性切换、复杂动画）在 user_ui 中直接操作 `objects.xxx` 控件对象实现。
- `ui_init()` 只能执行一次（G_bUiInitialized 防重，防 EEZ 屏幕对象重复创建）。

## 10. 开发 SOP

### A. 改 UI 布局/外观/加图片字体 → EEZ Studio
1. 打开 `eez_project/eez_project.eez-project`，修改设计（图片放 `eez_project/Image/`，字体放 `eez_project/fonts/`）；
2. EEZ Studio Build 生成到 `eez_ui/`（以 `.eez-project-build` 清单为准）；
3. 新增 Native 变量时补 `vars.c` 手写实现；
4. 将工程中生成的 `eez_ui` 文件加入构建工程编译。
   复杂界面可用 Node 脚本直接生成 EEZ 工程结构（参考 `eez_project/gen_eng_mode.js` 模式）。

### B. 新增自绘组件/动画 → user_ui/
1. 在 `user_ui/` 新建组件 c/h（对齐 c-code-templates 模板）；
2. 组件接口三件套：Init/SetMode(或 Update)/Stop(+ManualTick 若有动画)；
3. 数据一律从 `p_data` 快照入参获取，禁止直读业务全局变量；
4. 动画不依赖 LVGL 定时器时提供 `vXxx_ManualTick()`，在 `vDisp_UiRefresh()` 中统一驱动（保持单上下文）；
5. 页面 vOnEnter 启动、vOnExit 停止并复位初始化标志。

### C. 新增页面
1. 项目件 `md_display_data.h` 的页面/场景枚举（`MDPageId_E`/`MDSceneId_E`）增加 ID（`PAGE_ID_MAX` 哨兵保持最后且小于 `dispPAGE_REG_MAX`；通用件 `DispPageId_E`/`DispScene_E` 为 uint8_t opaque 类型，取值由项目件定义）；
2. EEZ Studio 加对应 Screen 并重新生成（或纯 user_ui 全屏组件）；
3. 新建 `md_display_page_xxx.c`：定义 `G_tPageXxx` 五回调（见第 5 节契约，`bOnDone` 可选）；
4. `md_display_task.h` 导出声明，在 `S_apDispPages[]` 页面表增加一行（`b_task_param_init()` 统一 `vDisp_PageRegisterAll`）；
5. 项目件场景表增加映射：`eDisp_MapDevStateToScene()` 状态→场景 + `pDisp_GetSceneSteps()` 步骤表 + `ucDisp_SceneEntryStep()` 入口步（页内钻取用 `bDisp_PagePush/bDisp_PagePop`，显式带参跳转用 `vDisp_RequestPageEx`）；
6. 条件编译页面用 `#if (boardXXX_EN)` 包裹注册与导出。

### D. 其它任务驱动显示
- 推事件：`bDisp_PostEvent(DISP_EVT_KEY_SHORT, key_id)` / `DISP_EVT_KEY_LONG` / `DISP_EVT_REQ_PAGE`（故障弹层由场景 overlay 以 DS_ERR 电平接管，无故障事件）；
- 请求切页：`vDisp_RequestPage(PAGE_ID_XXX)` / `vDisp_RequestPageEx(PAGE_ID_XXX, ul_param)`（任意任务安全）；
- 亮/息屏：`bDisp_Switch(ST_ON/ST_OFF/ST_TOGGLE, b_fore_en)`；
- 页面栈：`bDisp_PagePush/bDisp_PagePop/bDisp_PageCanPop/ulDisp_GetNavParam` 仅允许显示任务（页面回调/LVGL 事件回调）调用；
- 禁止：直接调页面回调、直接摸 LVGL 控件、直接写 UI 状态、在 ISR 中调 bDisp_Switch/vDisp_TickTimer。

### E. 移植到新项目
1. 拷贝通用件六文件（`Middlewares/UniDisplay/`：uni_disp_core/nav/power/scene/page/event）；通用件不 include 项目头；
2. 新建项目件目录（如 `Hardware/XX_Display/`），按模板实现：
   - `xx_display_iface.c/h`：引脚/SPI/控制器原语；
   - `lv_port_disp.c/h` + `xx_display_api.c/h`：LVGL 驱动注册、vDisp_Init/vDisp_UiRefresh；
   - `xx_display_data.c/h`：`DispDataSnapshot_T` 项目字段 + `pDisp_DataSnapshot`/`ucDisp_DataGetDevState` + 场景表；
   - `xx_display_task.c/h`：任务外壳（装配 `DispOps_T`、页面表、创建任务、绑定唤醒钩子）；
   - `xx_display_page_*.c`：各页面；
   - `uni_disp_port.c/h`：本工程位于 `Hardware/MD_Display/`，提供 OS 唤醒/时基/临界区/背光/overlay 等 `DispOps_T` 实现来源；
3. 断码屏项目：`DispOps_T.bDisplayActive` 返回 true、`vBacklight` 可为 NULL、`vFlush` 做段码影子差分写总线；`ulGetTickMs` 可 NULL（按帧周期累计）；极简形态可在 board 头置 `boardDISP_SCENE_EN 0` / `boardDISP_NAV_STACK_EN 0` 裁掉场景状态机/页面栈（API 保留桩实现），容量宏 `dispPAGE_REG_MAX`/`dispPAGE_STACK_DEPTH`/`dispEVT_QUEUE_DEPTH` 同处按需覆盖；
4. EEZ Studio 新建工程生成 `eez_ui/`，手写 `vars.c`；
5. board_config 配置：`boardDISPLAY_EN`、`boardDISP_REFRESH_TIME`、亮度、息屏时间等；
6. 定时任务挂 1S 节拍 `vDisp_TickTimer()`；系统初始化完成后置就绪标志（项目内部判定，作为场景退出条件）驱动场景切换。

详细移植清单与设计依据见 [references/architecture.md](references/architecture.md)。

## 11. 交付前检查清单

- [ ] 未修改 `eez_ui/` 任何文件（vars.c 除外）？
- [ ] 未修改 UniDisplay 通用件 core/nav/power/scene/page/event（项目耦合只进 `DispOps_T` + 页面表）？
- [ ] 渲染链只读快照 p_data，无直读其它任务全局变量？
- [ ] 新页面已注册且路由表/事件路径可达？
- [ ] 页面回调内无阻塞调用；vOnExit 释放动画资源？
- [ ] 页面 vOnEnter 创建的 LVGL 对象均在 vOnExit 配对删除（切页后内存审计无告警）？
- [ ] 自绘更新有静态缓存比对，避免每帧全量 set 产生脏区？
- [ ] usRefreshMs ≥ 20ms；息屏场景任务确实挂起？
- [ ] 字符串操作用 snprintf/strncpy（无 sprintf/strcpy）？
- [ ] 命名遵循工程规范（vDisp_/bDisp_/G_tPage 导出、static 小写下划线内部、快照字段带类型前缀）？
- [ ] 文件头注释、段落横幅、#endif 条件注释符合 c-code-templates？
