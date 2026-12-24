# EEZ Studio + UniDisplay 显示任务架构详解

> 参考实现：ESP-C3 工程 `Hardware\MD_Display` + `Middlewares\UniDisplay`（同构参考：HS800 APP）。
> 本文档是 SKILL.md 的深度参考，含目录职责、设计依据、关键代码模式与移植清单。
> 架构版本：2026-10-19（通用件按域拆分 + `DispOps_T` 收敛 + 场景流程 + 页面栈/导航参数；
> 同日通用性增强：容量宏可覆盖 + 裁剪开关 `boardDISP_SCENE_EN`/`boardDISP_NAV_STACK_EN` + 页面上下文 `pUser` + 切页钩子 `vOnPageSwitch` + 事件溢出计数 + `usDisp_EnginePoll` 返回轮询间隔）。

## 1. 目录结构与职责

```
Middlewares/UniDisplay/                  # 通用件（跨项目复用；零项目依赖）
├── uni_disp_core.c/.h                   # 五步轮询引擎 + DispOps_T 注册/获取 + 事件默认处理
├── uni_disp_scene.c/.h                  # 场景状态机（唯一导航权威）
├── uni_disp_nav.c/.h                    # 页面注册表/页面表批量注册/导航/页面栈/导航参数
├── uni_disp_power.c/.h                  # 背光息屏/显示活动判定/强制刷新标志
├── uni_disp_event.c/.h                  # 事件总线：静态环形队列（深度 dispEVT_QUEUE_DEPTH，默认 4 可覆盖）+ 溢出计数
└── uni_disp_page.h                      # 页面/场景/DispOps_T 契约 + 通用哨兵/容量宏/裁剪开关（均可被 board 头覆盖）

Hardware/MD_Display/                     # 项目件（ESP-C3 业务）
├── uni_disp_port.c/.h                   # 项目适配原语：临界区/tick/任务唤醒/背光/overlay
├── md_display_task.c/.h                 # 任务外壳：DispOps_T 装配 + 页面表 + 任务创建
├── md_display_data.c/.h                 # 快照池 + 页面/场景枚举 + 场景步骤表
├── md_display_api.c/.h                  # vDisp_Init/LoadScreen/UiRefresh/UiPump
├── md_display_iface.c/.h                # 硬件接口：SPI/GPIO/ST7789 原语
├── lv_port_disp.c/.h + lv_port_indev.c/.h
├── md_display_err.c                     # 错误码轮显
├── md_display_page_*.c                  # 页面实现（init/boot/work/fault/closing/...）
├── eez_esp_c3_project/                  # EEZ Studio 设计源（人维护）
├── eez_ui/                              # EEZ Studio 生成件（只读，vars.c 例外）
└── user_ui/                             # 用户自绘件（手写，永不被覆盖）
```

## 2. 数据流

```
其他任务（Sys/Key/WiFi/Print/Update）
   │  bDisp_PostEvent / vDisp_RequestPage / vDisp_RequestPageEx / bDisp_Switch / vDisp_TickTimer
   ▼
md_display_task.c（FreeRTOS 任务，帧周期补偿等待）
   └─ usDisp_EnginePoll()（返回建议下次轮询间隔 ms，任务直接用作帧节拍）
        1. pDisp_DataSnapshot() 取项目常驻快照指针（设备状态提取一次，电源/场景共用）
        2. vDisp_SceneSchedule(p_snapshot, uc_dev_state) 场景调度（overlay → 场景边界 → 步骤推进）
        3. 事件分发（页面 bOnEvent → 框架默认；队满丢弃计 ulDisp_GetEventDropCnt）
        4. bDisp_NavApplySwitch()（OnExit → vOnPageSwitch 钩子 → OnEnter → 帧周期）
        5. bDisp_IsDisplayActive() || 强刷 → vOnUpdate + vFlush（port 渲染出口）
```

页面渲染链只读 `p_data` 快照；`vDisp_PortUiRefresh()` 内固定三步：`ui_tick()` → 自绘 `ManualTick()` → `lv_timer_handler()`。

## 3. 设计依据

