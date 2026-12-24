以下为您整理的《ESP-C3 系统设置与 WiFi 配网 UI 设计方案 v1.0》完整技术规格书。该文档与前文的「主页 UI 设计方案 v2.0」及「天气应用 UI 设计方案 v1.0」在架构、内存预算、EEZ Studio 控件命名和字库规划上完全对齐，可直接保存为 `ESP-C3 系统设置与 WiFi 配网 UI 设计方案（v1.0 · EEZ 主导 + 模块化扩展版）.md` 供嵌入式工程实现：

```markdown
# ESP-C3 系统设置与 WiFi 配网 UI 设计方案 v1.0（320×240 横屏 · EEZ Studio 主导 + 模块化扩展版）

| 项 | 值 |
|---|---|
| 文档类型 | UI 设计规格书（参数级，供 AI 与嵌入式工程师直接实现） |
| 目标硬件 | ST7789 320×240 SPI 屏（`dispTFT_WIDTH/HEIGHT`）+ FT6336U 电容触摸（`lv_port_indev.c`）[cite: 2, 3] |
| UI 框架 | LVGL 9.4（`managed_components/lvgl__lvgl`）[cite: 2, 3] |
| 调度架构 | UniDisplay（`Middlewares/UniDisplay` + `Hardware/MD_Display`）[cite: 2, 3] |
| 页面载体 | **新增页面 `PAGE_ID_APP_SETTINGS`（`md_display_page_settings.c`）**，在 `G_tPageWork` 主页2网格点击「设置」图标进入 |
| **交付形态** | **EEZ Studio 工程全面主导（SOP-A 规范路径）**：单 Screen `Main_Settings` 承载固定导航栏与 4 个子视图容器（通过 `LV_OBJ_FLAG_HIDDEN` 零开销切换）；复用既有共享样式与字体；`vars.c` 维护 5 个核心变量；`user_ui/` 负责子视图栈路由、固定 6 槽位 WiFi 列表复用渲染、软键盘事件拦截与 WiFi 异步消息投递 |
| EEZ 工程 | `Hardware/MD_Display/eez_esp_c3_project/esp_c3.eez-project`，**新增 Screen `Main_Settings`** |
| 组件复用 | **直接复用 EEZ 已有 User Widget**：`wifi_icom`（顶栏 5 阶信号柱）[cite: 2] |
| 设计来源 | `Docs/settings_app_ui_design_v1.0.html` |
| 设计日期 | 2026-10-18（v1.0 正式定稿版） |

> **架构设计准则**：严格遵循 `eez-uni-display SKILL.md` 的硬性红线要求[cite: 2]。`eez_ui/` 目录文件除 `vars.c` 外保持只读[cite: 2]；**严禁在 UI 页面回调中直接调用阻塞式 `esp_wifi_scan_start` 或 `esp_wifi_connect`**，所有网络操作通过非阻塞命令队列/事件接口下发给后台网络任务；页面只消费原子快照 `DispDataSnapshot_T`[cite: 2]；WiFi 列表采用**静态 6 槽位对象池**复用，杜绝运行时动态 `lv_obj_create/delete` 导致的内存碎片；**从根设置页返回主页时显式保持 Tile 1（主页2）上下文记忆**[cite: 2]。

---

## 1. 总体规格

### 1.1 基本参数

| 参数 | 值 | 说明 |
|---|---|---|
| 分辨率 | 320(H) × 240(V) 横屏 | RGB565，ST7789 驱动[cite: 2] |
| 页面载体 | EEZ Screen `Main_Settings`（生成 `SCREEN_ID_MAIN_SETTINGS` 与 `objects.main_settings`） | 单屏承载固定导航顶栏 + 多级子视图面板栈 |
| 子视图架构 | 固定导航栏（32px）+ 主视口容器（208px，内含 4 个互斥显隐的子 Panel） | `VIEW_HOME`（2×2设置首页）/ `VIEW_WIFI_LIST`（WiFi列表）/ `VIEW_WIFI_PWD`（密码软键盘）/ `VIEW_EXT_SUB`（扩展子页） |
| 为什么不用多 Screen | 单 Screen 内切换子 Panel 的 `HIDDEN` 标志耗时 `< 1ms`，且无需反复销毁/重建键盘对象 | 极大保护 ESP32-C3 宝贵的 11.7KB 极限空闲堆内存[cite: 2] |
| 交互触发 | A. 触控点击卡片/列表/软键盘 B. 顶栏返回按钮逐级回退 C. 实体按键短按/长按返回 | 顶栏返回按钮根据当前子视图栈深度自动切换返回目标 |
| 页面帧周期 | `usRefreshMs = 33`（30FPS） | 维持 UniDisplay 标准帧周期；触摸轮询 16ms 保证软键盘打字零漏键[cite: 2, 3] |

### 1.2 布局总骨架与三级子视图流转（320×240 像素严格对齐）

```text
(0,0)   ┌──────────────────────────────────────────────┐ (320,0)
│ [‹主页/设置]       系统设置        [•YF-Home] [wifi_icom]│ ← 顶栏 y=0..31（高32px，标题与返回文字随子视图动态切换）
(0,31)  ├──────────────────────────────────────────────┤ ← 1px 底边框分隔线（#343A44）
│ (0,32)┌────────────────────────────────────────────┐ │
│       │ [视图 0: panel_set_home] (2×2 可扩展网格)   │ │
│       │  ┌──────────────────┐  ┌──────────────────┐│ │
│       │  │ [WiFi]    已连接 │  │ [亮度]       75% ││ │ ← 第1行卡片 y=42..129 (panel内 y=10, 144×88)
│       │  │ 无线网络 (Wi-Fi) │  │ 显示与亮度       ││ │   水平间距 8px
│       │  │ YF-Home · 信号极佳 │  │ 背光调节·息屏时间││ │
│       │  └──────────────────┘  └──────────────────┘│ │
│       │  ┌──────────────────┐  ┌──────────────────┐│ │
│       │  │ [时钟]       NTP │  │ [芯片]      v2.0 ││ │ ← 第2行卡片 y=138..225 (panel内 y=106, 144×88)
│       │  │ 时间与地区       │  │ 关于本机         ││ │   底部留出 14px 边距
│       │  │ 北京 · 自动对时  │  │ ESP32-C3 · 20KB  ││ │
│       │  └──────────────────┘  └──────────────────┘│ │
│       ├────────────────────────────────────────────┤ │
│       │ [视图 1: panel_wifi_list] (搜索与选网)     │ │
│       │  ┌──────────────────────────────────────┐  │ │
│       │  │ [Switch:ON] Wi-Fi 已开启   [↻ 扫描网络]│  │ │ ← 控制栏 panel内 y=8..41 (296×34)
│       │  └──────────────────────────────────────┘  │ │
│       │  ┌──────────────────────────────────────┐  │ │
│       │  │ Signal YF-Home [2.4G] ✓已连接  -52dBm 🔒 │  │ │ ← 纵向滚动列表 panel内 y=48..195 (296×148)
│       │  ├──────────────────────────────────────┤  │ │   固定预分配 6 个槽位行 (每行 296×36, 间距 4px)
│       │  │ Signal ESP-Lab-2.4G [2.4G] -60dBm 🔒 │  │ │
│       │  └──────────────────────────────────────┘  │ │
│       ├────────────────────────────────────────────┤ │
│       │ [视图 2: panel_wifi_pwd] (密钥输入与键盘)  │ │
│       │  ┌──────────────────────────────────────┐  │ │
│       │  │ 连接至: ESP-Lab-2.4G   WPA2·需满8位  │  │ │ ← 输入框容器 panel内 y=4..65 (304×62)
│       │  │ [ ••••••••|          👁 ]   [ 连接 ] │  │ │   含 lv_textarea + 明文切换 + 连接按钮
│       │  └──────────────────────────────────────┘  │ │
│       │  ┌──────────────────────────────────────┐  │ │
│       │  │ 1  2  3  4  5  6  7  8  9  0         │  │ │ ← 紧凑型软键盘 panel内 y=70..202 (304×132)
│       │  │ q  w  e  r  t  y  u  i  o  p         │  │ │   LVGL 原生 lv_keyboard 定制样式
│       │  │ a  s  d  f  g  h  j  k  l  _         │  │ │
│       │  │ [A/a] z  x  c  v  b  n  m  [⌫] [OK]  │  │ │
│       │  └──────────────────────────────────────┘  │ │
(0,240) └──────────────────────────────────────────────┘

