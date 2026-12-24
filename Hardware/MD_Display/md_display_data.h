/***********************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display
 * File    : md_display_data.h
 * Date    : 2026-10-10
 * Author  : LJD(291483914@qq.com)
 * Desc    : UniDisplay 数据快照池头文件 - 全局状态原子快照类型定义与状态路由
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 ************************************************************************************************************************/

#ifndef MD_DISPLAY_DATA_H_
#define MD_DISPLAY_DATA_H_

#ifdef __cplusplus
extern "C" {
#endif  /* __cplusplus */

//****************************************************Includes******************************************************************//
#include "main.h"

#if (boardDISPLAY_EN)
#include "uni_disp_page.h"                     /* DispDataSnapshot_T 前向声明与数据钩子契约 */

//****************************************************Macros********************************************************************//
/* 端口激活/错误闪烁位掩码 (ulPortActiveFlags 与 ulPortBlinkFlags 使用同一位序) */
#define			DISP_PORT_BIT_USB_OUT					(1U << 0)
#define			DISP_PORT_BIT_DC_OUT					(1U << 1)
#define			DISP_PORT_BIT_AC_OUT					(1U << 2)
#define			DISP_PORT_BIT_AC_IN						(1U << 3)
#define			DISP_PORT_BIT_DC_IN						(1U << 4)
#define			DISP_PORT_BIT_LIGHT						(1U << 5)

/* 系统级故障位 (镜像 tSysInfo.uErrCode.usCode, 位序与 SysErrCode_U 一致) */
#define			DISP_SYSERR_BIT_OT						(1U << 0)	/* 过温 */
#define			DISP_SYSERR_BIT_UT						(1U << 1)	/* 低温 */
#define			DISP_SYSERR_BIT_OV						(1U << 2)	/* 过压 */
#define			DISP_SYSERR_BIT_UV						(1U << 3)	/* 欠压 */
#define			DISP_SYSERR_BIT_OL						(1U << 4)	/* 过载 */
#define			DISP_SYSERR_BIT_0_SOC					(1U << 5)	/* 0%SOC */
#define			DISP_SYSERR_BIT_CLOSE_FAULT				(1U << 6)	/* 关闭失败 */
#define			DISP_SYSERR_BIT_BOOT_FAULT				(1U << 7)	/* 开启失败 */
#define			DISP_SYSERR_BIT_DISCHG_OL				(1U << 8)	/* 放电过功率 */
#define			DISP_SYSERR_BIT_TASK_FAULT				(1U << 9)	/* 任务初始化/创建失败 */

//****************************************************Types*********************************************************************//
/*----------------页面/场景 ID 集 (通用件 opaque 契约 DispPageId_E/DispScene_E=uint8_t 的本工程取值)----------------*/
typedef enum
{
	PAGE_ID_INIT = 0,		/* 初始化页面 (预留: 不显示) */
	PAGE_ID_BOOT,			/* 开机/自检页面 */
	PAGE_ID_WORK,			/* 正常运行主页面 */
	PAGE_ID_FAULT,			/* 故障告警专用页/弹窗 */
	PAGE_ID_ENG_MODE,		/* 工程师模式/校准页 */
	PAGE_ID_UPDATE,			/* 固件升级进度页 */
	PAGE_ID_CLOSING,		/* 关机动画/提示页 */
	PAGE_ID_SHUT_DOWN,		/* 关机状态页面 (预留: 不显示) */
	PAGE_ID_APP_WEATHER,	/* 天气应用专属页面 */
	PAGE_ID_APP_SETTINGS,	/* 系统设置与 WiFi 配网页面 */
	PAGE_ID_APP_CLOCK,		/* 时钟与番茄钟专注应用页面 */
	PAGE_ID_MAX				/* 项目页面数哨兵: 必须小于 dispPAGE_REG_MAX, 勿删 */
}MDPageId_E;

typedef enum
{
	DISP_SCENE_NONE = 0,		/* 无映射: 保持当前场景 (DS_ERR/未知状态) */
	DISP_SCENE_INIT,			/* 初始化场景 (单步): 系统就绪前常驻 INIT 页 (未就绪门控) */
	DISP_SCENE_POWER_ON,		/* 开机场景: BOOT -> WORK */
	DISP_SCENE_POWER_OFF,		/* 关机场景: CLOSING -> SHUT_DOWN */
	DISP_SCENE_UPDATE,			/* 升级场景 (单步) */
	DISP_SCENE_ENG,				/* 工程模式场景 (单步) */
	DISP_SCENE_MAX
}MDSceneId_E;

/* 天气类型枚举 */
typedef enum
{
	WEATHER_SUNNY = 0,		/* 晴 */
	WEATHER_CLOUDY,			/* 多云 */
	WEATHER_OVERCAST,		/* 阴 */
	WEATHER_RAIN,			/* 雨 */
	WEATHER_NIGHT_SUNNY,	/* 晴夜 */
	WEATHER_NIGHT_CLOUDY,	/* 多云夜 */
	WEATHER_NIGHT_OVERCAST,	/* 阴夜 */
	WEATHER_NIGHT_RAIN,		/* 雨夜 */
	WEATHER_MAX
}Weather_E;

/* 逐时趋势微节点 (5 个代表时段: 现在, +3h, +6h, +9h, +12h 或固定代表时刻) */
typedef struct
{
	uint8_t				ucHour;				/* 时刻 (0~23, 0xFF表示"现在") */
	int16_t				sTempX10;			/* 气温×0.1℃ */
	uint8_t				ucWeatherCode;		/* WMO 天气编码 */
}WeatherHourlyNode_T;

/* 3 日预报条目 */
typedef struct
{
	int16_t				sMinTempX10;		/* 最低气温×0.1℃ */
	int16_t				sMaxTempX10;		/* 最高气温×0.1℃ */
	uint8_t				ucWeatherCode;		/* WMO 天气编码 */
	char				saDesc[32];			/* 简要特征，如 "晴朗升温 · 紫外线中等" */
}WeatherDailyNode_T;

/* WiFi 扫描与连接状态 */
#define			dispWIFI_MAX_SCAN_ITEMS					(6U)	/* UI 固定复用 6 个热点槽位 */

typedef enum
{
	WIFI_CONN_IDLE = 0,
	WIFI_CONN_SCANNING,	/* 正在扫描 */
	WIFI_CONN_CONNECTING,	/* 正在握手获取 IP */
	WIFI_CONN_CONNECTED,	/* 已成功连接 */
	WIFI_CONN_FAILED_AUTH,	/* 密码错误或鉴权失败 */
	WIFI_CONN_FAILED_TIMEOUT,	/* 连接超时 */
}WifiConnState_E;

typedef struct
{
	char				saSsid[33];			/* 热点名称 (UTF-8, 最长32+1) */
	int8_t				cRssi;				/* 信号强度 dBm (-100 ~ 0) */
	uint8_t				ucAuthMode;			/* 认证模式 (0=开放, 3=WPA2 等) */
	bool				bSecure;			/* true=加密(非开放), false=开放 */
	bool				bConnected;			/* 是否为当前已连接热点 */
}WifiApNode_T;

/* 统一显示数据原子快照结构体 */
struct DispDataSnapshot_T
{
	uint8_t				ucDevState;				/* 设备运行状态 (场景路由依据, 见 eDisp_MapDevStateToScene) */
	uint8_t				ucSoc;					/* 电池剩余百分比 (0~100) */
	uint8_t				ucChgState;				/* 充电状态: 0=未充, 1=慢充, 2=快充 */
	uint16_t			usInPwr;				/* 当前总输入功率 (W) */
	uint16_t			usOutPwr;				/* 当前总输出功率 (W) */
	uint16_t			usChgFullTimeMin;		/* 充满剩余时间 (分钟) */
	uint16_t			usDisChgEmptyTimeMin;	/* 放空剩余时间 (分钟) */
	uint16_t			usPrimaryErrCode;		/* 主告警轮显错误码 (0 为无故障, 源自 usDisp_ErrCodeDisplay) */
	uint16_t			usSysErrCode;			/* 系统故障位图镜像 (tSysInfo.uErrCode.usCode) */
	uint32_t			ulPortActiveFlags;		/* 各端口稳态激活位图 */
	uint32_t			ulPortBlinkFlags;		/* 各端口错误态位图 */
	bool				bBatErr;				/* 电池硬件故障标志 */
	bool				bBatLock;				/* 电池保护锁定标志 */

	/* ---- 主页 UI 扩展字段 (追加于既有字段之后) ---- */
	int16_t				sTempX10;				/* 室内温度×0.1℃ (源:  换算, 0x7FFF表示未就绪) */
	uint8_t				ucHumidity;				/* 室内湿度 0~100 %RH (0xFF表示未就绪) */
	uint8_t				ucSignalLevel;			/* 网络信号格数 0~5 */
	uint8_t				ucLocalHour;			/* 导航栏本地时 (0~23, 0xFF=未对时) */
	uint8_t				ucLocalMin;				/* 导航栏本地分 (0~59, 0xFF=未对时) */
	uint8_t				ucLocalSec;				/* 本地秒 (0~59, 0xFF=未对时) */
	uint8_t				ucLocalMon;				/* 本地月 (1~12) */
	uint8_t				ucLocalDay;				/* 本地日 (1~31) */
	uint8_t				ucLocalWday;			/* 本地星期 (0~6, 0=周日) */
	bool				bNetSynced;				/* 网络时间是否已同步 */
	bool				bWeatherValid;			/* 天气数据是否已成功获取并有效 */
	uint8_t				eWeather;				/* Weather_E */
	int16_t				sWeatherTempX10;		/* 室外天气气温×0.1℃ */
	char				saWeatherDesc[16];		/* 中文天气描述 (如 "晴", "多云", "阴", "小雨") */
	char				saWeatherCity[32];		/* 城市显示名称 (如 "深圳" 或 "北京") */

	/* ---- 天气应用 UI 扩展字段 (追加于主页既有字段之后) ---- */
	int16_t				sWeatherFeelsTempX10;	/* 体感温度×0.1℃ */
	int16_t				sWeatherTempMinX10;		/* 当天最低气温×0.1℃ */
	int16_t				sWeatherTempMaxX10;		/* 当天最高气温×0.1℃ */
	uint16_t			usWindSpeedX10;			/* 风速×0.1 km/h */
	int16_t				sWindDirection;			/* 风向角 0~360° */
	uint8_t				ucOutdoorHumi;			/* 室外相对湿度 0~100 %RH */
	uint16_t			usPressureHpa;			/* 大气压强 hPa */
	bool				bIsDay;					/* 昼夜标志 (true=白天, false=夜间) */
	WeatherHourlyNode_T	taHourly[5];			/* 24H 5 个代表节点 */
	WeatherDailyNode_T	taDaily[3];				/* 未来 3 日预报 */

	/* ---- 系统设置与 WiFi 配网 UI 扩展字段 ---- */
	bool				bWifiEnabled;			/* WiFi 总开关状态 */
	uint8_t				eWifiState;				/* 当前 WiFi 状态机 (WifiConnState_E) */
	uint8_t				ucWifiApCount;			/* 实际扫描到的有效热点数 (0~6) */
	uint8_t				ucWifiListSeq;			/* 列表更新序列号 (变化时触发 UI 重绘) */
	char				saConnectedSsid[33];	/* 当前已连接的 SSID (未连接为空) */
	char				saLocalIp[16];			/* 本地 IPv4 地址，如 "192.168.1.108" */
	WifiApNode_T		taWifiApList[dispWIFI_MAX_SCAN_ITEMS];
};

//****************************************************Globals*******************************************************************//

//****************************************************Extern********************************************************************//
void vDisp_DataSetEnv(int16_t s_temp_x10, uint8_t uc_humi);
void vDisp_DataSetNetTime(uint8_t h, uint8_t m, uint8_t s);
void vDisp_DataSetWeather(Weather_E e_weather);
void vDisp_DataSetWifiState(bool b_enabled, uint8_t uc_state, const char *pc_ip);

/*----------------框架数据钩子 (DispOps_T 装配)----------------*/
/* 快照获取 (仅显示任务调用): 项目持有快照缓冲, 框架只读指针, 不做栈拷贝 */
const DispDataSnapshot_T *pDisp_DataSnapshot(void);

/* 读取快照中的设备状态 (DispOps_T.ucGetDevState 实现) */
uint8_t ucDisp_DataGetDevState(const DispDataSnapshot_T *p_snapshot);

/* 快照捕获 (项目件内部: 页面首帧渲染前抓取一次完整快照) */
void vDisp_DataCaptureSnapshot(DispDataSnapshot_T *p_snapshot);

/* 息屏倒计时生效判定 (DispOps_T.bAutoOffArmed 实现) */
bool bDisp_DataAutoOffArmed(uint8_t uc_dev_state);

/* 设备状态 -> 场景 映射 (overlay 触发状态返回 dispSCENE_NONE, 由框架 overlay 电平评估处理) */
DispScene_E eDisp_MapDevStateToScene(uint8_t uc_dev_state);

/* 场景 -> 步骤表 查询 (返回表首地址, 步数经 p_num 回填; 无效场景返回 NULL) */
const DispFlowStep_T *pDisp_GetSceneSteps(DispScene_E e_scene, uint8_t *p_num);

/* 场景入口步选择 (处理"关机后再开机跳过 INIT""工程/升级退回直接进 WORK"等边界) */
uint8_t ucDisp_SceneEntryStep(DispScene_E e_scene, const DispDataSnapshot_T *p_snapshot);

#endif  /* boardDISPLAY_EN */

#ifdef __cplusplus
}
#endif  /* __cplusplus */

#endif  /* MD_DISPLAY_DATA_H_ */
