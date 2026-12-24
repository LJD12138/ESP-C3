/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display
 * File    : md_display_data.c
 * Date    : 2026-10-10
 * Author  : LJD(291483914@qq.com)
 * Desc    : UniDisplay 数据快照池实现 - 全局状态原子快照捕获与设备状态路由表
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 *******************************************************************************************************************************/

//****************************************************Includes******************************************************************//
#include <time.h>
#include <sys/time.h>
#include <string.h>
#include <math.h>

#include "MD_Display/md_display_data.h"

#if (boardDISPLAY_EN)
#include "uni_disp_port.h"
#include "Sys/sys_task.h"
#include "MD_Display/md_display_task.h"
#include "BSP/bsp_gxhtc3_temp_humi.h"

#if (boardWIFI_EN)
#include "esp_wifi_types.h"
#include "WiFi/wifi_task.h"
#endif  /* boardWIFI_EN */

//****************************************************Macros********************************************************************//

//****************************************************Parameter Initialization**************************************************//
static int16_t   s_s_env_temp_x10 = 0x7FFF;
static uint8_t   s_uc_env_humi    = 0xFF;
static uint8_t   s_uc_net_h       = 0xFF;
static uint8_t   s_uc_net_m       = 0xFF;
static uint8_t   s_uc_net_s       = 0xFF;
static Weather_E    s_e_weather      = WEATHER_SUNNY;
static bool         s_b_weather_set  = false;

/* 框架每帧读取的快照缓冲 (仅显示任务写/读, 无跨任务共享) */
static DispDataSnapshot_T tDispSnapshot;

//****************************************************Function Declaration******************************************************//
#if (boardWIFI_EN)
static Weather_E prv_eMapWeatherCode(uint8_t uc_code, bool b_is_day);
static uint8_t   prv_ucCalcSignalLevel(int8_t c_rssi, WiFiConnectState_E e_state);
#endif  /* boardWIFI_EN */

/***********************************************************************************************************************
 * 函数功能    : 设置环境温湿度数据
 * 说明(备注)  : 供传感器任务或驱动层在换算后调用
 * 传入参数    : s_temp_x10: 室内温度×0.1℃, uc_humi: 室内湿度 %RH
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vDisp_DataSetEnv(int16_t s_temp_x10, uint8_t uc_humi)
{
	mainENTER_CRITICAL();
	s_s_env_temp_x10 = s_temp_x10;
	s_uc_env_humi    = uc_humi;
	mainEXIT_CRITICAL();
}

/***********************************************************************************************************************
 * 函数功能    : 设置网络同步时间
 * 说明(备注)  : 供网络/SNTP任务同步后显式注入
 * 传入参数    : h: 时, m: 分, s: 秒
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vDisp_DataSetNetTime(uint8_t h, uint8_t m, uint8_t s)
{
	mainENTER_CRITICAL();
	s_uc_net_h = h;
	s_uc_net_m = m;
	s_uc_net_s = s;
	mainEXIT_CRITICAL();
}

/***********************************************************************************************************************
 * 函数功能    : 设置网络天气类型
 * 说明(备注)  : 供天气更新任务拉取后调用
 * 传入参数    : e_weather: 天气枚举
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vDisp_DataSetWeather(Weather_E e_weather)
{
	mainENTER_CRITICAL();
	s_e_weather     = e_weather;
	s_b_weather_set = true;
	mainEXIT_CRITICAL();
}

/***********************************************************************************************************************
 * 函数功能    : 获取当前全局数据快照
 * 说明(备注)  : 临界区保护读取全局状态、功率与标志位，实现单向原子输入
 * 传入参数    : 无
 * 输出参数    : p_snapshot: 快照存放结构体指针
 * 返回值      : 无
 ************************************************************************************************************************/