```

### 1.3 职责分工（EEZ Studio 主导 + user_ui 胶水层）

| 功能模块 | 归属 | 实现方式 |
| --- | --- | --- |
| 顶栏、2×2设置首页卡片、WiFi控制栏、6个WiFi列表项槽位、密码输入区、扩展页容器 | **EEZ Studio 工程** | 搭建于 `Main_Settings` Screen 下对应的 4 个子 Panel 中 |
| 顶栏信号柱条 (`wifi_icom`) | **EEZ Studio User Widget** | **直接复用既有 `wifi_icom` 组件**<br> |
| 卡片、列表项、按钮按压反馈（`PRESSED`） | **EEZ Studio 工程** | 复用共享样式 `st_home_cell` / `st_weather_btn`<br> |
| 软键盘 (`lv_keyboard`) 实例化与 Textarea 绑定 | **EEZ Studio 或 `user_ui` 初始化** | 绑定 `ta_wifi_pwd`，拦截 `LV_EVENT_READY` 触发连接 |
| 子视图栈切换（`VIEW_HOME` ⇄ `VIEW_WIFI_LIST` ⇄ `VIEW_WIFI_PWD`） | **user_ui（`settings_ui_ext.c`）** | 控制 4 个子 Panel 的 `LV_OBJ_FLAG_HIDDEN` 并同步顶栏标题 |
| WiFi 扫描列表渲染（6 槽位数据填充与多余槽位隐藏） | **user_ui（`settings_ui_ext.c`）** | 读取快照 `p_data->taWifiApList` 填充静态槽位，零动态内存分配 |
| 触发扫描、发起连接、NVS 保存密码、开关 WiFi | **后台网络模块（异步消息）** | UI 层调用非阻塞 API（如 `bWifiMgr_ReqScan()` / `bWifiMgr_ReqConnect()`） |

---

## 2. 全局设计参数

### 2.1 颜色表（与主页及天气页保持严格一致）

| 语义 | 颜色值 | 用途 |
| --- | --- | --- |
| 根背景 / 视口背景 | `#1B1E23` / `#20242B` | Screen 根背景 / 子视图容器背景

 |
