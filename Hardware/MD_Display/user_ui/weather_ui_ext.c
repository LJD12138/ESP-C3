/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display\user_ui
 * File    : weather_ui_ext.c
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : 天气应用 UI 扩展控制逻辑实现 (Tileview横滑/8态序列帧/动态徽章/微柱状图与预报直驱)
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 *******************************************************************************************************************************/

//****************************************************Includes******************************************************************//
#include <stdio.h>
#include <string.h>

#include "weather_ui_ext.h"

#if (boardDISPLAY_EN)
#include "lvgl.h"
#include "eez_ui/screens.h"
#include "eez_ui/images.h"
#include "eez_ui/vars.h"

//****************************************************Macros********************************************************************//

//****************************************************Parameter Initialization**************************************************//
static bool      s_b_weather_anim_active = false;
static uint32_t  s_ul_last_anim_tick     = 0;
static uint8_t   s_uc_anim_frame_idx     = 0;
static Weather_E s_e_weather             = WEATHER_OVERCAST;

/* 8 态天气 × 8 帧动效序列查表 (复用既有 images.h 资产) */
static const lv_img_dsc_t * const s_apWeatherFrames[WEATHER_MAX][8] = {
	[WEATHER_SUNNY]          = { &img_anim_sunny_00,          &img_anim_sunny_01,          &img_anim_sunny_02,          &img_anim_sunny_03,
	                             &img_anim_sunny_04,          &img_anim_sunny_05,          &img_anim_sunny_06,          &img_anim_sunny_07 },
	[WEATHER_CLOUDY]         = { &img_anim_cloudy_00,         &img_anim_cloudy_01,         &img_anim_cloudy_02,         &img_anim_cloudy_03,
	                             &img_anim_cloudy_04,         &img_anim_cloudy_05,         &img_anim_cloudy_06,         &img_anim_cloudy_07 },
	[WEATHER_OVERCAST]       = { &img_anim_overcast_00,       &img_anim_overcast_01,       &img_anim_overcast_02,       &img_anim_overcast_03,
	                             &img_anim_overcast_04,       &img_anim_overcast_05,       &img_anim_overcast_06,       &img_anim_overcast_07 },
	[WEATHER_RAIN]           = { &img_anim_rain_00,           &img_anim_rain_01,           &img_anim_rain_02,           &img_anim_rain_03,
	                             &img_anim_rain_04,           &img_anim_rain_05,           &img_anim_rain_06,           &img_anim_rain_07 },
	[WEATHER_NIGHT_SUNNY]    = { &img_anim_night_sunny_00,    &img_anim_night_sunny_01,    &img_anim_night_sunny_02,    &img_anim_night_sunny_03,
	                             &img_anim_night_sunny_04,    &img_anim_night_sunny_05,    &img_anim_night_sunny_06,    &img_anim_night_sunny_07 },
	[WEATHER_NIGHT_CLOUDY]   = { &img_anim_night_cloudy_00,   &img_anim_night_cloudy_01,   &img_anim_night_cloudy_02,   &img_anim_night_cloudy_03,
	                             &img_anim_night_cloudy_04,   &img_anim_night_cloudy_05,   &img_anim_night_cloudy_06,   &img_anim_night_cloudy_07 },
	[WEATHER_NIGHT_OVERCAST] = { &img_anim_night_overcast_00, &img_anim_night_overcast_01, &img_anim_night_overcast_02, &img_anim_night_overcast_03,
	                             &img_anim_night_overcast_04, &img_anim_night_overcast_05, &img_anim_night_overcast_06, &img_anim_night_overcast_07 },
	[WEATHER_NIGHT_RAIN]     = { &img_anim_night_rain_00,     &img_anim_night_rain_01,     &img_anim_night_rain_02,     &img_anim_night_rain_03,
	                             &img_anim_night_rain_04,     &img_anim_night_rain_05,     &img_anim_night_rain_06,     &img_anim_night_rain_07 },
};