| 设计决策 | 依据 |
| :--- | :--- |
| 通用件/项目件分离 + `DispOps_T` | core/nav/scene/power/event 只经 ops 访问项目资源，换产品零改通用件 |
| 快照指针而非栈拷贝 | 项目持有单份快照，框架只读指针；避免每帧大结构体入栈，帧内一致 |
| 事件队列 + 任务通知 | 其它任务不直接调页面回调；多生产者/单消费者，队列满返回 false |
| 场景状态机 | 状态只在场景边界决定流程（BOOT→WORK、CLOSING→SHUT_DOWN），页内状态边沿无权切页 |
| 页面栈 + 导航参数 | 页内多级钻取用 Push/Pop，结果经 `ul_result` 回传父页；场景边界/overlay 清栈 |
| overlay 电平评估 | 故障进入/退出按 `DS_ERR` 每帧电平判定，天然无事件边沿丢失，恢复后回到故障前页面 |
| 帧周期补偿等待 | 实际帧周期 = 页面声明值，扣除本帧渲染耗时，避免漂移 |
| 息屏 2s 心跳 + 通知唤醒 | 显示关闭后 CPU 占用归零，事件/亮屏可立即打断等待 |
| 1S TickTimer 独立计时 | 息屏倒计时与轮询次数解耦，仅 `bAutoOffArmed` 状态递减 |
| `lv_timer_handler` 单点调用 | LVGL 非线程安全，所有 LVGL 调用收敛到显示任务上下文 |
| 容量宏/裁剪开关 `#ifndef` 可覆盖 | 同一通用件服务断码屏与 TFT 多级 UI：容量按产品调，极简形态裁场景/页面栈省 RAM/Flash，API 桩实现保证页面源码零修改 |
| 事件溢出计数 | 队满丢弃从"静默"变可观测，`ulDisp_GetEventDropCnt()` 是按键丢失类问题的首选观测点 |
| 页面上下文 `pUser` | 同一页面模板（如列表页）挂不同数据源/状态块复用，框架 opaque 不解释 |
| 切页钩子 `vOnPageSwitch` | OnExit 后/OnEnter 前回调项目，TFT/LVGL 挂切屏动画，断码屏 NULL 零开销 |

## 4. 关键代码模式

### 4.1 任务初始化顺序（不可交换）

```c
s8 cDisp_TaskInit(void)
{
    vDisp_CoreInit(&tDispOps);                  /* 1. 注册项目 ops（同时复位各域） */
    vDisp_IfaceInit();                          /* 2. 显示接口引脚/时钟 */
    vDisp_PageRegisterAll(S_apDispPages, ...);  /* 3. 页面表批量注册 */
    xTaskCreate(vDisp_Task, ...);               /* 4. 创建显示任务 */
    vDisp_PortSetTaskHandle(tDispTaskHandler);  /* 5. 绑定唤醒钩子 */
}
```

### 4.2 项目操作集 `DispOps_T`

`md_display_task.c` 中的 `static const DispOps_T tDispOps` 是项目耦合唯一汇聚点，字段定义见 `uni_disp_page.h`。未赋值项使用框架默认行为（`bDisplayActive` 跟随背光、`ulGetTickMs` 按帧周期累计、`vBacklight` 空操作等）。

### 4.3 快照（项目持有）

```c
static DispDataSnapshot_T tDispSnapshot;

const DispDataSnapshot_T *pDisp_DataSnapshot(void)
{
    vDisp_DataCaptureSnapshot(&tDispSnapshot);  /* 临界区保护多字节字段 */
    return &tDispSnapshot;
}

uint8_t ucDisp_DataGetDevState(const DispDataSnapshot_T *p_snapshot)
{
    return (p_snapshot == NULL) ? dispDEV_STATE_NONE : p_snapshot->ucDevState;
}
```

### 4.4 场景步骤表（ESP-C3）

```c
static const DispFlowStep_T s_tScenePowerOn[] =
{
    {PAGE_ID_BOOT, b_flow_done_boot, 5000},  /* DS_WORK ∧ BOOT 页 bOnDone, 5s 兜底 */
    {PAGE_ID_WORK, NULL,            0},      /* 末步常驻 */
};

static const DispFlowStep_T s_tScenePowerOff[] =
{
    {PAGE_ID_CLOSING,   NULL, 1600},         /* 约 1.5s 关机画面 + 兜底 */
    {PAGE_ID_SHUT_DOWN, NULL, 0},
};
```