| 顶栏背景 / 底边框 | `#262B33`（92% 不透明） / `#343A44` | 顶部导航条与 y=31 分隔线

 |
| 卡片 / 列表项默认背景与边框 | `#262B33` / `#3A414C`（1px） | 2×2 设置卡（圆角 12）、WiFi 控制栏（圆角 10）、WiFi 列表项（圆角 8）

 |
| 卡片 / 列表项按压背景与边框 | `#303742` / `#4C5669` | `PRESSED` 态视觉反馈

 |
| WiFi 已连接列表项高亮背景与边框 | `#1E2E2B` / `#4ADE80`（1px） | 当前已连接的热点行高亮 |
| 软键盘背景 / 按键默认背景 / 按键按下 | `#181B20` / `#262B33` / `#38BDF8` | `lv_keyboard` 底部托盘与按键样式 |
| 主文字 / 标题文字 | `#FFFFFF` / `#F8FAFC` | 顶栏标题、设置项名称、热点 SSID、输入框文字

 |
| 次要文字 / 辅助说明 | `#9CA3AF` / `#6B7280` | 卡片副标题、dBm 信号值、未连接提示

 |
| 主题强调色（WiFi/连接按钮/Switch开） | `#38BDF8`（天际蓝） | WiFi 图标、Switch 开启态、扫描按钮、连接按钮 |
| 成功/已连接色 | `#4ADE80`（翠绿） | 「已连接」徽章、顶栏在线胶囊、键盘 OK 键

 |
| 警告/待连接色 | `#FFB74D`（暖橙） | 密码不足 8 位提示、显示亮度图标、未连接徽章

 |

### 2.2 字体分配与增量字符集清单（基于主页+天气页字库继续扩充）

> [!IMPORTANT]
> **字库复用与增量原则**：在主页与天气页已有的 `home_cn_16` 和 `home_cn_12` 基础上，追加「设置中心与 WiFi 配网」所需的专属汉字，彻底避免新增字体文件：
> 
> 

| 字体名（EEZ） | 字号 | 用途 | **本次设置与 WiFi 页增量追加字符集（去重）** | 估算 Flash 增量 |
| --- | --- | --- | --- | --- |
| `home_cn_16` | 16px | 顶栏标题 | **`系统设置无线网络显示与亮度时间地区关于本机输入密列表`** (21字) | +2.1 KB |
| `home_cn_12` | 12px | 卡片标题、列表状态、按钮、提示语 | **`开启关闭扫描中发现个可用已保存密码点击连接开放需满位长度合规背光调节息屏自动本机硬件主控版本剩余堆内存安全请先打上开关正请求配网成功失败重试`** (58字) | +4.8 KB |
| `lv_font_montserrat_12` / `10` | 12/10px | WiFi SSID（英文/数字）、密码掩码、软键盘按键、`dBm`、`5G/2.4G` | *(LVGL 内置完整 ASCII 字库，支持所有英文/数字/符号 SSID 与密码输入)* | 0 KB |

* **总增量成本**：仅增加 **~6.9 KB Flash**，即可完整支撑整个设置中心、WiFi 配网提示与 3 个扩展子页面。

### 2.3 规范化静态小图标清单（`eez_esp_c3_project/Image/` · 已同步至 `_manifest.csv`）