/* 16×16 迷你天气图标查表 (方案 A 8 态 1:1 精准对齐) */
static const lv_img_dsc_t * const s_apMiniWeatherIcons[WEATHER_MAX] = {
	[WEATHER_SUNNY]          = &img_ic_mini_sunny,
	[WEATHER_CLOUDY]         = &img_ic_mini_cloudy,
	[WEATHER_OVERCAST]       = &img_ic_mini_overcast,
	[WEATHER_RAIN]           = &img_ic_mini_rain,
	[WEATHER_NIGHT_SUNNY]    = &img_ic_mini_night_sunny,
	[WEATHER_NIGHT_CLOUDY]   = &img_ic_mini_night_cloudy,
	[WEATHER_NIGHT_OVERCAST] = &img_ic_mini_night_overcast,
	[WEATHER_NIGHT_RAIN]     = &img_ic_mini_night_rain,
};

/* 8 方位中文转换表 */
static const char * const s_apcWindDir8[8] = {
	"北风", "东北风", "东风", "东南风", "南风", "西南风", "西风", "西北风"
};

//****************************************************Function Declaration******************************************************//
static Weather_E prv_eMapWmoToWeather(uint8_t uc_wmo, bool b_is_day);
static void      prv_vUpdateNavBar(const DispDataSnapshot_T *p_data);
static void      prv_vUpdateTile0DynamicStyles(const DispDataSnapshot_T *p_data);
static void      prv_vUpdateTile1Forecast(const DispDataSnapshot_T *p_data);

/***********************************************************************************************************************
 * 函数功能    : 天气应用 UI 初始化
 * 说明(备注)  : 重置状态机与帧计数
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vWeatherUi_Init(void)
{
	s_b_weather_anim_active = false;
	s_ul_last_anim_tick     = 0;
	s_uc_anim_frame_idx     = 0;
	s_e_weather             = WEATHER_OVERCAST;
}

/***********************************************************************************************************************
 * 函数功能    : 启动天气动态动效
 * 说明(备注)  : 进页时调用，开启序列帧定时换帧
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vWeatherUi_AnimaEnter(void)
{
	s_b_weather_anim_active = true;
	s_ul_last_anim_tick     = lv_tick_get();
	s_uc_anim_frame_idx     = 0;
}

/***********************************************************************************************************************
 * 函数功能    : 停止天气动态动效
 * 说明(备注)  : 退页时调用，挂起换帧，消除后台无效刷新
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vWeatherUi_AnimaStop(void)
{
	s_b_weather_anim_active = false;
}

/***********************************************************************************************************************
 * 函数功能    : 天气动效单时基推进 (ManualTick)
 * 说明(备注)  : 滑动视口期间挂起切帧，消除触控滑动卡顿
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vWeatherUi_ManualTick(void)
{
	if (!s_b_weather_anim_active || (objects.weather_hero_anim_img == NULL))
		return;

	/* 性能红线：若视口正在被触控滑动，挂起切帧，消除滑动卡顿 */
	if ((objects.weather_tileview != NULL) && lv_obj_is_scrolling(objects.weather_tileview))
		return;

	uint32_t now = lv_tick_get();
	if ((now - s_ul_last_anim_tick) >= (uint32_t)weatheruiANIM_FRAME_MS)
	{
		s_ul_last_anim_tick = now;
		s_uc_anim_frame_idx = (s_uc_anim_frame_idx + 1U) % 8U;
		if (s_e_weather < WEATHER_MAX)
		{
			lv_image_set_src(objects.weather_hero_anim_img,
			                 s_apWeatherFrames[s_e_weather][s_uc_anim_frame_idx]);
		}
	}
}

/***********************************************************************************************************************
 * 函数功能    : 切换天气应用 Tile 视图
 * 传入参数    : uc_idx: 目标 Tile 索引 (0: 今日全景, 1: 趋势与预报), b_anim: 是否平滑过渡
 * 返回值      : bool: true 成功触发, false 失败
 ************************************************************************************************************************/