void vDisp_DataCaptureSnapshot(DispDataSnapshot_T *p_snapshot)
{
	if (p_snapshot == NULL)
		return;

	mainENTER_CRITICAL();

	/*----------------系统状态与功率----------------*/
	p_snapshot->ucDevState   = (uint8_t)tSysInfo.eDevState;
	p_snapshot->usSysErrCode = tSysInfo.uErrCode.usCode;
	p_snapshot->usInPwr      = tSysInfo.usInPwr;
	p_snapshot->usOutPwr     = tSysInfo.usOutPwr;

	/*----------------端口与电池预留状态 (已裁剪外设置零)----------------*/
	p_snapshot->ulPortActiveFlags    = 0;
	p_snapshot->ulPortBlinkFlags     = 0;
	p_snapshot->bBatErr              = false;
	p_snapshot->bBatLock             = false;
	p_snapshot->ucSoc                = 0;
	p_snapshot->usChgFullTimeMin     = 0;
	p_snapshot->usDisChgEmptyTimeMin = 0;

	/*----------------环境温湿度数据读取----------------*/
	if (s_s_env_temp_x10 != 0x7FFF)
	{
		p_snapshot->sTempX10   = s_s_env_temp_x10;
		p_snapshot->ucHumidity = s_uc_env_humi;
	}
	else if (bGxhtc3_IsIfaceInited())
	{
		p_snapshot->sTempX10   = sGxhtc3_GetTempX10();
		p_snapshot->ucHumidity = ucGxhtc3_GetHumi();
	}
	else
	{
		p_snapshot->sTempX10   = 0x7FFF;
		p_snapshot->ucHumidity = 0xFF;
	}

	mainEXIT_CRITICAL();

	/*----------------低频量 (依赖访问函数, 显示任务单读者直读安全)----------------*/
	p_snapshot->ucChgState       = (uint8_t)cSys_IsChgState();
	p_snapshot->usPrimaryErrCode = usDisp_ErrCodeDisplay();

	/*----------------WiFi 状态、时间和天气读取----------------*/
	#if (boardWIFI_EN)
	p_snapshot->ucSignalLevel = prv_ucCalcSignalLevel(tWiFiInfo.cRssi, tWiFiInfo.eState);

	if (bWiFi_SntpIsSynced())
	{
		time_t now = 0;
		struct tm timeinfo;
		time(&now);
		localtime_r(&now, &timeinfo);

		p_snapshot->ucLocalHour = (uint8_t)timeinfo.tm_hour;
		p_snapshot->ucLocalMin  = (uint8_t)timeinfo.tm_min;
		p_snapshot->ucLocalSec  = (uint8_t)timeinfo.tm_sec;
		p_snapshot->ucLocalMon  = (uint8_t)(timeinfo.tm_mon + 1);
		p_snapshot->ucLocalDay  = (uint8_t)timeinfo.tm_mday;
		p_snapshot->ucLocalWday = (uint8_t)timeinfo.tm_wday;
		p_snapshot->bNetSynced  = true;
	}
	else
	{
		p_snapshot->ucLocalHour = 0xFF;
		p_snapshot->ucLocalMin  = 0xFF;
		p_snapshot->ucLocalSec  = 0xFF;
		p_snapshot->ucLocalMon  = 0;
		p_snapshot->ucLocalDay  = 0;
		p_snapshot->ucLocalWday = 0;
		p_snapshot->bNetSynced  = false;
	}

	WiFiLocationInfo_T t_loc;
	if (bWiFi_LocationGetInfo(&t_loc) && t_loc.bValid && t_loc.saCityDisplay[0] != '\0')
	{
		strncpy(p_snapshot->saWeatherCity, t_loc.saCityDisplay, sizeof(p_snapshot->saWeatherCity) - 1);
		p_snapshot->saWeatherCity[sizeof(p_snapshot->saWeatherCity) - 1] = '\0';
	}
	else
	{
		strncpy(p_snapshot->saWeatherCity, "北京 (朝阳)", sizeof(p_snapshot->saWeatherCity) - 1);
		p_snapshot->saWeatherCity[sizeof(p_snapshot->saWeatherCity) - 1] = '\0';
	}

	if (bWiFi_WeatherIsValid())
	{
		WiFiWeatherInfo_T t_w;
		if (bWiFi_WeatherGetInfo(&t_w))
		{
			p_snapshot->bWeatherValid        = true;
			p_snapshot->eWeather             = (uint8_t)prv_eMapWeatherCode(t_w.ucWeatherCode, t_w.bIsDay);
			p_snapshot->sWeatherTempX10      = (int16_t)roundf(t_w.fTemperature * 10.0f);
			p_snapshot->bIsDay               = t_w.bIsDay;
			p_snapshot->sWeatherFeelsTempX10 = (int16_t)roundf(t_w.fTemperature * 10.0f) - 8;
			p_snapshot->sWeatherTempMinX10   = 110;
			p_snapshot->sWeatherTempMaxX10   = 190;
			p_snapshot->usWindSpeedX10       = (uint16_t)roundf(t_w.fWindSpeed * 10.0f);
			p_snapshot->sWindDirection       = t_w.sWindDirection;
			p_snapshot->ucOutdoorHumi        = 68;
			p_snapshot->usPressureHpa        = 1016;
			strncpy(p_snapshot->saWeatherDesc, t_w.saWeatherDesc, sizeof(p_snapshot->saWeatherDesc) - 1);
			p_snapshot->saWeatherDesc[sizeof(p_snapshot->saWeatherDesc) - 1] = '\0';
		}
		else
		{
			p_snapshot->bWeatherValid        = false;
			p_snapshot->eWeather             = (uint8_t)WEATHER_OVERCAST;
			p_snapshot->sWeatherTempX10      = 166;
			p_snapshot->sWeatherFeelsTempX10 = 158;
			p_snapshot->sWeatherTempMinX10   = 110;
			p_snapshot->sWeatherTempMaxX10   = 190;
			p_snapshot->usWindSpeedX10       = 44;
			p_snapshot->sWindDirection       = 38;
			p_snapshot->ucOutdoorHumi        = 68;
			p_snapshot->usPressureHpa        = 1016;
			p_snapshot->bIsDay               = true;
			strncpy(p_snapshot->saWeatherDesc, "阴天", sizeof(p_snapshot->saWeatherDesc) - 1);
			p_snapshot->saWeatherDesc[sizeof(p_snapshot->saWeatherDesc) - 1] = '\0';
		}
	}
	else
	{
		p_snapshot->bWeatherValid        = false;
		p_snapshot->eWeather             = (uint8_t)WEATHER_OVERCAST;
		p_snapshot->sWeatherTempX10      = 166;
		p_snapshot->sWeatherFeelsTempX10 = 158;
		p_snapshot->sWeatherTempMinX10   = 110;
		p_snapshot->sWeatherTempMaxX10   = 190;
		p_snapshot->usWindSpeedX10       = 44;
		p_snapshot->sWindDirection       = 38;
		p_snapshot->ucOutdoorHumi        = 68;
		p_snapshot->usPressureHpa        = 1016;
		p_snapshot->bIsDay               = true;
		strncpy(p_snapshot->saWeatherDesc, "阴天", sizeof(p_snapshot->saWeatherDesc) - 1);
		p_snapshot->saWeatherDesc[sizeof(p_snapshot->saWeatherDesc) - 1] = '\0';
	}

	#else
	p_snapshot->ucSignalLevel        = 0;
	p_snapshot->bNetSynced           = false;
	p_snapshot->ucLocalHour          = 0xFF;
	p_snapshot->bWeatherValid        = false;
	p_snapshot->eWeather             = (uint8_t)WEATHER_OVERCAST;
	p_snapshot->sWeatherTempX10      = 166;
	p_snapshot->sWeatherFeelsTempX10 = 158;
	p_snapshot->sWeatherTempMinX10   = 110;
	p_snapshot->sWeatherTempMaxX10   = 190;
	p_snapshot->usWindSpeedX10       = 44;
	p_snapshot->sWindDirection       = 38;
	p_snapshot->ucOutdoorHumi        = 68;
	p_snapshot->usPressureHpa        = 1016;
	p_snapshot->bIsDay               = true;
	strncpy(p_snapshot->saWeatherDesc, "阴天", sizeof(p_snapshot->saWeatherDesc) - 1);
	p_snapshot->saWeatherDesc[sizeof(p_snapshot->saWeatherDesc) - 1] = '\0';
	strncpy(p_snapshot->saWeatherCity, "北京 (朝阳)", sizeof(p_snapshot->saWeatherCity) - 1);
	p_snapshot->saWeatherCity[sizeof(p_snapshot->saWeatherCity) - 1] = '\0';
	#endif  /* boardWIFI_EN */

	/* 离线保底/默认基准逐时节点与多日预报数据 (保证离线时界面不空白) */
	static const WeatherHourlyNode_T s_tDefaultHourly[5] = {
		{ 0xFF, 166, 3 },	/* 现在: 16.6℃, 阴 */
		{ 12,   182, 2 },	/* 12:00: 18.2℃, 多云 */
		{ 15,   190, 2 },	/* 15:00: 19.0℃, 多云 */
		{ 18,   155, 61 },	/* 18:00: 15.5℃, 雨 */
		{ 21,   132, 61 },	/* 21:00: 13.2℃, 雨夜 */
	};
	static const WeatherDailyNode_T s_tDefaultDaily[3] = {
		{ 120, 210, 0,  "晴朗升温 · 紫外线中等" },
		{ 100, 170, 61, "小雨转阴 · 降水概率 70%" },
		{ 110, 190, 2,  "多云转晴 · 适宜出行" },
	};
	memcpy(p_snapshot->taHourly, s_tDefaultHourly, sizeof(s_tDefaultHourly));
	memcpy(p_snapshot->taDaily, s_tDefaultDaily, sizeof(s_tDefaultDaily));

	/* ---- 系统设置与 WiFi 配网快照字段填充 ---- */
	#if (boardWIFI_EN)
	p_snapshot->bWifiEnabled = (tWiFiInfo.eState != WIFI_STATE_STOPPED);

	if (tWiFiInfo.eState == WIFI_STATE_CONNECTED)
	{
		strncpy(p_snapshot->saConnectedSsid, tWiFiInfo.saSsid, sizeof(p_snapshot->saConnectedSsid) - 1);
		p_snapshot->saConnectedSsid[sizeof(p_snapshot->saConnectedSsid) - 1] = '\0';
		strncpy(p_snapshot->saLocalIp, tWiFiInfo.saIpAddr, sizeof(p_snapshot->saLocalIp) - 1);
		p_snapshot->saLocalIp[sizeof(p_snapshot->saLocalIp) - 1] = '\0';
	}
	else
	{
		p_snapshot->saConnectedSsid[0] = '\0';
		strncpy(p_snapshot->saLocalIp, "--", sizeof(p_snapshot->saLocalIp) - 1);
		p_snapshot->saLocalIp[sizeof(p_snapshot->saLocalIp) - 1] = '\0';
	}

	if (bWiFi_IsScanning())
	{
		p_snapshot->eWifiState = WIFI_CONN_SCANNING;
	}
	else if (tWiFiInfo.eState == WIFI_STATE_CONNECTING)
	{
		p_snapshot->eWifiState = WIFI_CONN_CONNECTING;
	}
	else if (tWiFiInfo.eState == WIFI_STATE_CONNECTED)
	{
		p_snapshot->eWifiState = WIFI_CONN_CONNECTED;
	}
	else if (tWiFiInfo.eState == WIFI_STATE_CONNECT_FAILED)
	{
		p_snapshot->eWifiState = WIFI_CONN_FAILED_TIMEOUT;
	}
	else
	{
		p_snapshot->eWifiState = WIFI_CONN_IDLE;
	}

	uint8_t uc_slot = 0;

	/* 若当前已连接，首槽位展示当前已连接热点 */
	if (tWiFiInfo.eState == WIFI_STATE_CONNECTED && tWiFiInfo.saSsid[0] != '\0')
	{
		strncpy(p_snapshot->taWifiApList[uc_slot].saSsid, tWiFiInfo.saSsid, sizeof(p_snapshot->taWifiApList[uc_slot].saSsid) - 1);
		p_snapshot->taWifiApList[uc_slot].saSsid[sizeof(p_snapshot->taWifiApList[uc_slot].saSsid) - 1] = '\0';
		p_snapshot->taWifiApList[uc_slot].cRssi     = tWiFiInfo.cRssi;
		p_snapshot->taWifiApList[uc_slot].ucAuthMode = (strlen(tWiFiInfo.saPassword) > 0) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
		p_snapshot->taWifiApList[uc_slot].bSecure    = (p_snapshot->taWifiApList[uc_slot].ucAuthMode != WIFI_AUTH_OPEN);
		p_snapshot->taWifiApList[uc_slot].bConnected = true;
		uc_slot++;
	}

	/* 从扫描结果中填充其余槽位 (已按信号由强到弱排序，去重当前连接项) */
	if (tWiFiInfo.tScan.usCachedApNum > 0)
	{
		for (uint16_t i = 0; i < tWiFiInfo.tScan.usCachedApNum && uc_slot < dispWIFI_MAX_SCAN_ITEMS; i++)
		{
			const WiFiScanApItem_T *p_src = &tWiFiInfo.tScan.taApList[i];
			if (p_src->saSsid[0] == '\0')
				continue;

			/* 若与已展示的连接项重合则跳过 */
			if (tWiFiInfo.eState == WIFI_STATE_CONNECTED && strcmp(p_src->saSsid, tWiFiInfo.saSsid) == 0)
				continue;

			strncpy(p_snapshot->taWifiApList[uc_slot].saSsid, p_src->saSsid, sizeof(p_snapshot->taWifiApList[uc_slot].saSsid) - 1);
			p_snapshot->taWifiApList[uc_slot].saSsid[sizeof(p_snapshot->taWifiApList[uc_slot].saSsid) - 1] = '\0';
			p_snapshot->taWifiApList[uc_slot].cRssi     = p_src->cRssi;
			p_snapshot->taWifiApList[uc_slot].ucAuthMode = p_src->ucAuthMode;
			p_snapshot->taWifiApList[uc_slot].bSecure    = (p_src->ucAuthMode != WIFI_AUTH_OPEN);
			p_snapshot->taWifiApList[uc_slot].bConnected = false;
			uc_slot++;
		}
	}

	p_snapshot->ucWifiApCount = uc_slot;
	p_snapshot->ucWifiListSeq = (uint8_t)tWiFiInfo.tScan.usCachedApNum;

	#else
	p_snapshot->bWifiEnabled       = false;
	p_snapshot->eWifiState         = WIFI_CONN_IDLE;
	p_snapshot->ucWifiApCount      = 0;
	p_snapshot->ucWifiListSeq      = 0;
	p_snapshot->saConnectedSsid[0] = '\0';
	strncpy(p_snapshot->saLocalIp, "--", sizeof(p_snapshot->saLocalIp));
	memset(p_snapshot->taWifiApList, 0, sizeof(p_snapshot->taWifiApList));
	#endif  /* boardWIFI_EN */
}