- `eDisp_MapDevStateToScene()`：未就绪→INIT；`DS_BOOTING/DS_WORK`→POWER_ON；`DS_CLOSING/DS_SHUT_DOWN`→POWER_OFF；`DS_UPDATE_MODE`→UPDATE；`DS_ERR`→NONE（overlay 接管）。
- `ucDisp_SceneEntryStep()`：POWER_ON 在非 `DS_BOOTING` 时直接从 WORK 步进入；POWER_OFF 在非 `DS_CLOSING` 时直接从 SHUT_DOWN 步进入。

### 4.5 页面契约与 `bOnDone`

```c
const DispPage_T G_tPageBoot =
{
    .ePageId     = PAGE_ID_BOOT,
    .vOnEnter    = v_page_boot_enter,
    .vOnExit     = v_page_boot_exit,
    .vOnUpdate   = v_page_boot_update,
    .bOnEvent    = b_page_boot_event,
    .bOnDone     = b_page_boot_done,   /* 进度条走满自报完成 */
    .usRefreshMs = 33,
};
```

步骤推进 = 步骤 `bDone` ∧ 页面 `bOnDone`（各自 NULL 视为满足，均 NULL 为常驻步），`usMaxHoldMs` 独立兜底。

### 4.6 页面栈与导航参数（本工程用法）

```c
/* HOME → 应用页：当前 WORK 入栈 */
if (!bDisp_PagePush(PAGE_ID_APP_WEATHER, 0U))
    vDisp_RequestPage(PAGE_ID_APP_WEATHER);

/* 应用页返回：弹栈并把结果 1 回传 WORK（1 = 主页应用网格） */
if (!bDisp_PagePop(1U))
    vDisp_RequestPageEx(PAGE_ID_WORK, 1U);

/* WORK vOnEnter：读取导航参数 */
if (ulDisp_GetNavParam() == 1U)
    vHomeUi_RequestTile(1U);
```

约束：Push/Pop/GetNavParam 仅显示任务（页面回调/LVGL 事件回调）可调；场景边界与 overlay 压入会清空页面栈。

### 4.7 故障 overlay

- `bDisp_PortIsOverlayActive()`：`bDisp_PortIsSystemReady() && ucDisp_DataDevState(p_snapshot) == DS_ERR`。
- `eDisp_PortGetOverlayPage()`：`PAGE_ID_FAULT`。
- overlay 压入保存（场景/步骤/当前页/已驻留时间），弹出恢复原页面；期间主流程驻留计时冻结，弹出后按已驻留时间恢复计时。
- 不再使用 `DISP_EVT_FAULT_POPUP/CLEAR`。

### 4.8 大屏创建与 Task WDT

EEZ 生成的设置屏对象数量大。80KB LVGL 池在设置屏创建末尾耗尽，`lv_obj_create` 返回 NULL 后，生成代码继续对 NULL 调 `lv_obj_set_pos`，命中 `LV_ASSERT_NULL` 的 `while(1)`，表现为显示任务卡死并触发 Task WDT（不是普通崩溃）。处理方式：

- LVGL 内置池提升到 96KB（`CONFIG_LV_MEM_SIZE_KILOBYTES=96`），保留约 94KB DRAM 给 WiFi/系统堆；
- `vDisp_Init()` 在息屏 INIT 阶段一次性 `ui_init()` + `create_screen_main_settings()`，避免首次进入设置页卡顿；
- 创建期间 `prv_ucUiCreateBegin()` 将显示任务临时降为 IDLE 同优先级（0），依赖时间片让 IDLE0 运行喂狗，结束后恢复原优先级（防超长创建饿死 IDLE0）；
- `vDisp_LoadScreen()` 中的创建仅作惰性兜底，正常路径不会触发；
- 打印 `lvgl before/after settings` 的 free/frag；新增页面后若空闲水位过低，优先拆屏/延迟创建，而不是继续放大内存池。

## 5. 板级配置