| 符号名称 | 尺寸 | 颜色与说明 | 用途 | 状态 |
| --- | --- | --- | --- | --- |
| `ic_set_wifi` | 20×20 | 天际蓝 `#38BDF8` WiFi 扇形图标 | 设置首页「无线网络」卡片、WiFi 列表项左侧图标 | **已落盘** |
| `ic_set_display` | 20×20 | 暖橙 `#FFB74D` 太阳/亮度图标 | 设置首页「显示与亮度」卡片 | **已落盘** |
| `ic_set_time` | 20×20 | 紫罗兰 `#C4B5FD` 时钟图标 | 设置首页「时间与地区」卡片 | **已落盘** |
| `ic_set_about` | 20×20 | 浅灰 `#CBD5E1` 芯片图标 | 设置首页「关于本机」卡片 | **已落盘** |
| `ic_scan` | 16×16 | 天际蓝 `#38BDF8` 旋转刷新箭头 | 控制栏「扫描网络」按钮前置图标 | **已落盘** |
| `ic_lock` | 12×12 | 次要灰 `#9CA3AF` 挂锁图标 | WiFi 列表项右侧加密标识 | **已生成** |
| `ic_eye_open` | 14×14 | 次要灰 `#9CA3AF` 开眼图标 | 密码输入框明文显示状态 | **已生成** |
| `ic_eye_close` | 14×14 | 次要灰 `#9CA3AF` 闭眼/斜杠眼图标 | 密码输入框掩码隐藏状态 | **已生成** |
| `ic_back` | 16×16 | 白灰 `#E2E8F0` 左箭头图标 | 顶栏返回按钮前置图标 | **复用已有** |

---

## 3. EEZ Studio 控件树规格（Screen `Main_Settings`）

### 3.1 顶部固定导航栏（Screen 直接子对象，绝对坐标 `y = 0..31`）

| 对象名 | EEZ 控件 | 坐标 (x,y) | 尺寸 | 样式与属性 | 动态来源 / 事件 |
| --- | --- | --- | --- | --- | --- |
| `settings_nav_bar` | Container | (0, 0) | 320×32 | 背景 `#262B33`、底边 1px `#343A44` | 静态顶栏容器 |
| `btn_settings_back` | Panel | (6, 4) | 50×24 | 圆角 6、背景 `rgba(255,255,255,0.06)`、按压变深 | 点击触发 `prv_vNavBackClickCb`（按视图深度回退） |
| `lbl_set_back_txt` | Label | (10, 7) | 42×16 | `ui_font_home_cn_12`、`#E2E8F0` | 绑定变量 `settings_back_label`（`"‹ 主页"` / `"‹ 设置"` / `"‹ 列表"`） |
| `lbl_settings_title` | Label | (68, 6) | 136×20 | `ui_font_home_cn_16`、`#FFFFFF`、居中对齐 | 绑定变量 `settings_nav_title`（`"系统设置"` / `"无线网络"` 等），水平区间 x=68..204，不遮挡右侧胶囊 |
| `pill_wifi_status` | Container | (208, 7) | 64×18 | 圆角 9、背景 `rgba(74,222,128,0.12)` | 顶栏当前 WiFi 状态胶囊 (x=208..272)，安全避开标题 |
| `lbl_top_wifi_ssid` | Label | (224, 8) | 44×16 | `ui_font_home_cn_12`、`#4ADE80`、溢出省略(`DOT`) | 绑定变量 `settings_top_ssid`（如 `"YF-Home"` / `"未连接"`） |
| *(嵌入 User Widget)* | `UserWidget: wifi_icom` | (276, 5) | 36×22 | 内部包含 `sig_bar_0` ~ `sig_bar_4` | **复用主页信号组件**，`user_ui` 统一设色

 |

---

### 3.2 视图 0：设置中心首页 `panel_set_home`（绝对坐标 `(0, 32)`，尺寸 `320×208`）

采用 **2×2 模块化网格架构**，每张卡片尺寸 `144×88`，水平间距 `8px`，垂直间距 `8px`：

| 卡片对象名 | 坐标(panel内) | 尺寸 | 图标底座 `(12,10)` 32×32 | 右上角徽章 `(94,12)` 38×16 | 主标题 `(12,46)` & 副标题 `(12,66)` | 点击动作 |
| --- | --- | --- | --- | --- | --- | --- |
| `card_set_wifi` | (12, 10) | 144×88 | `#223847` + `img_ic_set_wifi` | `badge_set_wifi`（绑定变量 `settings_wifi_badge`，如 `"已连接"`） | 「无线网络」+ 变量 `settings_wifi_sub`（`"YF-Home · 信号极佳"`） | 切入 `VIEW_WIFI_LIST` |
| `card_set_display` | (164, 10) | 144×88 | `#3D3226` + `img_ic_set_display` | 静态或绑定亮度 `"75%"` (`#FFB74D`) | 「显示与亮度」+ 静态「背光调节 · 息屏时间」 | 切入 `VIEW_EXT_SUB` (Display) |
| `card_set_time` | (12, 106) | 144×88 | `#2E2842` + `img_ic_set_time` | 静态 `"NTP"` (`#C4B5FD`) | 「时间与地区」+ 静态「北京(朝阳) · 自动对时」 | 切入 `VIEW_EXT_SUB` (Time) |
| `card_set_about` | (164, 106) | 144×88 | `#2C323D` + `img_ic_set_about` | 静态 `"v2.0"` (`#CBD5E1`) | 「关于本机」+ 静态「ESP32-C3 · 运行正常」 | 切入 `VIEW_EXT_SUB` (About) |