/***********************************************************************************************************************
 * 函数功能    : 获取框架帧快照
 * 说明(备注)  : 项目持有快照缓冲, 框架只读指针; 仅显示任务调用 (单读者, 无跨任务共享)
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 快照指针 (始终有效)
 ************************************************************************************************************************/
const DispDataSnapshot_T *pDisp_DataSnapshot(void)
{
	vDisp_DataCaptureSnapshot(&tDispSnapshot);
	return &tDispSnapshot;
}

/***********************************************************************************************************************
 * 函数功能    : 读取快照中的设备状态
 * 说明(备注)  : DispOps_T.ucGetDevState 的项目实现; 通用件不感知快照字段
 * 传入参数    : p_snapshot: [IN] 快照指针 (可为 NULL)
 * 输出参数    : 无
 * 返回值      : 设备状态; 空指针返回 dispDEV_STATE_NONE
 ************************************************************************************************************************/
uint8_t ucDisp_DataGetDevState(const DispDataSnapshot_T *p_snapshot)
{
	if (p_snapshot == NULL)
		return dispDEV_STATE_NONE;

	return p_snapshot->ucDevState;
}

/***********************************************************************************************************************
 * 函数功能    : 更新 WiFi 运行状态与本地 IP
 * 传入参数    : b_enabled: 开关, uc_state: 状态机, pc_ip: IP 字符串
 ************************************************************************************************************************/