| 宏 | 作用 |
| :--- | :--- |
| `boardDISPLAY_EN` | 显示总开关 |
| `boardDISP_REFRESH_TIME` | 框架默认帧周期（TFT 50ms 起，页面按需声明） |
| `boardDISP_HIGH/LOW_LIGHT_VALUE` | 记忆参数默认亮度 |
| `boardDISP_OFF_TIME` | 默认自动息屏时间（0=常亮） |
| `boardUSE_OS` | OS/裸机 |
| `boardUPDATE` / `boardENG_MODE_EN` | 升级页/工程页条件编译 |
| `boardDISP_SCENE_EN` | 场景状态机使能（默认 1；断码屏极简形态置 0，裁掉场景/overlay 调度） |
| `boardDISP_NAV_STACK_EN` | 页面栈使能（默认 1；置 0 裁掉钻取返回链，Push/Pop/CanPop 恒 false） |
| `dispPAGE_REG_MAX` / `dispPAGE_STACK_DEPTH` / `dispEVT_QUEUE_DEPTH` | 页面注册表容量（默认 16）/ 页面栈深度（默认 4）/ 事件队列深度（默认 4），board 头可按产品覆盖 |

## 6. 移植清单

1. 拷贝通用件六文件（core/nav/power/scene/event/page），通用件不 include 项目头。
2. 项目侧装配 `DispOps_T` + 页面表，`vDisp_CoreInit(&tDispOps)` 一次注册。
3. 项目件实现：iface、lv_port、api、data、task、page_*；port 原语按平台实现。
4. 页面/场景枚举放项目数据头（`MDPageId_E`/`MDSceneId_E`），`PAGE_ID_MAX < dispPAGE_REG_MAX`。
5. 1S 定时器挂 `vDisp_TickTimer()`；系统就绪标志作为 INIT 场景退出条件。
6. 故障走 overlay（`DS_ERR`），页面栈用于页内钻取。

## 7. 已知限制与注意

- LVGL 内置内存池当前 96KB（`CONFIG_LV_MEM_SIZE_KILOBYTES`）。池耗尽时 `lv_obj_create` 返回 NULL，EEZ 生成代码继续对 NULL 调 `lv_obj_set_pos` 会命中 `LV_ASSERT_NULL` 的 `while(1)`，表现为显示任务卡死并触发 Task WDT，而不是普通崩溃。`vDisp_Init()` 会打印 `lvgl before/after settings` 的 free/frag，新增页面后必须关注该水位。
- 页面注册表默认 16 项（`dispPAGE_REG_MAX`，board 头可覆盖），新增页面需确认余量。
- 页面帧周期低于 20ms 会被钳位（`dispFRAME_PERIOD_MIN_MS`）。
- 场景是导航权威：WORK 必须是 POWER_ON 末步常驻，不要配置 `bDone/usMaxHoldMs`，否则会把用户从天气/设置页拉回。
- `vDisp_RequestPage` 不再清空页面栈；页面栈只用于页内返回链，场景边界/overlay 会清栈。
- `bDisp_PagePush` 无幂等去重；同帧重复点击可能重复入栈，业务侧可加点击防抖。目标页==当前页的自压栈已被框架拒绝（同页请求不触发 OnEnter，返回链会静默失效）。
- 场景鲁棒性：目标场景无有效步骤表不进入（防项目误配导航卡死）；`ucSceneEntryStep` 返回值越界自动钳位到 0。
- 无 tick 时基时驻留计时为名义时间：事件/导航唤醒使 EnginePoll 早于帧周期执行，驻留累计偏快；精度敏感项目必须提供 `DispOps_T.ulGetTickMs`。
- `eez_ui/` 只读（`vars.c` 除外），UI 改动必须走 EEZ Studio 或 `user_ui/`。
- 快照为项目单读者持有，禁止其它任务直接写；扩展字段一律加在 `DispDataSnapshot_T` 尾部。

## 8. 验证清单

- [ ] 上电 INIT→BOOT→WORK 正常，已处于 WORK 时不重复播放开机动画。
- [ ] WORK ↔ 天气/设置：进入压栈、返回弹栈、返回后停留在应用网格 Tile 1。
- [ ] `DS_ERR` 故障进入与恢复：overlay 压入/弹出，恢复故障前页面；页面栈被清理后返回兜底 WORK。
- [ ] 关机 CLOSING→SHUT_DOWN，1.5s 画面后息屏。
- [ ] 息屏后显示任务 CPU 归零，按键/事件可即时唤醒。
- [ ] 切页后 LVGL 内存审计无持续告警。