bool bWeatherUi_SetTile(uint8_t uc_idx, bool b_anim)
{
	if ((objects.weather_tileview == NULL) || (uc_idx >= weatheruiTILE_COUNT))
		return false;

	if (lv_obj_is_scrolling(objects.weather_tileview))
		return false;

	lv_obj_scroll_to_x(objects.weather_tileview, (int32_t)uc_idx * 320, b_anim ? LV_ANIM_ON : LV_ANIM_OFF);
	vWeatherUi_UpdatePageDots();
	return true;
}

/***********************************************************************************************************************
 * 函数功能    : 获取天气页面当前活动 Tile 索引
 * 传入参数    : 无
 * 返回值      : uint8_t: 0 或 1
 ************************************************************************************************************************/
uint8_t ucWeatherUi_GetTile(void)
{
	if (objects.weather_tileview == NULL)
		return 0;

	int32_t scroll_x = lv_obj_get_scroll_x(objects.weather_tileview);
	return (scroll_x >= 160) ? 1 : 0;
}

/***********************************************************************************************************************
 * 函数功能    : 底部滑动指示点同步逻辑 (复用 page_state 组件对象)
 * 说明(备注)  : 根据 Tileview 滚动位移在胶囊(12x6)与圆点(6x6)之间切换
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vWeatherUi_UpdatePageDots(void)
{
	static uint8_t s_uc_cached_tile = 0xFF;
	uint8_t cur_tile = ucWeatherUi_GetTile();

	if (s_uc_cached_tile == cur_tile)
		return;
	s_uc_cached_tile = cur_tile;

	if (cur_tile == 0)
	{
		if (objects.weather_page_state__page_dot_0 != NULL)
		{
			lv_obj_set_size(objects.weather_page_state__page_dot_0, 12, 6);
			lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_0, lv_color_hex(0xe3e6ea), LV_PART_MAIN | LV_STATE_DEFAULT);
		}
		if (objects.weather_page_state__page_dot_1 != NULL)
		{
			lv_obj_set_size(objects.weather_page_state__page_dot_1, 6, 6);
			lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_1, lv_color_hex(0x5a6068), LV_PART_MAIN | LV_STATE_DEFAULT);
		}
	}
	else
	{
		if (objects.weather_page_state__page_dot_0 != NULL)
		{
			lv_obj_set_size(objects.weather_page_state__page_dot_0, 6, 6);
			lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_0, lv_color_hex(0x5a6068), LV_PART_MAIN | LV_STATE_DEFAULT);
		}
		if (objects.weather_page_state__page_dot_1 != NULL)
		{
			lv_obj_set_size(objects.weather_page_state__page_dot_1, 12, 6);
			lv_obj_set_style_bg_color(objects.weather_page_state__page_dot_1, lv_color_hex(0xe3e6ea), LV_PART_MAIN | LV_STATE_DEFAULT);
		}
	}
}

/***********************************************************************************************************************
 * 函数功能    : 天气应用整体数据刷新
 * 说明(备注)  : 驱动 Native 变量桥与 Tile 1 直驱
 * 传入参数    : p_data: 快照只读指针, b_force: 是否强制首刷
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vWeatherUi_Update(const DispDataSnapshot_T *p_data, bool b_force)
{
	if (p_data == NULL)
		return;

	(void)b_force;

	/* 1. 更新当前气象动效状态 */
	if (p_data->eWeather < WEATHER_MAX)
		s_e_weather = (Weather_E)p_data->eWeather;

	/* 2. 格式化并推送 Tile 0 的 13 个 Native 变量 */
	char buf[32];

	/* (1) 城市名称 */
	if (p_data->saWeatherCity[0] != '\0')
		set_var_weather_city_name(p_data->saWeatherCity);
	else
		set_var_weather_city_name("北京 (朝阳)");

	/* (2) 主气温 */
	snprintf(buf, sizeof(buf), "%d.%d", p_data->sWeatherTempX10 / 10, abs(p_data->sWeatherTempX10 % 10));
	set_var_weather_temp_val(buf);

	/* (3) 天气描述 */
	if (p_data->saWeatherDesc[0] != '\0')
		set_var_weather_desc(p_data->saWeatherDesc);
	else
		set_var_weather_desc("阴天");

	/* (4) 昼夜标签 */
	set_var_weather_day_tag(p_data->bIsDay ? "白天" : "夜间");

	/* (5) 体感温度 */
	snprintf(buf, sizeof(buf), "体感 %d.%d°C", p_data->sWeatherFeelsTempX10 / 10, abs(p_data->sWeatherFeelsTempX10 % 10));
	set_var_weather_feel_val(buf);

	/* (6) 今日温差范围 */
	snprintf(buf, sizeof(buf), "%d° ~ %d°", p_data->sWeatherTempMinX10 / 10, p_data->sWeatherTempMaxX10 / 10);
	set_var_weather_range_val(buf);

	/* (7) 生活贴士 */
	if (p_data->bIsDay)
	{
		if (p_data->eWeather == WEATHER_RAIN)
			set_var_weather_tip_text("携带雨具");
		else if (p_data->sWeatherTempX10 >= 250)
			set_var_weather_tip_text("防晒补水");
		else if (p_data->eWeather == WEATHER_OVERCAST)
			set_var_weather_tip_text("宜穿外套");
		else
			set_var_weather_tip_text("适宜出行");
	}
	else
	{
		if (p_data->eWeather == WEATHER_NIGHT_RAIN)
			set_var_weather_tip_text("雨夜路滑");
		else if (p_data->eWeather == WEATHER_NIGHT_SUNNY)
			set_var_weather_tip_text("夜凉加被");
		else
			set_var_weather_tip_text("夜间微凉");
	}

	/* (8) 风向角与中文 (8方位转换公式) */
	uint16_t us_angle = (uint16_t)(((p_data->sWindDirection % 360) + 360) % 360);
	uint8_t  uc_idx   = (uint8_t)(((us_angle + 22U) % 360U) / 45U);
	snprintf(buf, sizeof(buf), "%s %u°", s_apcWindDir8[uc_idx % 8U], us_angle);
	set_var_weather_wind_dir(buf);

	/* (9) 风速数值 */
	snprintf(buf, sizeof(buf), "%u.%u", p_data->usWindSpeedX10 / 10U, p_data->usWindSpeedX10 % 10U);
	set_var_weather_wind_val(buf);

	/* (10) 室内温湿度 */
	if (p_data->sTempX10 != 0x7FFF)
		snprintf(buf, sizeof(buf), "%d.%d°", p_data->sTempX10 / 10, abs(p_data->sTempX10 % 10));
	else
		snprintf(buf, sizeof(buf), "--.-°");
	set_var_weather_indoor_temp(buf);

	if (p_data->ucHumidity != 0xFF)
		snprintf(buf, sizeof(buf), "/ %u%%", p_data->ucHumidity);
	else
		snprintf(buf, sizeof(buf), "/ --%%");
	set_var_weather_indoor_humi(buf);

	/* (11) 相对湿度与大气压强数值 */
	snprintf(buf, sizeof(buf), "%u", p_data->ucOutdoorHumi);
	set_var_weather_humi_val(buf);

	snprintf(buf, sizeof(buf), "%u", p_data->usPressureHpa);
	set_var_weather_baro_val(buf);

	/* 3. 动态徽章与状态设色 */
	prv_vUpdateNavBar(p_data);
	prv_vUpdateTile0DynamicStyles(p_data);

	/* 4. Tile 1 逐时柱状图与 3 日预报直驱 */
	prv_vUpdateTile1Forecast(p_data);

	/* 5. 翻页指示点同步 */
	vWeatherUi_UpdatePageDots();
}