void vDisp_DataSetWifiState(bool b_enabled, uint8_t uc_state, const char *pc_ip)
{
	(void)b_enabled;
	(void)uc_state;
	(void)pc_ip;
}

#if (boardWIFI_EN)
/***********************************************************************************************************************
 * 函数功能    : WMO 天气代码映射为 Weather_E
 * 传入参数    : uc_code: WMO 天气编码
 * 返回值      : Weather_E
 ************************************************************************************************************************/
static Weather_E prv_eMapWeatherCode(uint8_t uc_code, bool b_is_day)
{
	if (b_is_day)
	{
		switch (uc_code)
		{
			case 0:
			case 1:
				return WEATHER_SUNNY;
			case 2:
				return WEATHER_CLOUDY;
			case 3:
			case 45:
			case 48:
				return WEATHER_OVERCAST;
			default:
				return WEATHER_RAIN;
		}
	}
	else
	{
		switch (uc_code)
		{
			case 0:
			case 1:
				return WEATHER_NIGHT_SUNNY;
			case 2:
				return WEATHER_NIGHT_CLOUDY;
			case 3:
			case 45:
			case 48:
				return WEATHER_NIGHT_OVERCAST;
			default:
				return WEATHER_NIGHT_RAIN;
		}
	}
}

/***********************************************************************************************************************
 * 函数功能    : 根据 RSSI 计算信号格数 0~5
 * 传入参数    : c_rssi: 信号强度 (dBm), e_state: 连接状态
 * 返回值      : 信号格数 0~5
 ************************************************************************************************************************/