---

### 3.3 视图 1：Wi-Fi 搜索与列表页 `panel_wifi_list`（绝对坐标 `(0, 32)`，尺寸 `320×208`，默认 `HIDDEN`）

#### ① 顶部控制栏 `bar_wifi_ctrl`（panel 内坐标 `(12, 8)`，尺寸 `296×34`）

| 对象名 | EEZ 控件 | 坐标(栏内) | 尺寸 | 样式要点 | 交互与数据绑定 |
| --- | --- | --- | --- | --- | --- |
| `bar_wifi_ctrl` | Panel | (12, 8) | 296×34 | 背景 `#262B33`、边框 1px `#3A414C`、圆角 10 | 控制栏容器 |
| `sw_wifi_enable` | Switch | (10, 8) | 34×18 | 关闭背景 `#4B5563`，开启(`CHECKED`)背景 `#38BDF8` | `LV_EVENT_VALUE_CHANGED` 调 `bWifiMgr_SetEnable()` |
| `lbl_wifi_sw_state` | Label | (52, 9) | 96×16 | `ui_font_home_cn_12`、`#FFFFFF` | 随开关状态显示 `"Wi-Fi 已开启"` / `"Wi-Fi 已关闭"` |
| `btn_wifi_scan` | Button | (218, 6) | 68×22 | 圆角 6、背景 `rgba(56,189,248,0.14)`、边框 1px `#38BDF8` | 点击触发异步扫描 `bWifiMgr_ReqScan()` |
| `lbl_wifi_scan_txt` | Label | (0, 0) | 居中 | `ui_font_home_cn_12`、`#38BDF8` | 扫描中显示 `"扫描中..."`，平时显示 `"扫描网络"` |

#### ② 热点滚动列表容器 `list_wifi_aps`（panel 内坐标 `(12, 48)`，尺寸 `296×148`）

> **6 槽位静态对象池设计（防堆内存碎片）**：
> 在 EEZ Studio 中直接于 `list_wifi_aps`（开启 Flex Column 纵向排列，间距 `4px`，纵向可滚动）内部预创建 **6 个结构完全一致的列表项容器 `wifi_item_0` ~ `wifi_item_5**`（每项尺寸 `296×36`）：

| 槽位内子对象命名规范 (`i = 0..5`) | 控件类型 | 坐标(项内) | 尺寸 | 说明 |
| --- | --- | --- | --- | --- |
| `wifi_item_i` | Panel | Flex 自动排布 | 296×36 | 默认背景 `#262B33`，已连接态边框设 `#4ADE80`；若扫描结果 `< 6` 个，多余槽位設 `LV_OBJ_FLAG_HIDDEN` |
| `wifi_item_ic_i` | Image | (8, 8) | 20×20 | `img_ic_set_wifi` |
| `wifi_item_ssid_i` | Label | (34, 4) | 160×16 | `lv_font_montserrat_12`（兼容中英文可设 `home_cn_12`）、`#F8FAFC`、长名称自动截断(`LV_LABEL_LONG_DOT`) |
| `wifi_item_sub_i` | Label | (34, 20) | 160×14 | `ui_font_home_cn_12`；已连接显示 `"✓ 已连接 · 192.168.x.x"` (`#4ADE80`)，未连接显示 `"点击输入密码连接"` (`#6B7280`) |
| `wifi_item_rssi_i` | Label | (220, 11) | 48×14 | `lv_font_montserrat_10`、`#9CA3AF`、右对齐（如 `"-52dBm"`） |
| `wifi_item_lock_i` | Image | (274, 12) | 12×12 | `img_ic_lock`（开放网络则隐藏该锁图标） |

---

### 3.4 视图 2：Wi-Fi 密钥输入与软键盘页 `panel_wifi_pwd`（绝对坐标 `(0, 32)`，尺寸 `320×208`，默认 `HIDDEN`）

针对 `320×208` 视口高度，采用 **上输入框（62px）+ 下软键盘（132px）** 的紧凑黄金分割：

