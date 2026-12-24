# ESP-C3 天气应用 UI 设计方案 v1.1（320×240 横屏 · EEZ Studio 主导 + 双Tile全景预报版）

| 项 | 值 |
|---|---|
| 文档类型 | UI 设计规格书（参数级，供 AI 与嵌入式工程师直接实现） |
| 目标硬件 | ST7789 320×240 SPI 屏（`dispTFT_WIDTH/HEIGHT`）+ FT6336U 电容触摸（`lv_port_indev.c`） |
| UI 框架 | LVGL 9.4（`managed_components/lvgl__lvgl`） |
| 调度架构 | UniDisplay（`Middlewares/UniDisplay` + `Hardware/MD_Display`） |
| 页面载体 | **新增页面 `PAGE_ID_APP_WEATHER`（`md_display_page_weather.c`）**，在 `G_tPageWork` 主页2网格点击进入 |
| **交付形态** | **EEZ Studio 工程全面主导（SOP-A 规范路径）**：承担全部静态布局、卡片容器、共享样式（含 Pressed 态、圆角 8/10/12、深色质感 `#242831` / `#1B1E23`）、子集字体、静态图标、气象序列帧图集与 Native 变量绑定；`vars.c` 手写数据桥；`user_ui/` 仅保留最薄胶水层（Tileview 逻辑/手势指示点联动、信号格显隐、序列帧步进、动态徽章设色与返回主页事件监听） |
| EEZ 工程 | `Hardware/MD_Display/eez_esp_c3_project/esp_c3.eez-project`，**新增 Screen `Main_Weather`**（与 `Main_Work` 命名风格一致） |
| 组件复用 | **直接复用 EEZ 已有 User Widget**：`page_state`（底部翻页指示点）+ `wifi_icom`（顶栏 5 阶信号柱） |
| 设计来源 | [weather_app_ui_design_v1.0.html](file:///g:/2-User_Projects/11-ESP/ESP-C3/Docs/weather_app_ui_design_v1.0.html) |
| 设计日期 | 2026-10-19（v1.1 素材适配与规格完善定稿版） |

> **架构设计准则**：严格遵循 [eez-uni-display SKILL.md](file:///g:/2-User_Projects/11-ESP/ESP-C3/.agents/skills/eez-uni-display/SKILL.md) 的硬性红线要求。`eez_ui/` 目录文件除 `vars.c` 外保持只读；页面回调中无阻塞调用；通用调度核心（`Middlewares/UniDisplay`）零项目符号侵入；页面只消费原子快照 `DispDataSnapshot_T`；复用已有 8 态天气 8 帧序列图资源实现零 Flash 增量动效；**返回主页时显式保持 Tile 1 上下文记忆**。

---

## 1. 总体规格

### 1.1 基本参数

| 参数 | 值 | 说明 |
|---|---|---|
| 分辨率 | 320(H) × 240(V) 横屏 | RGB565，ST7789 驱动 |
| 页面载体 | EEZ Screen `Main_Weather`（生成 `SCREEN_ID_MAIN_WEATHER` 与 `objects.main_weather`） | 单屏承载固定导航顶栏 + 双 Tile 视口 + 底部悬浮指示点 |
| 页面结构 | 固定导航栏（32px）+ `weather_tileview`（208px，双 Tile）+ 底部悬浮指示点 | Tile 0（今日核心气象与微矩阵）/ Tile 1（逐时趋势与3日预报） |
| 交互触发 | A. 手势滑动（Tileview 原生左右横滑） B. 顶部 [主页] 按钮返回 C. 实体按键短按切Tile/长按返回 | 统一 250ms ease-out 平滑过渡 |
| 天气动效方案 | **复用主页既有 8 态 × 8 帧天气序列图集（`images.h`）→ `user_ui` ManualTick 驱动** | 零 Flash 额外开销，48×48 像素精确匹配 Hero 卡片，滑动中自动挂起 |
| 页面帧周期 | `usRefreshMs = 33`（30FPS） | 维持 UniDisplay 标准帧周期；触摸由 `dispINDEV_POLL_PERIOD_MS=16` 保证流畅 |
| 数据模式 | 帧快照消费（`DispDataSnapshot_T`）+ EEZ Native 变量数据桥 + Tile 1 结构体直驱 | 渲染链只读 `p_data`，Tile 0 经 `vars.c` 自动刷新（13个核心变量，若复用主页室内温湿则为11个），Tile 1 低频直驱防变量爆炸 |

### 1.2 布局总骨架（320×240 像素严格对齐，零越界遮挡）

```text
(0,0)   ┌──────────────────────────────────────────────┐ (320,0)
│ [‹主页]         北京 (朝阳)        [•已同步] [wifi_icom]│ ← 顶栏 y=0..31（高32px，固定不随滑动滚动）
(0,31)  ├──────────────────────────────────────────────┤ ← 1px 底边框分隔线（#343A44）
│ (0,32)┌────────────────────────────────────────────┐ │
│       │ Tile 0: 今日核心与环境微矩阵 (y=32..239)   │ │
│       │  ┌──────────────────────────────────────┐  │ │
│       │  │ [48x48序列帧] 16.6°C  体感 15.8°C     │  │ │ ← Hero卡片 y=38..123 (tile内 y=6, 296×86)
│       │  │ 阴天 [白天]          11°~19° 宜穿外套 │  │ │
│       │  └──────────────────────────────────────┘  │ │
│       │  ┌───────────────┐      ┌────────────────┐ │ │
│       │  │ 风速 东北风38° │      │ 室内温湿 Gxhtc3│ │ │ ← 2x2微矩阵 y=132..225 (tile内 y=100, 296×94)
│       │  │ 4.4 km/h      │      │ 25.5° / 45%    │ │ │   4张 144×45 卡片，水平间距 8px，垂直间距 4px
│       │  ├───────────────┤      ├────────────────┤ │ │   (底边 y=225，留出 5px 净空防遮挡 y=230 指示点)
│       │  │ 相对湿度 润泽 │      │ 大气压强 平稳  │ │ │
│       │  │ 68 %RH        │      │ 1016 hPa       │ │ │
│       │  └───────────────┘      └────────────────┘ │ │
│       ├────────────────────────────────────────────┤ │
│       │ Tile 1: 逐时趋势与多日预报 (横滑切入)       │ │
│       │  24 小时气温趋势             Open-Meteo 模型│ │ ← 小标题 y=34..47 (tile内 y=2, 高14px)
│       │  ┌──────────────────────────────────────┐  │ │
│       │  │ 现在    12:00   15:00   18:00   21:00│  │ │ ← 逐时柱状容器 y=50..125 (tile内 y=18, 296×76)
│       │  │ 16.6°   18.2°   19.0°   15.5°   13.2°│  │ │   5组微型柱状图(底对齐) + 图标 + 温度
│       │  └──────────────────────────────────────┘  │ │
│       │  未来 3 日预报                  日均温差    │ │ ← 小标题 y=128..141 (tile内 y=96, 高14px)
│       │  ┌──────────────────────────────────────┐  │ │
│       │  │ 明天   [icon] 晴朗升温 · 紫外线中等 21° 12°│  │ │ ← 3行预报条目 y=144..227 (tile内 y=112..195)
│       │  └──────────────────────────────────────┘  │ │   各 296×26, 垂直间隙 3px，底边留白防遮挡指示点
│       └────────────────────────────────────────────┘ │
│                     [page_state]                     │ ← 翻页指示点 y=230..235 (复用 User Widget, 居中于 X=160)
(0,240) └──────────────────────────────────────────────┘

```

* **顶部导航栏（`y = 0..31`）**：高 32px，直接挂在 Screen 根对象下，背景 `#262B33`（92% 不透明），含返回按钮、居中城市、对时徽章及复用的 `wifi_icom` User Widget；
* **双面板视口区（`y = 32..239`）**：主视口高 208px，为 `weather_tileview` 控件，挂载 `tile_weather_today`（Tile 0）与 `tile_weather_forecast`（Tile 1），内部有效内容底边严格控制在 Tile 内 `y <= 198`（屏幕 `y <= 230`），防止触发纵向滚动或压住底部指示点（Tile 0 微矩阵底边在 y=192/屏幕 y=224，Tile 1 第三行预报底边在 y=195/屏幕 y=227，均与 y=230 指示点保持安全边距）；
* **底部翻页指示点（`y = 230`）**：直接复用 `page_state` User Widget 挂在 Screen 根层最前侧（Z-order 位于 `weather_tileview` 之上），激活态胶囊 `12×6px`（`#E3E6EA`），未激活态圆点 `6×6px`（`#5A6068`），间距 `4px`，居中于 `X = 160`。

### 1.3 职责分工（EEZ Studio 主导 + user_ui 胶水层）

| 功能模块 | 归属 | 实现方式 |
| --- | --- | --- |
| 全部布局、卡片容器、2×2网格、逐时微框、多日预报行 | **EEZ Studio 工程** | 搭建于 `Main_Weather` Screen |
| 底部指示点 (`page_state`) 与信号柱条 (`wifi_icom`) | **EEZ Studio User Widget** | **直接复用既有 User Widget**，避免重复造轮子 |
| 顶栏返回按钮、Hero 卡片、指标卡按压反馈（`PRESSED`） | **EEZ Studio 工程** | 共享样式 `st_home_card` / `st_weather_btn`（含 Default/Pressed 双态） |
| 字体子集补充编译与图片/图集打包 | **EEZ Studio 工程** | 在 `fonts` 中追加完整气象字符集，Build 自动生成 `eez_ui/fonts.c` |
| Tile 0 动态文本（城市、气温、天气描述、昼夜标签、体感温差、生活贴士、4项微指标） | **EEZ Native 变量 + `vars.c**` | `set_var_xxx` → `ui_tick()` 自动比对刷新（13个核心变量，若复用主页室内温湿为11个） |
| Tile 0 动态徽章颜色（昼夜标签色、湿度状态、气压状态） | **user_ui（`weather_ui_ext.c`）** | 根据阈值比对缓存动态更新标签颜色与状态文案 |
| Tile 1 逐时柱状图高度、时刻、预报条目文本 | **user_ui（`weather_ui_ext.c`）** | 低频直驱 `objects.*`，杜绝变量过度膨胀（不建 Native 变量） |
| 8 态天气序列帧逐帧轮播 | **user_ui（`weather_ui_ext.c`）** | 操作 EEZ 生成的 `objects.weather_hero_anim_img` 切换帧索引，滑动期间自动挂起 |
| 页面双向路由接入、返回主页2记忆切页、实体按键事件消费 | **页面控制件（`md_display_page_weather.c`）** | UniDisplay `DispPage_T` 契约回调，返回时调 `vHomeUi_RequestTile(1)` 维持主页2网格 |

---

## 2. 全局设计参数

### 2.1 颜色表（EEZ Studio 样式表配置）

| 语义 | 颜色值 | 用途 |
| --- | --- | --- |
| 根背景色 | `#1B1E23` | Screen `Main_Weather` 背景 |
| 视口面板背景 | `#1B1E23` | Tile 0 / Tile 1 页面底层背景 |
| 顶栏背景 / 底边框 | `#262B33`（92% 不透明） / `#343A44` | 顶部导航条与 y=31 分隔线 |
| 返回按钮背景 / 按压背景 | `rgba(255,255,255,0.06)` / `rgba(255,255,255,0.16)` | 返回按键 Default / Pressed 态 |
| 卡片默认背景 / 边框 | `#242831` / `#363D4A`（1px，圆角 8/10/12） | Hero 卡片、2×2 子卡片、逐时与预报卡片 |
| 卡片按压背景 / 边框 | `#2B303B` / `#4C5669` | Hero 卡片 Pressed 态反馈 |
| 主文字 / 大字气温 | `#FFFFFF` / `#F8FAFC` | 顶栏城市、Hero 气温数值、各区块标题 |
| 室内温度强调色 | `#FFCC4D`（暖黄） | 室内温湿卡主温度数值 `25.5°` |
| 次要文字 / 单位文字 | `#94A3B8` | 卡片副标题、`°C`/`%RH`/`km/h`/`hPa` 单位、室内湿度 `/ 45%` |
| 辅助弱化文字 | `#64748B` | 预报最低气温、熄灭信号格 |
| 白天标签背景 / 边框 / 文字 | `rgba(255,214,10,0.16)` / `rgba(255,214,10,0.28)` / `#FFD60A` | Hero 卡片「白天」标签 |
| 夜间标签背景 / 边框 / 文字 | `rgba(196,181,253,0.18)` / `rgba(196,181,253,0.30)` / `#C4B5FD` | Hero 卡片「夜间」标签 |
| 雨雪标签背景 / 边框 / 文字 | `rgba(92,225,255,0.16)` / `rgba(92,225,255,0.28)` / `#5CE1FF` | 雨天状态或高湿环境标签 |
| 生活指数胶囊背景 / 边框 / 文字 | `rgba(56,189,248,0.10)` / `rgba(56,189,248,0.20)` / `#38BDF8` | Hero 卡片「宜穿外套」胶囊 |
| 对时正常点亮色 / 润泽舒适色 | `#4ADE80`（翠绿） | 对时状态圆点、同步文本、舒适湿度标签 |
| 翻页指示点激活色 / 未激活色 | `#E3E6EA` / `#5A6068` | 底部滑动指示胶囊与圆点（来自 `page_state`） |

---

### 2.2 字体分配与增量字符集清单（全量核对，零缺字方块）

> [!IMPORTANT]
> **字体完整性红线**：
> 1. LVGL 内置的 `lv_font_montserrat_10` 仅含 ASCII 英文与数字，**严禁用于渲染任何中文字符**（如「已同步」「模型」必须改用 `ui_font_home_cn_12`）。
> 2. `home_cn_16` 用于顶栏城市与 Hero 天气描述（含 `"晴朗"`、`"晴空夜"`、`"阴天"` 等），必须补齐 `天朗空夜`。
> 3. `home_cn_12` 必须确保补齐「**`趋`**」（用于「24 小时气温趋势」小标题）与「**`·`**」（用于多日预报条目间隙点），彻底杜绝方块缺字。
> 4. 下表已将界面所有静态 Label、动态贴士、风向、湿度/气压状态、预报描述涉及的汉字与符号全量汇总，确保编译进 `fonts/PingFangSC-Regular.ttf`：
> 
> 

| 字体名（EEZ） | 字号 | 原始符号集（已存在） | **本次天气应用必须确保包含的完整字符集（去重增量）** | 估算 Flash 增量 |
| --- | --- | --- | --- | --- |
| `home_num_32` | 32px | `0123456789.-` | *(无需增加)* | 0 KB |
| `home_cn_16` | 16px | `晴多云阴小大雨雪雾·°` | **`北京朝阳天朗空夜 ()C`** (补齐城市、天气状态后缀与括号) | +0.8 KB |
| `home_cn_12` | 12px | 基础温湿度与主页文字 | **`主页已同步白天夜间体感宜穿外套防晒补水舒适人携带雨具夜凉加被微注意保暖路滑风速东南西北室内温湿相对润泽空气干燥潮湿雾大气压强海平面平稳低压偏闷高清爽小时趋势模型未来日预报均差现在明天后大转晴朗升温紫外线中等降水概率适宜户外出行晴多云阴小大雨雪雾雷冰雹 ·‹°C%~/%RHhPakm0123456789.()`** | +4.9 KB |
| `lv_font_montserrat_10` | 10px | LVGL 原生 ASCII 内置字库 | *(仅用于纯英文/数字：`Gxhtc3`、`12:00`、`15:00`、`18:00`、`21:00`)* | 0 KB |

* **总增量成本**：仅增加 **~5.4 KB Flash**，完全在 ESP32-C3 4MB Flash 的宽裕空间内，100% 杜绝真机缺字乱码。

---

### 2.3 图片与动效图集清单（既有复用 + 必要补齐）

| 类别 | 符号名称 | 尺寸 | 来源状态 | 说明 |
| --- | --- | --- | --- | --- |
| **气象动效序列帧** | `img_anim_sunny_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 晴天动效（太阳金核 + 45° 循环光芒） |
| **气象动效序列帧** | `img_anim_cloudy_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 多云动效（太阳与云朵反向微浮动） |
| **气象动效序列帧** | `img_anim_overcast_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 阴天动效（前后双云差速微漂移） |
| **气象动效序列帧** | `img_anim_rain_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 雨天动效（云层 + 三阶雨滴下落循环） |
| **气象动效序列帧** | `img_anim_night_sunny_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 晴空夜（月牙微浮 + 星星闪烁） |
| **气象动效序列帧** | `img_anim_night_cloudy_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 多云夜（月牙 + 云朵漂移） |
| **气象动效序列帧** | `img_anim_night_overcast_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 阴夜（隐月 + 暗云差速漂移） |
| **气象动效序列帧** | `img_anim_night_rain_00` ~ `07` | 48×48 (8帧) | **已存在（复用）** | 雨夜（隐月 + 暗云 + 雨滴循环） |
| 传感器图标 | `img_ic_temp` / `img_ic_humi` | 20×20 | **已存在（复用）** | 室内温湿度、相对湿度微卡片内嵌图标 |
| **微矩阵图标** | `img_ic_wind` | 20×20 | **新增补齐** | 浅蓝 `#38BDF8` 风标图标，由原 24×24 素材高质量抗锯齿缩放至 20×20 (`ic_wind.png`) |
| **微矩阵图标** | `img_ic_baro` | 20×20 | **新增补齐** | 紫罗兰 `#C4B5FD` 表盘图标，由原 `大气压强.png` 规整并缩放至 20×20 (`ic_baro.png`) |
| **逐时/预报迷你图标** | `img_ic_mini_sunny` / `cloudy` / `overcast` / `rain`<br>`img_ic_mini_night_sunny` / `night_cloudy` / `night_overcast` / `night_rain` | 16×16 (8张) | **新增补齐 (方案A)** | 与项目 Hero 卡片 8 态 1:1 精准对齐，彻底消除夜间趋势与预报的天气语义丢失 |
| **顶栏导航图标** | `img_ic_back` | 16×16 | **新增备用** | 由原 `主页.png` 缩放至 16×16 (`ic_back.png`)，作为返回按钮备选图标 |

> [!NOTE]
> **素材处理红线说明**：
> 1. 原素材 `Docs/天气/Image` 中导出的图片均为 24×24 且包含中文或数字开头文件名（如 `大气压强.png`、`12_00.png`）。EEZ Studio 与 C 语言变量严禁非 ASCII/数字开头标识符，且 24×24 图标放入 22×22 容器会产生越界溢出。
> 2. 工程已通过脚本统一进行高质 Lanczos 重采样，生成规范命名的 20×20 与 16×16 资产写入 `Hardware/MD_Display/eez_esp_c3_project/Image/` 并同步至 `_manifest.csv`。
> 3. 室内温湿度微卡直接复用既有 20×20 资产 `ic_temp.png` 与 `ic_humi.png`，消除冗余导入。

---

## 3. EEZ Studio 控件树规格（Screen `Main_Weather`）

### 3.1 顶部导航栏（Screen 直接子对象，绝对坐标 `y = 0..31`）

> **组件复用与标识符约束**：
> 1. 右上角的 WiFi 信号柱条直接复用既有的 `wifi_icom` User Widget，底部指示点复用 `page_state` User Widget。
> 2. **关键注意**：在 EEZ Studio 画布中拖入 User Widget 后，**必须将其组件实例 Identifier 显式重命名为 `weather_wifi_icom` 和 `weather_page_state`**。禁止使用 EEZ 默认生成的 `obj0` / `obj1`，确保构建生成的 C 结构体对象名为稳定的 `objects.weather_wifi_icom__sig_bar_0..4` 与 `objects.weather_page_state__page_dot_0..1`。

| 对象名 | EEZ 控件类型 | 坐标 (x,y) | 尺寸 | 样式与属性 | 动态来源 / 事件 |
| --- | --- | --- | --- | --- | --- |
| `weather_nav_bar` | Container | (0, 0) | 320×32 | 背景 `#262B33`（92%）、底边 1px `#343A44` | 静态顶栏容器 |
| `btn_weather_back` | Panel | (6, 3) | 48×26 | 圆角 6、背景 `rgba(255,255,255,0.06)`、按压变深 | 点击事件调 `prv_vBtnBackHomeClickCb` |
| `lbl_back_icon` | Label | (10, 7) | 10×18 | `ui_font_home_cn_12`、`#E2E8F0`、静态文本「‹」 | 静态返回箭头 |
| `lbl_back_text` | Label | (20, 7) | 30×18 | `ui_font_home_cn_12`、`#E2E8F0`、静态文本「主页」 | 静态返回文本 |
| `weather_nav_title` | Label | (96, 6) | 128×20 | `ui_font_home_cn_16`、`#FFFFFF`、居中对齐 | 绑定变量 `weather_city_name`（默认「北京 (朝阳)」） |
| `weather_sync_badge` | Container | (220, 7) | 50×18 | 圆角 9、背景 `rgba(74,222,128,0.12)`、边框 1px | 对时状态外框 |
| `weather_sync_dot` | Object | (225, 13) | 5×5 | 圆角 3；已对时 `#4ADE80` / 未对时 `#5A6068` | `user_ui` 设色（带比对缓存） |
| `weather_sync_text` | Label | (232, 7) | 36×16 | `ui_font_home_cn_12`、`#4ADE80`、文本「已同步」 | `user_ui` 随对时状态切换文本与颜色 |
| *(嵌入 User Widget)* | `UserWidget: wifi_icom` | (276, 5) | 36×22 | 内部包含 `sig_bar_0` ~ `sig_bar_4` | **复用主页信号组件**，`user_ui` 统一设色 |

---

### 3.2 视口容器与翻页指示点（Screen 直接子对象）

> **组件复用优化**：底部翻页指示点直接复用既有的 `page_state` User Widget，挂载在根层 `(149, 230)`，完全复用主页的胶囊与圆点切换逻辑。

| 对象名 | EEZ 控件类型 | 坐标 (x,y) | 尺寸 | 样式与属性 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `weather_tileview` | Tileview | (0, 32) | 320×208 | 水平滚动（`LV_DIR_HOR`），隐藏原生滚动条 | 承载 Tile 0 与 Tile 1 |
| `tile_weather_today` | TileViewTile | col 0, row 0 | 320×208 | 背景 `#1B1E23`，禁用纵向滚动 | 今日全景与环境微矩阵 |
| `tile_weather_forecast` | TileViewTile | col 1, row 0 | 320×208 | 背景 `#1B1E23`，禁用纵向滚动 | 24H 趋势与未来 3 日预报 |
| *(嵌入 User Widget)* | `UserWidget: page_state` | (149, 230) | 22×6 | 内部包含 `page_dot_0` 与 `page_dot_1` | **复用主页指示点组件**，自动同步切页胶囊态 |

---

### 3.3 Tile 0 布局规格（今日核心气象与环境微矩阵）

#### ① 核心气象 Hero 卡片 `card_weather_hero`（tile 内坐标 `(12, 6)`，尺寸 `296×86`）

| 对象名 | EEZ 控件 | 坐标(卡内) | 尺寸 | 样式要点 | 动态来源 |
| --- | --- | --- | --- | --- | --- |
| `card_weather_hero` | Panel | (12, 6) | 296×86 | 背景 `#242831`、边框 1px `#363D4A`、圆角 12 | 卡片容器，支持按压变色（`st_home_card`） |
| `weather_hero_anim_img` | Image | (12, 19) | 48×48 | 默认指向 `img_anim_overcast_00` | **单控件承载 8 态序列帧轮播** |
| `hero_temp_val` | Label | (68, 14) | 78×36 | `ui_font_home_num_32`、`#FFFFFF`、左对齐 | 绑定变量 `weather_temp_val`（如 `"16.6"`） |
| `hero_temp_unit` | Label | (148, 26) | 20×18 | `ui_font_home_cn_16`、`#94A3B8`、静态「°C」 | **EEZ 静态单位** |
| `hero_weather_desc` | Label | (68, 52) | 52×18 | `ui_font_home_cn_16`、`#F8FAFC` | 绑定变量 `weather_desc`（如 `"阴天"`/`"晴空夜"`） |
| `hero_day_tag` | Label | (124, 53) | 34×16 | `ui_font_home_cn_12`、圆角 4、边框 1px、居中 | 绑定变量 `weather_day_tag` + `user_ui` 动态设色 |
| `hero_feel_val` | Label | (192, 14) | 92×16 | `ui_font_home_cn_12`、`#CBD5E1`、右对齐 | 绑定变量 `weather_feel_val`（如 `"体感 15.8°C"`） |
| `hero_range_val` | Label | (192, 34) | 92×16 | `ui_font_home_cn_12`、`#94A3B8`、右对齐 | 绑定变量 `weather_range_val`（如 `"11° ~ 19°"`） |
| `hero_tip_pill` | Label | (220, 54) | 64×18 | `ui_font_home_cn_12`、`#38BDF8`、圆角 9、边框 1px | 绑定变量 `weather_tip_text`（如 `"宜穿外套"`） |

#### ② 2×2 环境气象微矩阵（tile 内坐标 `(12, 100)`，尺寸 `296×98`）

包含 4 张标准规格卡片（每张卡片尺寸微调为 `144×45`，水平间距 `8px`，垂直间距 `4px`，确保底边在 Tile 内 `y = 192`，距离屏幕底部指示点留出 `5px` 绝对安全净空）：

| 卡片对象名 | 坐标(tile内) | 尺寸 | 左侧微底座 (22×22, pad=0) | 标题与副标 / 状态标签 (`ui_font_home_cn_12`) | 主数值 Label 与静态单位 |
| --- | --- | --- | --- | --- | --- |
| `sub_card_wind` | (12, 100) | 144×45 | 圆角 6、`rgba(56,189,248,0.14)`、内嵌 20×20 `img_ic_wind` | 标题「风速」+ 变量 `weather_wind_dir`（`"东北风 38°"`） | 变量 `weather_wind_val`（`"4.4"`）+ 静态 `"km/h"` |
| `sub_card_indoor` | (164, 100) | 144×45 | 圆角 6、`rgba(255,204,77,0.14)`、内嵌 20×20 `img_ic_temp` | 标题「室内温湿」+ 静态 `Gxhtc3` (`montserrat_10`) | **双Label双色**：`indoor_temp_val`（`#FFCC4D` 暖黄，绑定 `weather_indoor_temp` 如 `"25.5°"`）+ `indoor_humi_val`（`#94A3B8` 灰白，绑定 `weather_indoor_humi` 如 `"/ 45%"`） |
| `sub_card_humi` | (12, 149) | 144×45 | 圆角 6、`rgba(92,225,255,0.14)`、内嵌 20×20 `img_ic_humi` | 标题「相对湿度」+ 动态标签 `lbl_humi_tag`（默认「润泽舒适」） | 变量 `weather_humi_val`（`"68"`）+ 静态 `"%RH"` |
| `sub_card_baro` | (164, 149) | 144×45 | 圆角 6、`rgba(196,181,253,0.14)`、内嵌 20×20 `img_ic_baro` | 标题「大气压强」+ 动态标签 `lbl_baro_tag`（默认「海平面平稳」） | 变量 `weather_baro_val`（`"1016"`）+ 静态 `"hPa"` |

---

### 3.4 Tile 1 布局规格（24H 趋势与未来 3 日预报 · 严格防越界）

> [!TIP]
> **Tile 1 数据驱动与防越界策略**：
> 1. 为避免在 EEZ 中增加 30+ 个临时 Native 变量，Tile 1 的 5 列微柱状图与 3 行预报卡片在 EEZ 中建立基础控件骨架后，由 `weather_ui_ext.c` 在数据更新时直接通过结构体指针（`p_data->taHourly` / `p_data->taDaily`）刷新。
> 2. Tile 1 总高 `208px`，底部指示点位于 Tile 内相对坐标 `y = 198..204`。因此第 3 行预报卡片底边严格收拢在 **Tile 内 `y = 195**`，留出 3px 安全边距。
> 
> 

#### ① 24 小时气温趋势卡片 `card_hourly_trend`（tile 内坐标 `(12, 18)`，尺寸 `296×76`）

* **小标题栏（tile 内 `(12, 2)`，高 `14px`）**：左侧「24 小时气温趋势」（`ui_font_home_cn_12`，`#94A3B8`），右侧「Open-Meteo 模型」（**`ui_font_home_cn_12`**，`#64748B`）；
* **趋势卡片（tile 内 `(12, 18)`，尺寸 `296×76`）**：背景 `#242831`，边框 1px `#363D4A`，圆角 10；
* **5 组垂直节点布局（均匀分布在卡内，每列宽 54px，间距 4px）**：
* 节点 0 ~ 4 容器对象：`hourly_col_0` ~ `hourly_col_4`；
* 每列内部自上而下包含：
1. 时刻 Label：`hourly_time_0..4`（`hourly_time_0` 用 `ui_font_home_cn_12` 显示 `"现在"`，`1..4` 用 `lv_font_montserrat_10` 显示 `"12:00"`, `"15:00"`, `"18:00"`, `"21:00"`）；
2. 天气微图标：`hourly_ic_0..4`（16×16 Image）；
3. 气温 Label：`hourly_temp_0..4`（`ui_font_home_cn_12`，`#FFFFFF`，如 `"16.6°"`）；
4. 微型柱状槽条 `hourly_bar_bg_0..4`（Panel 尺寸 `4×16px`，背景 `rgba(255,255,255,0.08)`，圆角 2），内嵌指示条 `hourly_bar_fill_0..4`（宽度 `4px`，背景 `#38BDF8`，圆角 2，**对齐方式必须设为 `LV_ALIGN_BOTTOM_MID**`，由 C 代码根据气温比例动态调用 `lv_obj_set_height(fill, 4..16)` 实现自底向上生长）。





#### ② 未来 3 日预报条目卡片（tile 内坐标 `(12, 96)` ~ `(12, 195)`）

* **小标题栏（tile 内 `(12, 96)`，高 `14px`）**：左侧「未来 3 日预报」（`ui_font_home_cn_12`，`#94A3B8`），右侧「日均温差」（`ui_font_home_cn_12`，`#64748B`）；
* **3 行预报卡片（每行尺寸严格为 `296×26`，垂直间距 `3px`，圆角 8，背景 `#242831`，边框 1px `#363D4A`）**：
* **行 0（明天，tile 内 `y = 112`，范围 `112..137`）**：对象名 `daily_row_0`
* 左侧（`x=8`）：静态文本「明天」+ 迷你天气图标 `daily_ic_0`（16×16）；
* 中部（`x=76`）：描述 Label `daily_desc_0`（「晴朗升温 · 紫外线中等」，`#94A3B8`）；
* 右侧（右对齐）：高温 Label `daily_max_0`（「21°」，`#F8FAFC`）+ 低温 Label `daily_min_0`（「12°」，`#64748B`）；


* **行 1（后天，tile 内 `y = 141`，范围 `141..166`）**：对象名 `daily_row_1`
* 左侧（`x=8`）：静态文本「后天」+ 迷你天气图标 `daily_ic_1`（16×16）；
* 中部（`x=76`）：描述 Label `daily_desc_1`（「小雨转阴 · 降水概率 70%」，`#94A3B8`）；
* 右侧（右对齐）：高温 Label `daily_max_1`（「17°」，`#F8FAFC`）+ 低温 Label `daily_min_1`（「10°」，`#64748B`）；


* **行 2（大后天，tile 内 `y = 170`，范围 `170..195`）**：对象名 `daily_row_2`
* 左侧（`x=8`）：静态文本「大后天」+ 迷你天气图标 `daily_ic_2`（16×16）；
* 中部（`x=76`）：描述 Label `daily_desc_2`（「多云转晴 · 适宜户外出行」，`#94A3B8`）；
* 右侧（右对齐）：高温 Label `daily_max_2`（「19°」，`#F8FAFC`）+ 低温 Label `daily_min_2`（「11°」，`#64748B`）。





---

### 3.5 Native 变量清单（共 13 个核心变量，复用主页温湿度后为 11 个）

Tile 0 的核心实况数据在 `eez_ui/vars.c` 中维护，`ui_tick()` 自动比对刷新：

| 序号 | 变量名 | 类型 | 默认初始值 | 绑定控件 | 格式示例 |
| --- | --- | --- | --- | --- | --- |
| 1 | `weather_city_name` | string | `北京 (朝阳)` | `weather_nav_title` | `"北京 (朝阳)"` |
| 2 | `weather_temp_val` | string | `--.-` | `hero_temp_val` | `"16.6"`（单位为静态 Label） |
| 3 | `weather_desc` | string | `--` | `hero_weather_desc` | `"阴天"` / `"晴朗"` / `"多云"` / `"小雨"` |
| 4 | `weather_day_tag` | string | `白天` | `hero_day_tag` | `"白天"` / `"夜间"` |
| 5 | `weather_feel_val` | string | `体感 --°C` | `hero_feel_val` | `"体感 15.8°C"` |
| 6 | `weather_range_val` | string | `--° ~ --°` | `hero_range_val` | `"11° ~ 19°"` |
| 7 | `weather_tip_text` | string | `宜穿外套` | `hero_tip_pill` | `"宜穿外套"` / `"防晒补水"` / `"携带雨具"` |
| 8 | `weather_wind_dir` | string | `--` | `sub_card_wind` 副标 | `"东北风 38°"` |
| 9 | `weather_wind_val` | string | `--` | `sub_card_wind` 数值 | `"4.4"`（单位为静态 Label） |
| 10 | `weather_indoor_temp` | string | `--.-°` | `indoor_temp_val` | `"25.5°"`（独立暖黄 `#FFCC4D`） |
| 11 | `weather_indoor_humi` | string | `/ --%` | `indoor_humi_val` | `"/ 45%"`（独立灰白 `#94A3B8`） |
| 12 | `weather_humi_val` | string | `--` | `sub_card_humi` 数值 | `"68"`（单位为静态 Label） |
| 13 | `weather_baro_val` | string | `----` | `sub_card_baro` 数值 | `"1016"`（单位为静态 Label） |

*(注：若工程中主页已存在室内温湿度 Native 变量，第 10、11 项可直接绑定主页既有变量，无需重复创建，此时新增变量正好为 11 个。)*

---

## 4. 动效、序列帧与交互控制实现（`user_ui/weather_ui_ext.c`）

### 4.1 序列帧轮播与滑动防抖

`user_ui/weather_ui_ext.c` 维护天气 8 态序列帧查表。单时基步进（150ms/帧），在滑动期间自动休眠，保障 0 丢帧与低 CPU：

```c
/* 8态天气序列帧查表 (复用既有 images.h 资产) */
static const lv_img_dsc_t * const s_apWeatherFrames[WEATHER_MAX][8] = {
    [WEATHER_SUNNY]          = { &img_anim_sunny_00,          ..., &img_anim_sunny_07 },
    [WEATHER_CLOUDY]         = { &img_anim_cloudy_00,         ..., &img_anim_cloudy_07 },
    [WEATHER_OVERCAST]       = { &img_anim_overcast_00,       ..., &img_anim_overcast_07 },
    [WEATHER_RAIN]           = { &img_anim_rain_00,           ..., &img_anim_rain_07 },
    [WEATHER_NIGHT_SUNNY]    = { &img_anim_night_sunny_00,    ..., &img_anim_night_sunny_07 },
    [WEATHER_NIGHT_CLOUDY]   = { &img_anim_night_cloudy_00,   ..., &img_anim_night_cloudy_07 },
    [WEATHER_NIGHT_OVERCAST] = { &img_anim_night_overcast_00, ..., &img_anim_night_overcast_07 },
    [WEATHER_NIGHT_RAIN]     = { &img_anim_night_rain_00,     ..., &img_anim_night_rain_07 },
};

void vWeatherUi_ManualTick(void)
{
    /* 性能红线：若视口正在被触控滑动，挂起切帧，消除滑动卡顿 */
    if (lv_obj_is_scrolling(objects.weather_tileview))
        return;

    uint32_t now = lv_tick_get();
    if ((now - s_ulLastTick) >= 150U)
    {
        s_ulLastTick = now;
        s_ucFrameIdx = (s_ucFrameIdx + 1U) % 8U;
        if (objects.weather_hero_anim_img != NULL)
        {
            lv_image_set_src(objects.weather_hero_anim_img, 
                             s_apWeatherFrames[s_eWeather][s_ucFrameIdx]);
        }
    }
}

```

### 4.2 底部指示点联动逻辑（复用 `page_state` 组件对象）

当用户横向左右滑动 `weather_tileview` 时，指示点在 `12×6px` 胶囊与 `6×6px` 圆点之间切换：

```c
static void prv_vUpdateWeatherPageDots(void)
{
    static uint8_t s_uc_cached_tile = 0xFF;
    int32_t scroll_x = lv_obj_get_scroll_x(objects.weather_tileview);
    uint8_t cur_tile = (scroll_x >= 160) ? 1 : 0;

    if (s_uc_cached_tile == cur_tile)
        return;
    s_uc_cached_tile = cur_tile;

    /* 操作复用组件内部的 page_dot_0 与 page_dot_1 对象 */
    if (cur_tile == 0)
    {
        lv_obj_set_size(objects.weather_page_state__page_dot_0, 12, 6);
        lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_0, lv_color_hex(0xe3e6ea), 0);
        lv_obj_set_size(objects.weather_page_state__page_dot_1, 6, 6);
        lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_1, lv_color_hex(0x5a6068), 0);
    }
    else
    {
        lv_obj_set_size(objects.weather_page_state__page_dot_0, 6, 6);
        lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_0, lv_color_hex(0x5a6068), 0);
        lv_obj_set_size(objects.weather_page_state__page_dot_1, 12, 6);
        lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_1, lv_color_hex(0xe3e6ea), 0);
    }
}

```

### 4.3 主页2入口与返回上下文记忆闭环

1. **正向进入路径（主页2 → 天气页）**：在 `home_ui_ext.c` 中，主页2应用网格的「天气」图标按钮（`app_btn_weather`）点击回调执行 `vDisp_RequestPage(PAGE_ID_APP_WEATHER)`。
2. **反向退出路径（天气页 → 主页2）**：退回时必须保证停留在主页2（Tile 1），不应突兀跳回主页1（Tile 0）：

```c
static void prv_vBtnBackHomeClickCb(lv_event_t *e)
{
    (void)e;
    /* 1. 设置主页2切页请求记忆 (保持在 Tile 1 应用网格) */
    vHomeUi_RequestTile(1);
    
    /* 2. 请求切回主工作页面 */
    vDisp_RequestPage(PAGE_ID_WORK);
}

```

---

## 5. UniDisplay 调度接入与页面生命周期（`md_display_page_weather.c`）

### 5.1 页面控制块定义

```c
static void v_page_weather_enter(void);
static void v_page_weather_exit(void);
static void v_page_weather_update(const DispDataSnapshot_T *p_data, bool b_force);
static bool b_page_weather_event(DispEvent_E e_event, uint32_t ul_param);

const DispPage_T G_tPageWeather =
{
    .ePageId     = PAGE_ID_APP_WEATHER,
    .vOnEnter    = v_page_weather_enter,
    .vOnExit     = v_page_weather_exit,
    .vOnUpdate   = v_page_weather_update,
    .bOnEvent    = b_page_weather_event,
    .usRefreshMs = 33,      /* 30FPS，与 UniDisplay 框架标准对齐 */
};

```

### 5.2 生命周期行为规约

* **`vOnEnter`**：
1. 调用 `vDisp_LoadScreen(SCREEN_ID_MAIN_WEATHER)` 加载 EEZ 屏幕；
2. 绑定 `btn_weather_back` 点击回调与 `card_weather_hero` 点击回调（若开启 `#if DISP_WEATHER_DEMO_MODE` 演示宏，点击 Hero 卡片可循环切换 8 态天气便于真机验收；Release 模式下仅展现 `PRESSED` 态缩放/变色反馈）；
3. 重置 `weather_tileview` 默认无动画对齐到 Tile 0（今日全景）；
4. 抓取快照并强制首刷全部数据（`b_force = true`）；
5. 启动逐帧动画定时时基，确保背光开启 `bDisp_Switch(ST_ON, false)`；


* **`vOnExit`**：
1. 挂起天气动画，重置静态缓存标志，防止后台产生无效重绘；


* **`vOnUpdate`**：
1. 只读 `p_data`，通过静态比对缓存刷新 Native 变量；
2. 刷新复用的 `wifi_icom` 信号柱与顶栏对时点（已对时 `#4ADE80`「已同步」，未对时 `#5A6068`）；
3. 驱动 `vWeatherUi_ManualTick()` 与底部指示点状态更新；
4. 当气象数据版本号或时间戳变化（或 `b_force == true`）时，刷新 Tile 1 的 5 列柱状图与 3 日预报数据；


* **`bOnEvent`**：
1. `DISP_EVT_KEY_SHORT`：短按实体按键平滑切换 Tile 0 ⇄ Tile 1；
2. `DISP_EVT_KEY_LONG`：长按实体按键返回主页，先调 `vHomeUi_RequestTile(1)` 再调 `vDisp_RequestPage(PAGE_ID_WORK)`；
3. 其余事件返回 `false` 透传给框架统一处理（息屏重置、故障报警弹窗等）。



---

## 6. 数据模型扩展、网络抓取与业务映射规则

### 6.1 快照结构体扩展（md_display_data.h）

在现有 `DispDataSnapshot_T` 字段后追加：

```c
/* 逐时趋势微节点 (5 个代表时段: 现在, +3h, +6h, +9h, +12h 或固定代表时刻) */
typedef struct {
    uint8_t  ucHour;            /* 时刻 (0~23, 0xFF表示"现在") */
    int16_t  sTempX10;          /* 气温×0.1℃ */
    uint8_t  ucWeatherCode;     /* WMO 天气编码 */
} WeatherHourlyNode_T;

/* 3 日预报条目 */
typedef struct {
    int16_t  sMinTempX10;       /* 最低气温×0.1℃ */
    int16_t  sMaxTempX10;       /* 最高气温×0.1℃ */
    uint8_t  ucWeatherCode;     /* WMO 天气编码 */
    char     saDesc[28];        /* 简要特征，如 "晴朗升温 · 紫外线中等" */
} WeatherDailyNode_T;

/* 追加于 DispDataSnapshot_T 内部: */
int16_t              sWeatherFeelsTempX10; /* 体感温度×0.1℃ */
int16_t              sWeatherTempMinX10;   /* 当天最低气温×0.1℃ */
int16_t              sWeatherTempMaxX10;   /* 当天最高气温×0.1℃ */
uint16_t             usWindSpeedX10;       /* 风速×0.1 km/h */
int16_t              sWindDirection;       /* 风向角 0~360° */
uint8_t              ucOutdoorHumi;        /* 室外相对湿度 0~100 %RH */
uint16_t             usPressureHpa;        /* 大气压强 hPa */
bool                 bIsDay;               /* 昼夜标志 (true=白天, false=夜间) */
WeatherHourlyNode_T  taHourly[5];          /* 24H 5 个代表节点 */
WeatherDailyNode_T   taDaily[3];           /* 未来 3 日预报 */

```

### 6.2 Open-Meteo API 精简调优与防 OOM 策略

为保护 ESP32-C3 仅有的 **11.7KB 极限空闲堆**，严禁拉取完整的 7 天×24 小时庞大 JSON。URL 精简定制为（包含 `current`、`daily` 以及限制 24 小时的 `hourly`）：

```text
http://api.open-meteo.com/v1/forecast?latitude=39.9042&longitude=116.4074&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,weather_code,surface_pressure,wind_speed_10m,wind_direction_10m&hourly=temperature_2m,weather_code&forecast_hours=24&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=4&timezone=Asia%2FShanghai
```

* **解析防截断与防 OOM 策略**：
1. 精简定制后的数据包实测全长约为 **1714 Bytes (~1.7 KB)**，接收缓冲区必须分配至少 **`2048 Bytes` (2.0 KB)**，严禁按过往估算的 1536 字节分配，否则位于 JSON 末尾的关键 `daily` 预报字段将被直接截断导致 cJSON 语法解析崩溃；
2. 对 `hourly` 数组采用轻量游标抽样（仅提取索引 `0`[现在]、`3`、`6`、`9`、`12` 或固定对应 `12:00/15:00/18:00/21:00` 共 5 个节点写入 `taHourly[5]`），峰值堆内存占用低于 `1.5 KB`；


* **离线保底默认数据**：网络未连接或首次启动未同步时，自动填入基准数据（阴天、白天、16.6℃、体感 15.8℃、11°~19°、东北风 38°、风速 4.4km/h、湿度 68%、气压 1016hPa，以及 HTML 原型中的 5 个逐时节点与 3 日预报默认值），确保界面任何时候都不闪烁、不空白。

---

### 6.3 气象数据转换与业务映射规则（供 C 代码直接实现）

#### (1) WMO `weather_code` + `bIsDay` → 8 态动效、描述文本、迷你图标与生活贴士映射表

| WMO 编码 (`ucWeatherCode`) | 昼夜 (`bIsDay`) | 8 态序列帧枚举 (`Weather_E`) | `weather_desc` | 16×16 迷你图标 (`lv_img_dsc_t`) | `hero_day_tag` 文本与色值 | 默认贴士 (`weather_tip_text`) |
| --- | --- | --- | --- | --- | --- | --- |
| `0, 1` | `true` | `WEATHER_SUNNY` | `"晴朗"` | `img_ic_mini_sunny` | `"白天"` (`#FFD60A`) | `temp>=250` ? `"防晒补水"` : `"适宜出行"` |
| `0, 1` | `false` | `WEATHER_NIGHT_SUNNY` | `"晴空夜"` | `img_ic_mini_night_sunny` | `"夜间"` (`#C4B5FD`) | `"夜凉加被"` |
| `2` | `true` | `WEATHER_CLOUDY` | `"多云"` | `img_ic_mini_cloudy` | `"白天"` (`#FFD60A`) | `"舒适宜人"` |
| `2` | `false` | `WEATHER_NIGHT_CLOUDY` | `"多云夜"` | `img_ic_mini_night_cloudy` | `"夜间"` (`#C4B5FD`) | `"夜间微凉"` |
| `3, 45, 48` | `true` | `WEATHER_OVERCAST` | `"阴天"` | `img_ic_mini_overcast` | `"白天"` (`#FFD60A`) | `"宜穿外套"` |
| `3, 45, 48` | `false` | `WEATHER_NIGHT_OVERCAST` | `"阴夜"` | `img_ic_mini_night_overcast` | `"夜间"` (`#C4B5FD`) | `"注意保暖"` |
| `51~99` | `true` | `WEATHER_RAIN` | `"小雨"` | `img_ic_mini_rain` | `"白天"` (`#5CE1FF`) | `"携带雨具"` |
| `51~99` | `false` | `WEATHER_NIGHT_RAIN` | `"雨夜"` | `img_ic_mini_night_rain` | `"夜间"` (`#C4B5FD`) | `"雨夜路滑"` |

#### (2) 风向角 (`0~360°`) → 8 方位中文转换公式

```c
static const char * const s_apcWindDir8[8] = {
    "北风", "东北风", "东风", "东南风", "南风", "西南风", "西风", "西北风"
};
uint16_t us_angle = (uint16_t)(p_data->sWindDirection % 360);
uint8_t  uc_idx   = (uint8_t)(((us_angle + 22U) % 360U) / 45U);
snprintf(sa_buf, sizeof(sa_buf), "%s %u°", s_apcWindDir8[uc_idx], us_angle);

```

#### (3) 湿度与气压状态徽章动态设色规则

* **相对湿度标签 (`lbl_humi_tag`)**：
* `ucOutdoorHumi < 35`：文本 `"空气干燥"`，文字色 `#FFCC4D`，背景 `rgba(255,204,77,0.18)`
* `35 <= ucOutdoorHumi <= 75`：文本 `"润泽舒适"`，文字色 `#4ADE80`，背景 `rgba(74,222,128,0.18)`
* `ucOutdoorHumi > 75`：文本 `"潮湿多雾"`，文字色 `#5CE1FF`，背景 `rgba(92,225,255,0.18)`


* **大气压强标签 (`lbl_baro_tag`)**：
* `usPressureHpa < 1000`：文本 `"低压偏闷"`
* `1000 <= usPressureHpa <= 1025`：文本 `"海平面平稳"`
* `usPressureHpa > 1025`：文本 `"高压清爽"`



#### (4) 24H 微柱状图高度 (`hourly_bar_fill_0..4`) 归一化计算公式

* 槽条背景总高 `H_MAX = 16px`，最小保底高度 `H_MIN = 4px`；
* 遍历 `taHourly[0..4].sTempX10`，求得 `s_min` 与 `s_max`：
* 若 `(s_max - s_min) <= 10`（全天温差 `<= 1.0℃`），5 根柱高统一设为 `10px`；
* 否则按线性插值计算：
```c
int32_t l_h = 4 + ((taHourly[i].sTempX10 - s_min) * (16 - 4)) / (s_max - s_min);
lv_obj_set_height(ap_bar_fill[i], (int32_t)l_h);
lv_obj_set_align(ap_bar_fill[i], LV_ALIGN_BOTTOM_MID); /* 关键：确保自底向上生长 */

```





---

## 7. 资源与内存核算

| 资源项 | 规划前现状 | 本方案增量 | 规划后状态 | 评价与安全性 |
| --- | --- | --- | --- | --- |
| **SRAM 堆内存** | 剩余 ~21KB (最低 11.7KB) | +0.8 KB (快照扩充与静态缓存) | 剩余 >20KB (最低 >10.5KB) | **极度安全**（未创建动态大对象） |
| **Flash 增量** | 已集成 8 态序列图与 3 套字体 | +5.4 KB (全量补齐中文字库) + 3KB 图标 | 约增加 8.4 KB Flash | **极度轻量**，占 4MB Flash 的 0.20% |
| **LVGL 对象开销** | 单 Screen `Main_Work` | +1 Screen `Main_Weather` (~3KB) | 视口对象在切页时由 LVGL 管理 | 处于安全水位 |
| **渲染 CPU 负载** | 30FPS 耗时补偿等待 | 序列帧切帧 150ms 仅单次换图 | 空载等待率 >85% | 零压力，滑动时自动降载 |

---

## 8. SOP 实施步骤与自动化脚本规划

```mermaid
flowchart TD
    Step0["0. 准备补充小图标资源\n(ic_wind, ic_baro, ic_mini_*)"] --> Step1["1. 运行自动化注入脚本\n(向 esp_c3.eez-project 注入 Main_Weather/全量字表/11~13个变量/规范化图标)"]
    Step1 --> Step2["2. 执行 EEZ Studio Build\n(重新生成 eez_ui 代码)"]
    Step2 --> Step3["3. 手写补齐 vars.c\n(实现天气 Native 变量 get/set)"]
    Step3 --> Step4["4. 编写 weather_ui_ext 与页面回调\n(切页/动画/动态标签/柱状图/返回记忆)"]
    Step4 --> Step5["5. 注册新页面与双向路由\n(在 md_display_task 注册并绑定主页2天气入口)"]
    Step5 --> Step6["6. 固件编译与真机烧录验证\n(验证滑动流畅度、字库完整性与内存水位)"]

```

### 交付前核对清单（Checklist）

* [ ] `Main_Weather` 屏幕中成功复用了 `page_state` 与 `wifi_icom` 两个已存在的 User Widget；
* [ ] `home_cn_16` 和 `home_cn_12` 按第 `2.2` 节补齐了全部汉字（特别已包含「**趋**」与「**·**」），「已同步」与「Open-Meteo 模型」已使用 `home_cn_12`，界面上所有中文均正常显示无方块乱码；
* [ ] 新增图片素材已统一经 Lanczos 重采样规整为 20×20（微矩阵风标与气压）和 16×16（迷你天气），文件名全为英文小写，无中文/数字开头命名；
* [ ] Open-Meteo 接收缓冲区已设置为 >= 2048 字节，避免 1714 字节的真实 JSON 数据发生截断；
* [ ] 24H 趋势槽条 `hourly_bar_bg` 显式设置了 `padding = 0` 与 `border_width = 0`；
* [ ] Tile 1 的第 3 行预报卡片底边位于 Tile 内 `y = 195`，未超出 `208px` 视口且未遮挡底部翻页指示点；
* [ ] 24H 趋势微柱状图的 `hourly_bar_fill_0..4` 已设置 `LV_ALIGN_BOTTOM_MID`，柱体自底向上正常生长；
* [ ] 室内温湿卡采用双 Label 分别渲染暖黄色温度（`#FFCC4D`）与灰白色湿度（`#94A3B8`）；
* [ ] `eez_ui/` 目录中仅 `vars.c` 增加了天气相关变量实现，其余代码均由 EEZ Studio 纯净生成；
* [ ] `Middlewares/UniDisplay` 调度核心零项目代码侵入，新增页面通过规范注册；
* [ ] 主页2网格点击「天气」图标能平滑切入天气页，天气页顶栏 [主页] 按钮或长按按键退回时**保持停留在主页2网格**；
* [ ] 左右横滑手势流畅，滑动期间序列帧动画挂起无卡顿，真机剩余堆内存稳定维持在 10KB 以上安全线。

```