static uint8_t prv_ucCalcSignalLevel(int8_t c_rssi, WiFiConnectState_E e_state)
{
	if (e_state != WIFI_STATE_CONNECTED)
		return 0;

	if (c_rssi >= -55)
		return 5;
	else if (c_rssi >= -66)
		return 4;
	else if (c_rssi >= -77)
		return 3;
	else if (c_rssi >= -88)
		return 2;
	else if (c_rssi >= -99)
		return 1;
	else
		return 0;
}
#endif  /* boardWIFI_EN */

/***********************************************************************************************************************
 * 函数功能    : 息屏倒计时生效判定
 * 说明(备注)  : 判断当前设备状态是否允许倒计时息屏 (仅工作状态参与倒计时递减)
 * 传入参数    : uc_dev_state: 当前设备状态枚举值
 * 输出参数    : 无
 * 返回值      : true: 允许倒计时递减; false: 暂停倒计时
 ************************************************************************************************************************/
bool bDisp_DataAutoOffArmed(uint8_t uc_dev_state)
{
	return (uc_dev_state == DS_WORK);
}

/*----------------场景步骤完成条件 (约束: 仅允许读入参快照与页面自身 static 进度, 禁止直读全局)----------------*/
/* BOOT 步: 系统已工作 (动画走满由 BOOT 页 bOnDone 自报, 与本草件与合成; 5s 兜底强制步进) */
static bool b_flow_done_boot(const DispDataSnapshot_T *p_snapshot, uint32_t ul_dwell_ms)
{
	(void)ul_dwell_ms;
	return (p_snapshot->ucDevState == DS_WORK);
}