| 对象名 | EEZ 控件 | 坐标(panel内) | 尺寸 | 样式与属性 | 交互逻辑 |
| --- | --- | --- | --- | --- | --- |
| `box_pwd_header` | Panel | (8, 4) | 304×62 | 背景 `#262B33`、边框 1px `#3A414C`、圆角 8 | 顶部输入区容器 |
| `lbl_pwd_target` | Label | (8, 5) | 180×16 | `ui_font_home_cn_12`、`#38BDF8`、长文本截断 | 显示 `"连接至: <选中的SSID>"` |
| `lbl_pwd_hint` | Label | (192, 5) | 104×16 | `ui_font_home_cn_12`、`#9CA3AF`、右对齐 | 实时提示 `"需满8位 (x/8)"` 或 `"长度合规"` |
| `ta_wifi_pwd` | Textarea | (8, 26) | 228×28 | 背景 `#1B1E23`、边框 `#4C5669`、单行模式(`One line`)、密码模式(`Password mode = true`)、最大长度 63 | 接收软键盘输入；`LV_EVENT_VALUE_CHANGED` 校验长度 |
| `btn_pwd_eye` | Panel | (210, 30) | 20×20 | 透明背景，悬浮于 Textarea 右侧内边缘 | 点击切换 `lv_textarea_set_password_mode(ta, !is_pwd)` |
| `btn_pwd_connect` | Button | (242, 26) | 54×28 | 圆角 6、背景 `#38BDF8`、文字 `#0B0D10` | 点击触发 `prv_vTriggerWifiConnect()` |
| `lbl_pwd_conn_txt` | Label | 居中 | 40×16 | `ui_font_home_cn_12`、静态文本「连接」 | 静态文本 |
| `kb_wifi_pwd` | Keyboard | (8, 70) | 304×132 | 模式 `LV_KEYBOARD_MODE_TEXT_LOWER`，背景 `#181B20`，按键圆角 4 | 绑定 `ta_wifi_pwd`；按下键盘右下角 `OK` 键同样触发连接 |

---

### 3.5 视图 3：预留扩展模块通用容器 `panel_ext_sub`（绝对坐标 `(0, 32)`，尺寸 `320×208`，默认 `HIDDEN`）

为后续迭代「显示与亮度」、「时间与地区」、「关于本机」预留统一的子容器框架：

* **容器 `card_ext_body**`（panel 内坐标 `(12, 10)`，尺寸 `296×184`，圆角 12，背景 `#262B33`）：
* 内置 3 行标准配置槽位 `ext_row_0` ~ `ext_row_2`（每行高 `44px`）：
* 当从首页点击「显示与亮度」时：展示背光亮度 `lv_slider`（0~100% 实时调用 `vDisp_SetBacklightPwm()`）与自动息屏时长选择；
* 当从首页点击「关于本机」时：只读展示硬件型号 `ESP32-C3`、UI 版本 `LVGL 9.4 · EEZ v2.0` 以及实时空闲堆内存 `ulFreeHeapBytes`。



---

### 3.6 Native 变量清单（严格精简为 5 个核心变量）

| 序号 | 变量名 | 类型 | 默认初始值 | 绑定控件 | 说明 |
| --- | --- | --- | --- | --- | --- |
| 1 | `settings_nav_title` | string | `系统设置` | `lbl_settings_title` | 随子视图切换为 `"系统设置"` / `"无线网络"` / `"输入密钥"` |
| 2 | `settings_back_label` | string | `‹ 主页` | `lbl_set_back_txt` | 随子视图切换为 `"‹ 主页"` / `"‹ 设置"` / `"‹ 列表"` |
| 3 | `settings_top_ssid` | string | `YF-Home` | `lbl_top_wifi_ssid` | 顶栏右上角胶囊当前 SSID 或 `"未连接"` |
| 4 | `settings_wifi_badge` | string | `已连接` | `badge_set_wifi` | 设置首页 WiFi 卡片右上角状态 |
| 5 | `settings_wifi_sub` | string | `YF-Home · 信号极佳` | `card_set_wifi` 副标题 | 设置首页 WiFi 卡片底部详情描述 |

---

## 4. 状态机、软键盘与异步配网实现（`user_ui/settings_ui_ext.c`）

### 4.1 内部子视图路由栈（零内存开销切页）

```c
typedef enum {
    SET_VIEW_HOME = 0,      /* 0: 2x2 设置主菜单 */
    SET_VIEW_WIFI_LIST,     /* 1: WiFi 扫描与选网列表 */
    SET_VIEW_WIFI_PWD,      /* 2: WiFi 密码软键盘输入 */
    SET_VIEW_EXT_SUB,       /* 3: 预留扩展项子页 (亮度/时间/关于) */
} SettingsSubView_E;

static SettingsSubView_E s_eCurSubView = SET_VIEW_HOME;

void vSettingsUi_SwitchSubView(SettingsSubView_E e_target)
{
    s_eCurSubView = e_target;

    /* 1. 互斥显隐 4 个子面板 */
    lv_obj_UpdateFlag(objects.panel_set_home,  LV_OBJ_FLAG_HIDDEN, (e_target != SET_VIEW_HOME));
    lv_obj_UpdateFlag(objects.panel_wifi_list, LV_OBJ_FLAG_HIDDEN, (e_target != SET_VIEW_WIFI_LIST));
    lv_obj_UpdateFlag(objects.panel_wifi_pwd,  LV_OBJ_FLAG_HIDDEN, (e_target != SET_VIEW_WIFI_PWD));
    lv_obj_UpdateFlag(objects.panel_ext_sub,   LV_OBJ_FLAG_HIDDEN, (e_target != SET_VIEW_EXT_SUB));

    /* 2. 更新顶栏标题与返回按钮文案 */
    switch (e_target) {
        case SET_VIEW_HOME:
            set_var_settings_nav_title("系统设置");
            set_var_settings_back_label("‹ 主页");
            break;
        case SET_VIEW_WIFI_LIST:
            set_var_settings_nav_title("无线网络");
            set_var_settings_back_label("‹ 设置");
            break;
        case SET_VIEW_WIFI_PWD:
            set_var_settings_nav_title("输入密钥");
            set_var_settings_back_label("‹ 列表");
            lv_textarea_set_text(objects.ta_wifi_pwd, ""); /* 清空旧密码 */
            break;
        case SET_VIEW_EXT_SUB:
            set_var_settings_back_label("‹ 设置");
            break;
    }
}

```