/***********************************************************************************************************************
 * 函数功能    : 顶部导航栏动态状态更新 (对时与 WiFi 信号)
 ************************************************************************************************************************/
static void prv_vUpdateNavBar(const DispDataSnapshot_T *p_data)
{
	/* 对时状态圆点与文本 */
	if ((objects.weather_sync_badge__weather_sync_dot != NULL) &&
	    (objects.weather_sync_badge__weather_sync_text != NULL))
	{
		static bool s_b_last_synced = false;
		if (s_b_last_synced != p_data->bNetSynced)
		{
			s_b_last_synced = p_data->bNetSynced;
			if (p_data->bNetSynced)
			{
				lv_obj_set_style_bg_color(objects.weather_sync_badge__weather_sync_dot, lv_color_hex(0x4ADE80), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_text_color(objects.weather_sync_badge__weather_sync_text, lv_color_hex(0x4ADE80), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_label_set_text(objects.weather_sync_badge__weather_sync_text, "已同步");
			}
			else
			{
				lv_obj_set_style_bg_color(objects.weather_sync_badge__weather_sync_dot, lv_color_hex(0x5A6068), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_text_color(objects.weather_sync_badge__weather_sync_text, lv_color_hex(0x5A6068), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_label_set_text(objects.weather_sync_badge__weather_sync_text, "未同步");
			}
		}
	}

	/* WiFi 信号格数 (5 阶信号柱) */
	static uint8_t s_uc_last_sig = 0xFF;
	if (s_uc_last_sig != p_data->ucSignalLevel)
	{
		s_uc_last_sig = p_data->ucSignalLevel;
		lv_obj_t * const ap_bars[5] = {
			objects.weather_nav_bar__wifi_icom__sig_bar_0,
			objects.weather_nav_bar__wifi_icom__sig_bar_1,
			objects.weather_nav_bar__wifi_icom__sig_bar_2,
			objects.weather_nav_bar__wifi_icom__sig_bar_3,
			objects.weather_nav_bar__wifi_icom__sig_bar_4
		};

		for (uint8_t i = 0; i < 5U; i++)
		{
			if (ap_bars[i] != NULL)
			{
				uint32_t color = (i < p_data->ucSignalLevel) ? 0xFFFFFF : 0x5A6068;
				lv_obj_set_style_bg_color(ap_bars[i], lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
			}
		}
	}
}

/***********************************************************************************************************************
 * 函数功能    : Tile 0 动态徽章设色 (昼夜标签色、湿度与气压状态)
 ************************************************************************************************************************/
static void prv_vUpdateTile0DynamicStyles(const DispDataSnapshot_T *p_data)
{
	/* 1. 昼夜标签动态设色 */
	if (objects.hero_day_tag != NULL)
	{
		static bool s_b_last_is_day = false;
		if (s_b_last_is_day != p_data->bIsDay)
		{
			s_b_last_is_day = p_data->bIsDay;
			if (p_data->bIsDay)
			{
				lv_obj_set_style_text_color(objects.hero_day_tag, lv_color_hex(0xFFD60A), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_bg_color(objects.hero_day_tag, lv_color_hex(0xFFD60A), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_bg_opa(objects.hero_day_tag, 41, LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_border_color(objects.hero_day_tag, lv_color_hex(0xFFD60A), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_border_opa(objects.hero_day_tag, 71, LV_PART_MAIN | LV_STATE_DEFAULT);
			}
			else
			{
				lv_obj_set_style_text_color(objects.hero_day_tag, lv_color_hex(0xC4B5FD), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_bg_color(objects.hero_day_tag, lv_color_hex(0xC4B5FD), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_bg_opa(objects.hero_day_tag, 46, LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_border_color(objects.hero_day_tag, lv_color_hex(0xC4B5FD), LV_PART_MAIN | LV_STATE_DEFAULT);
				lv_obj_set_style_border_opa(objects.hero_day_tag, 76, LV_PART_MAIN | LV_STATE_DEFAULT);
			}
		}
	}

	/* 2. 相对湿度标签设色与文案 */
	if (objects.lbl_humi_tag != NULL)
	{
		static uint8_t s_uc_last_humi_group = 0xFF;
		uint8_t cur_group = (p_data->ucOutdoorHumi < 35) ? 0 : ((p_data->ucOutdoorHumi <= 75) ? 1 : 2);
		if (s_uc_last_humi_group != cur_group)
		{
			s_uc_last_humi_group = cur_group;
			if (cur_group == 0)
			{
				lv_label_set_text(objects.lbl_humi_tag, "空气干燥");
				lv_obj_set_style_text_color(objects.lbl_humi_tag, lv_color_hex(0xFFCC4D), LV_PART_MAIN | LV_STATE_DEFAULT);
			}
			else if (cur_group == 1)
			{
				lv_label_set_text(objects.lbl_humi_tag, "润泽舒适");
				lv_obj_set_style_text_color(objects.lbl_humi_tag, lv_color_hex(0x4ADE80), LV_PART_MAIN | LV_STATE_DEFAULT);
			}
			else
			{
				lv_label_set_text(objects.lbl_humi_tag, "潮湿多雾");
				lv_obj_set_style_text_color(objects.lbl_humi_tag, lv_color_hex(0x5CE1FF), LV_PART_MAIN | LV_STATE_DEFAULT);
			}
		}
	}

	/* 3. 大气压强标签设色与文案 */
	if (objects.lbl_baro_tag != NULL)
	{
		static uint8_t s_uc_last_baro_group = 0xFF;
		uint8_t cur_group = (p_data->usPressureHpa < 1000) ? 0 : ((p_data->usPressureHpa <= 1025) ? 1 : 2);
		if (s_uc_last_baro_group != cur_group)
		{
			s_uc_last_baro_group = cur_group;
			if (cur_group == 0)
			{
				lv_label_set_text(objects.lbl_baro_tag, "低压偏闷");
				lv_obj_set_style_text_color(objects.lbl_baro_tag, lv_color_hex(0x94A3B8), LV_PART_MAIN | LV_STATE_DEFAULT);
			}
			else if (cur_group == 1)
			{
				lv_label_set_text(objects.lbl_baro_tag, "海平面平稳");
				lv_obj_set_style_text_color(objects.lbl_baro_tag, lv_color_hex(0xC4B5FD), LV_PART_MAIN | LV_STATE_DEFAULT);
			}
			else
			{
				lv_label_set_text(objects.lbl_baro_tag, "高压清爽");
				lv_obj_set_style_text_color(objects.lbl_baro_tag, lv_color_hex(0x38BDF8), LV_PART_MAIN | LV_STATE_DEFAULT);
			}
		}
	}
}

/***********************************************************************************************************************
 * 函数功能    : Tile 1 逐时趋势微柱状图与未来 3 日预报直驱更新
 ************************************************************************************************************************/
static void prv_vUpdateTile1Forecast(const DispDataSnapshot_T *p_data)
{
	char buf[32];

	/* 1. 24 小时逐时微节点直驱 (5 列) */
	lv_obj_t * const ap_hourly_times[5] = {
		objects.hourly_time_0, objects.hourly_time_1, objects.hourly_time_2, objects.hourly_time_3, objects.hourly_time_4
	};
	lv_obj_t * const ap_hourly_icons[5] = {
		objects.hourly_ic_0, objects.hourly_ic_1, objects.hourly_ic_2, objects.hourly_ic_3, objects.hourly_ic_4
	};
	lv_obj_t * const ap_hourly_temps[5] = {
		objects.hourly_temp_0, objects.hourly_temp_1, objects.hourly_temp_2, objects.hourly_temp_3, objects.hourly_temp_4
	};
	lv_obj_t * const ap_hourly_bars[5] = {
		objects.hourly_bar_fill_0, objects.hourly_bar_fill_1, objects.hourly_bar_fill_2, objects.hourly_bar_fill_3, objects.hourly_bar_fill_4
	};

	/* 求 5 节点极值温差用于归一化柱高 */
	int16_t s_min = p_data->taHourly[0].sTempX10;
	int16_t s_max = p_data->taHourly[0].sTempX10;
	for (uint8_t i = 1; i < 5U; i++)
	{
		if (p_data->taHourly[i].sTempX10 < s_min) s_min = p_data->taHourly[i].sTempX10;
		if (p_data->taHourly[i].sTempX10 > s_max) s_max = p_data->taHourly[i].sTempX10;
	}

	for (uint8_t i = 0; i < 5U; i++)
	{
		/* (a) 时刻文本 */
		if (ap_hourly_times[i] != NULL)
		{
			if (p_data->taHourly[i].ucHour == 0xFF)
				snprintf(buf, sizeof(buf), "现在");
			else
				snprintf(buf, sizeof(buf), "%02u:00", p_data->taHourly[i].ucHour);
			lv_label_set_text(ap_hourly_times[i], buf);
		}

		/* (b) 迷你图标 */
		if (ap_hourly_icons[i] != NULL)
		{
			/* 依据时刻判定昼夜 */
			bool is_day = (p_data->taHourly[i].ucHour >= 6 && p_data->taHourly[i].ucHour < 18);
			if (p_data->taHourly[i].ucHour == 0xFF)
				is_day = p_data->bIsDay;
			Weather_E e_w = prv_eMapWmoToWeather(p_data->taHourly[i].ucWeatherCode, is_day);
			lv_image_set_src(ap_hourly_icons[i], s_apMiniWeatherIcons[e_w]);
		}

		/* (c) 气温 */
		if (ap_hourly_temps[i] != NULL)
		{
			snprintf(buf, sizeof(buf), "%d.%d°", p_data->taHourly[i].sTempX10 / 10, abs(p_data->taHourly[i].sTempX10 % 10));
			lv_label_set_text(ap_hourly_temps[i], buf);
		}

		/* (d) 柱高 (自底向上生长) */
		if (ap_hourly_bars[i] != NULL)
		{
			int32_t l_h = 10;
			if ((s_max - s_min) > 10)
			{
				l_h = 4 + (int32_t)((p_data->taHourly[i].sTempX10 - s_min) * (16 - 4)) / (s_max - s_min);
				if (l_h < 4) l_h = 4;
				if (l_h > 16) l_h = 16;
			}
			lv_obj_set_height(ap_hourly_bars[i], l_h);
			lv_obj_set_align(ap_hourly_bars[i], LV_ALIGN_BOTTOM_MID);
		}
	}

	/* 2. 未来 3 日预报条目直驱 */
	lv_obj_t * const ap_daily_icons[3] = { objects.daily_ic_0, objects.daily_ic_1, objects.daily_ic_2 };
	lv_obj_t * const ap_daily_descs[3] = { objects.daily_desc_0, objects.daily_desc_1, objects.daily_desc_2 };
	lv_obj_t * const ap_daily_maxs[3]  = { objects.daily_max_0, objects.daily_max_1, objects.daily_max_2 };
	lv_obj_t * const ap_daily_mins[3]  = { objects.daily_min_0, objects.daily_min_1, objects.daily_min_2 };

	for (uint8_t i = 0; i < 3U; i++)
	{
		/* 迷你图标 (白天) */
		if (ap_daily_icons[i] != NULL)
		{
			Weather_E e_w = prv_eMapWmoToWeather(p_data->taDaily[i].ucWeatherCode, true);
			lv_image_set_src(ap_daily_icons[i], s_apMiniWeatherIcons[e_w]);
		}

		/* 特征描述 */
		if (ap_daily_descs[i] != NULL)
		{
			if (p_data->taDaily[i].saDesc[0] != '\0')
				lv_label_set_text(ap_daily_descs[i], p_data->taDaily[i].saDesc);
		}

		/* 高温 */
		if (ap_daily_maxs[i] != NULL)
		{
			snprintf(buf, sizeof(buf), "%d°", p_data->taDaily[i].sMaxTempX10 / 10);
			lv_label_set_text(ap_daily_maxs[i], buf);
		}

		/* 低温 */
		if (ap_daily_mins[i] != NULL)
		{
			snprintf(buf, sizeof(buf), "%d°", p_data->taDaily[i].sMinTempX10 / 10);
			lv_label_set_text(ap_daily_mins[i], buf);
		}
	}
}

/***********************************************************************************************************************
 * 函数功能    : WMO 气象编码映射为 Weather_E
 ************************************************************************************************************************/
static Weather_E prv_eMapWmoToWeather(uint8_t uc_wmo, bool b_is_day)
{
	if (b_is_day)
	{
		switch (uc_wmo)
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
		switch (uc_wmo)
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

#endif  /* boardDISPLAY_EN */