/*----------------场景步骤表----------------*/
/* 初始化场景: 单步常驻, 退出全靠场景边界 (未就绪由 eDisp_MapDevStateToScene 门控映射到本场景) */
static const DispFlowStep_T s_tSceneInit[] = { {PAGE_ID_INIT, NULL, 0} };      /* 单步: 常驻 */

static const DispFlowStep_T s_tScenePowerOn[] =
{
	{PAGE_ID_BOOT, b_flow_done_boot, 5000},     /* 0: 动画走满(页 bOnDone 自报) ∧ DS_WORK, 5s 兜底强制步进 */
	{PAGE_ID_WORK, NULL,            0},         /* 1: 常驻 (WORK 组入口页, 天气/设置应用页经显式导航进入) */
};

static const DispFlowStep_T s_tScenePowerOff[] =
{
	{PAGE_ID_CLOSING,   NULL, 1600},            /* 0: 驻留 1600ms, 超时兜底步进 (页面自身 1500ms 关背光) */
	{PAGE_ID_SHUT_DOWN, NULL, 0},               /* 1: 常驻 */
};

static const DispFlowStep_T s_tSceneUpdate[] = { {PAGE_ID_UPDATE, NULL, 0} };        /* 单步: 常驻 */

#if (boardENG_MODE_EN)
static const DispFlowStep_T s_tSceneEng[]    = { {PAGE_ID_ENG_MODE, NULL, 0} };      /* 单步: 常驻 */
#endif  /* boardENG_MODE_EN */

/***********************************************************************************************************************
 * 函数功能    : 设备状态 -> 场景 映射表
 * 说明(备注)  : ① 未就绪门控: bDisp_PortIsSystemReady() 为假时无视设备状态, 一律映射初始化场景
 *                 (只允许 INIT 页, 含 DS_ERR 也不弹故障 overlay, 故障待就绪后由电平评估补入);
 *               ② 状态仅在场景边界生效; DS_ERR 返回 DISP_SCENE_NONE, 由框架 overlay 以电平语义处理
 * 传入参数    : uc_dev_state: 当前设备状态
 * 输出参数    : 无
 * 返回值      : 目标场景
 ************************************************************************************************************************/