### 4.2 顶栏返回按钮与实体按键逐级回退逻辑

在子视图中点击返回按钮时，优先回退上一级子视图；处于根视图 `SET_VIEW_HOME` 时，才退回主页2应用网格并保持 Tile 1 上下文记忆：

```c
void vSettingsUi_NavigateBack(void)
{
    if (s_eCurSubView == SET_VIEW_WIFI_PWD) {
        vSettingsUi_SwitchSubView(SET_VIEW_WIFI_LIST);
    } else if ((s_eCurSubView == SET_VIEW_WIFI_LIST) || (s_eCurSubView == SET_VIEW_EXT_SUB)) {
        vSettingsUi_SwitchSubView(SET_VIEW_HOME);
    } else {
        /* 处于根设置页：保持主页2 (Tile 1) 记忆并退回 WORK 页 */
        vHomeUi_RequestTile(1);
        vDisp_RequestPage(PAGE_ID_WORK);
    }
}

```

### 4.3 WiFi 密码校验与非阻塞连接请求

```c
static char s_saSelectedSsid[33] = {0};

static void prv_vTriggerWifiConnect(void)
{
    const char *pc_pwd = lv_textarea_get_text(objects.ta_wifi_pwd);
    size_t u_len = strlen(pc_pwd);

    /* WPA/WPA2 协议要求密码至少 8 位 */
    if (u_len < 8U) {
        lv_label_set_text(objects.lbl_pwd_hint, "密码需满8位!");
        lv_obj_set_style_text_color(objects.lbl_pwd_hint, lv_color_hex(0xFFB74D), 0);
        return;
    }

    /* 通过非阻塞队列向后台 WiFi 任务发送连接与 NVS 落盘指令 */
    bWifiMgr_ReqConnect(s_saSelectedSsid, pc_pwd);

    /* 切回 WiFi 列表页展示 "正在连接..." 状态 */
    vSettingsUi_SwitchSubView(SET_VIEW_WIFI_LIST);
}

```

---

## 5. 数据模型扩展与后台异步交互契约

### 5.1 快照结构体扩展（`Hardware/MD_Display/md_display_data.h`）

在 `DispDataSnapshot_T` 中追加轻量级 WiFi 扫描列表与连接状态字段：

```c
#define dispWIFI_MAX_SCAN_ITEMS     (6U)    /* UI 固定复用 6 个热点槽位 */

typedef enum {
    WIFI_CONN_IDLE = 0,
    WIFI_CONN_SCANNING,                     /* 正在扫描 */
    WIFI_CONN_CONNECTING,                   /* 正在握手获取 IP */
    WIFI_CONN_CONNECTED,                    /* 已成功连接 */
    WIFI_CONN_FAILED_AUTH,                  /* 密码错误或连接失败 */
} WifiConnState_E;

typedef struct {
    char    saSsid[33];                     /* 热点名称 (UTF-8) */
    int8_t  cRssi;                          /* 信号强度 dBm (-100 ~ 0) */
    bool    bSecure;                        /* true=加密(WPA2/WPA3), false=开放 */
    uint8_t ucAuthMode;                     /* 认证模式 (0=开放, 2=WPA, 3=WPA2, 4=WPA3 等) */
    bool    bConnected;                     /* 是否为当前已连接热点 */
} WifiApNode_T;

/* 追加于 DispDataSnapshot_T 内部: */
bool             bWifiEnabled;              /* WiFi 总开关状态 */
WifiConnState_E  eWifiState;                /* 当前状态机 */
uint8_t          ucWifiApCount;             /* 实际扫描到的有效热点数 (0~6) */
uint8_t          ucWifiListSeq;             /* 列表更新序列号 (变化时触发 UI 重绘列表) */
char             saLocalIp[16];             /* 当前获取到的 IPv4 地址，如 "192.168.1.108" */
WifiApNode_T     taWifiApList[dispWIFI_MAX_SCAN_ITEMS];

```

### 5.2 后台 WiFi 任务防 OOM 扫描与 NVS 存储规约

1. **限制底层扫描返回数量**：调用 `esp_wifi_scan_get_ap_records(&u_number, ta_records)` 时，将 `u_number` 严格限制为 `6`（按 RSSI 信号强度降序排列前 6 名），避免一次性分配几十个 `wifi_ap_record_t` 耗尽堆内存。
2. **NVS 凭证持久化**：当 `bWifiMgr_ReqConnect(ssid, pwd)` 连接成功并获取到 IP（`IP_EVENT_STA_GOT_IP`）后，后台任务自动将 `ssid` 与 `pwd` 写入 NVS（命名空间 `"wifi_cfg"`），下次开机自动重连。

---

## 6. 资源与内存核算

| 资源项 | 规划前现状（含天气页） | 本方案增量 | 规划后状态 | 评价与安全性 |
| --- | --- | --- | --- | --- |
| **SRAM 堆内存** | 剩余 ~20KB (最低 >10.5KB)

 | +0.3 KB (快照新增 6 条 AP 信息共 260B) | 剩余 >19.5KB (最低 >10.2KB) | **极度安全**（采用 6 槽位静态复用，零动态分配） |
| **Flash 增量** | 已含主页与天气页资产 | +6.9 KB (补充汉字) + 2.5 KB (6张小图标) | 约增加 9.4 KB Flash | **极度轻量**，占 4MB Flash 的 0.23% |
| **LVGL 对象开销** | `Main_Work` + `Main_Weather` | +1 Screen `Main_Settings` (~3.5KB) | 软键盘仅 1 个实例常驻复用 | 无频繁创建销毁抖动 |
| **触摸打字响应** | 16ms 快泵轮询 (`lv_port_indev`)

 | 软键盘纯本地事件响应 | 按键响应延迟 `< 20ms` | 打字跟手、无卡顿 |

---

## 7. SOP 实施步骤与交付核对清单

```mermaid
flowchart TD
    Step0["0. 准备设置页小图标\n(ic_set_wifi/display/time/about/lock/eye)"] --> Step1["1. 运行脚本向 esp_c3.eez-project 注入\nMain_Settings 4个子面板/增量字库/5个变量"]
    Step1 --> Step2["2. 执行 EEZ Studio Build\n生成 eez_ui 控件树代码"]
    Step2 --> Step3["3. 补齐 vars.c\n实现 5 个设置页 Native 变量 get/set"]
    Step3 --> Step4["4. 编写 settings_ui_ext 与 md_display_page_settings\n实现子视图栈切换、6槽位列表渲染与软键盘回调"]
    Step4 --> Step5["5. 对接后台 WiFi 异步队列与主页2设置图标入口\n绑定 app_cell_0 点击切入 PAGE_ID_APP_SETTINGS"]
    Step5 --> Step6["6. 真机烧录验证\n测试扫描、选网、软键盘输入密码、连接与返回记忆"]

```

### 交付前核对清单（Checklist）

* [ ] 主页2应用网格点击第 1 格「设置」图标（`app_cell_0`） 能平滑切入 `PAGE_ID_APP_SETTINGS`，从设置首页点击顶栏「‹ 主页」退回时**保持停留在主页2网格（Tile 1）**；


* [ ] 设置首页采用 2×2 模块化网格，「无线网络」功能完整可用，同时「显示与亮度」、「时间与地区」、「关于本机」已预留好通用扩展面板 `panel_ext_sub`；
* [ ] 点击「扫描网络」或切换 WiFi `lv_switch` 开关时，UI 线程无任何卡顿阻塞，全部通过异步消息交由后台任务执行；
* [ ] WiFi 热点列表采用 6 个预分配静态槽位（`wifi_item_0..5`）循环填充数据，滑动流畅且无动态内存碎片；
* [ ] 点击加密 WiFi 热点后切入密码输入视图，软键盘（`kb_wifi_pwd`）打字、大小写切换、退格、明文/掩码小眼睛切换全部正常工作；
* [ ] 密码少于 8 位时点击「连接」或键盘 `OK` 键有防呆拦截提示；满 8 位后正常发起连接并在成功后置顶显示绿色的 `"✓ 已连接"` 与 IP 地址；
* [ ] 真机 Monitor 监视器显示在整个扫描与配网过程中，系统剩余最小堆内存稳定维持在 10KB 安全线以上。



```

---

### 下一步协作建议
现在你已经同时拥有了 **HTML 交互原型**（`settings_app_ui_design_v1.0.html`）和 **参数级工程设计文档**（`ESP-C3 系统设置与 WiFi 配网 UI 设计方案 v1.0.md`）。接下来需要我为你编写 **`md_display_page_settings.c` 与 `settings_ui_ext.c` 的完整 C 语言实现代码**，还是先编写向 `esp_c3.eez-project` 自动注入 `Main_Settings` 控件树的 **Python 自动化构建脚本**？

```