DispScene_E eDisp_MapDevStateToScene(uint8_t uc_dev_state)
{
	/* 未就绪门控: 初始化完成前只允许初始化页 */
	if (!bDisp_PortIsSystemReady())
		return DISP_SCENE_INIT;

	switch ((DevState_E)uc_dev_state)
	{
		case DS_INIT:       return DISP_SCENE_INIT;         /* 就绪但状态未进入开机方向: 仍驻留初始化场景 */
		case DS_BOOTING:
		case DS_WORK:       return DISP_SCENE_POWER_ON;
		case DS_CLOSING:
		case DS_SHUT_DOWN:  return DISP_SCENE_POWER_OFF;
		#if (boardUPDATE)
		case DS_UPDATE_MODE: return DISP_SCENE_UPDATE;
		#endif  /* boardUPDATE */
		#if (boardENG_MODE_EN)
		case DS_ENG_MODE:   return DISP_SCENE_ENG;
		#endif  /* boardENG_MODE_EN */
		default:            return DISP_SCENE_NONE;        /* DS_ERR 由 overlay 电平处理; 未知状态保持 */
	}
}

/***********************************************************************************************************************
 * 函数功能    : 场景 -> 步骤表 查询
 * 说明(备注)  : 返回表首地址, 步数经 p_num 回填; 无效场景返回 NULL (步数 0)
 * 传入参数    : e_scene: 目标场景
 * 输出参数    : p_num: 步数回填指针 (可为 NULL)
 * 返回值      : 步骤表首地址; 无效场景返回 NULL
 ************************************************************************************************************************/
const DispFlowStep_T *pDisp_GetSceneSteps(DispScene_E e_scene, uint8_t *p_num)
{
	const DispFlowStep_T *p_table = NULL;
	uint8_t uc_num = 0;

	switch (e_scene)
	{
		case DISP_SCENE_INIT:
		{
			p_table = s_tSceneInit;
			uc_num  = (uint8_t)mainARRAY_SIZE(s_tSceneInit);
		}
		break;

		case DISP_SCENE_POWER_ON:
		{
			p_table = s_tScenePowerOn;
			uc_num  = (uint8_t)mainARRAY_SIZE(s_tScenePowerOn);
		}
		break;

		case DISP_SCENE_POWER_OFF:
		{
			p_table = s_tScenePowerOff;
			uc_num  = (uint8_t)mainARRAY_SIZE(s_tScenePowerOff);
		}
		break;

		case DISP_SCENE_UPDATE:
		{
			p_table = s_tSceneUpdate;
			uc_num  = (uint8_t)mainARRAY_SIZE(s_tSceneUpdate);
		}
		break;

		#if (boardENG_MODE_EN)
		case DISP_SCENE_ENG:
		{
			p_table = s_tSceneEng;
			uc_num  = (uint8_t)mainARRAY_SIZE(s_tSceneEng);
		}
		break;
		#endif  /* boardENG_MODE_EN */

		default:
		{
		}
		break;
	}

	if (p_num != NULL)
		*p_num = uc_num;

	return p_table;
}

/***********************************************************************************************************************
 * 函数功能    : 场景入口步选择
 * 说明(备注)  : 处理"关机后再开机跳过 INIT""工程/升级退回直接进 WORK""已关机直接进入 SHUT_DOWN"等边界;
 *               前置: 能进入开机场景即已就绪 (未就绪由 eDisp_MapDevStateToScene 门控在初始化场景)
 * 传入参数    : e_scene: 目标场景; p_snapshot: 快照数据
 * 输出参数    : 无
 * 返回值      : 入口步骤索引
 ************************************************************************************************************************/
uint8_t ucDisp_SceneEntryStep(DispScene_E e_scene, const DispDataSnapshot_T *p_snapshot)
{
	if (p_snapshot == NULL)
		return 0U;

	if (e_scene == DISP_SCENE_POWER_ON)
		return (p_snapshot->ucDevState == DS_BOOTING) ? 0U : 1U;   /* BOOT 步 / WORK 步 */

	if (e_scene == DISP_SCENE_POWER_OFF)
		return (p_snapshot->ucDevState == DS_CLOSING) ? 0U : 1U;   /* CLOSING 步 / SHUT_DOWN 步 */

	return 0U;        /* 默认从首步进入 */
}

#endif  /* boardDISPLAY_EN */
