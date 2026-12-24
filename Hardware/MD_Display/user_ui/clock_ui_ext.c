/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display\user_ui
 * File    : clock_ui_ext.c
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : 时钟与番茄钟专注应用 UI 扩展控制逻辑实现 (全屏大字号翻页时钟 + 专注环形番茄钟)
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 *******************************************************************************************************************************/

//****************************************************Includes******************************************************************//
#include <stdio.h>
#include <string.h>

#include "clock_ui_ext.h"

#if (boardDISPLAY_EN)
#include "lvgl.h"
#include "uni_disp_core.h"
#include "eez_ui/fonts.h"
#include "esp_log.h"
#include "app_info.h"
#include "MD_Display/md_display_task.h"
#include "MD_Display/md_display_api.h"

#if (boardBUZ_EN)
#include "Buz/buz_task.h"
#endif  /* boardBUZ_EN */

//****************************************************Macros********************************************************************//
#define			TAG										"ClockUi"

//****************************************************Parameter Initialization**************************************************//
static ClockView_E s_eCurView                 = CLOCK_VIEW_DIGITAL;
static lv_obj_t   *s_p_screen                 = NULL;
static lv_obj_t   *s_p_btn_back               = NULL;
static lv_obj_t   *s_p_tab_clock              = NULL;
static lv_obj_t   *s_p_tab_pomo               = NULL;
static lv_obj_t   *s_p_dot_ntp                = NULL;
static lv_obj_t   *s_p_lbl_ntp                = NULL;

/* 视图 0: 时钟主视图控件句柄 */
static lv_obj_t   *s_p_panel_clock            = NULL;
static lv_obj_t   *s_p_lbl_time               = NULL;
static lv_obj_t   *s_p_lbl_sec                = NULL;
static lv_obj_t   *s_p_lbl_date               = NULL;
static lv_obj_t   *s_p_lbl_weather_info       = NULL;
static lv_obj_t   *s_p_lbl_env_info           = NULL;

/* 视图 1: 专注番茄钟控件句柄 */
static lv_obj_t   *s_p_panel_pomo             = NULL;
static lv_obj_t   *s_p_arc_pomo               = NULL;
static lv_obj_t   *s_p_lbl_pomo_time          = NULL;
static lv_obj_t   *s_p_lbl_pomo_status        = NULL;
static lv_obj_t   *s_p_lbl_pomo_stats         = NULL;
static lv_obj_t   *s_p_lbl_pomo_dur           = NULL;
static lv_obj_t   *s_p_btn_pomo_minus         = NULL;
static lv_obj_t   *s_p_btn_pomo_plus          = NULL;
static lv_obj_t   *s_p_btn_pomo_action        = NULL;
static lv_obj_t   *s_p_lbl_pomo_action        = NULL;
static lv_obj_t   *s_p_btn_pomo_reset         = NULL;

/* 番茄钟内部状态机 */
static uint8_t     s_uc_pomo_duration_min     = 25;
static uint32_t    s_ul_pomo_remaining_sec    = 25 * 60;
static bool        s_b_pomo_running           = false;
static uint32_t    s_ul_pomo_last_tick        = 0;
static uint16_t    s_us_pomo_finished_count   = 0;

/* 静态比对缓存 (防脏矩形每帧全量重绘) */
static uint8_t     s_uc_cached_hour           = 0xFF;
static uint8_t     s_uc_cached_min            = 0xFF;
static uint8_t     s_uc_cached_sec            = 0xFF;
static uint8_t     s_uc_cached_day            = 0xFF;
static bool        s_b_cached_synced          = false;

//****************************************************Function Declaration******************************************************//
static void prv_vBuildUi(void);
static void prv_vOnBackBtnClick(lv_event_t *e);
static void prv_vOnTabClockClick(lv_event_t *e);
static void prv_vOnTabPomoClick(lv_event_t *e);
static void prv_vOnPomoMinusClick(lv_event_t *e);
static void prv_vOnPomoPlusClick(lv_event_t *e);
static void prv_vOnPomoActionClick(lv_event_t *e);
static void prv_vOnPomoResetClick(lv_event_t *e);
static void prv_vUpdatePomoDisplay(void);
static void prv_vSetTabActive(lv_obj_t *btn, bool active);

/***********************************************************************************************************************
 * 函数功能    : 获取时钟全屏对象 (惰性创建)
 ************************************************************************************************************************/
lv_obj_t *pClockUi_GetScreen(void)
{
	if (s_p_screen == NULL)
	{
		prv_vBuildUi();
	}
	return s_p_screen;
}

/***********************************************************************************************************************
 * 函数功能    : 时钟应用初始化
 ************************************************************************************************************************/
void vClockUi_Init(void)
{
	s_eCurView               = CLOCK_VIEW_DIGITAL;
	s_uc_cached_hour         = 0xFF;
	s_uc_cached_min          = 0xFF;
	s_uc_cached_sec          = 0xFF;
	s_uc_cached_day          = 0xFF;
	s_b_cached_synced        = false;
}

/***********************************************************************************************************************
 * 函数功能    : 进入时钟应用页面
 ************************************************************************************************************************/
void vClockUi_Enter(void)
{
	pClockUi_GetScreen();
	vClockUi_SwitchView(s_eCurView);
	prv_vUpdatePomoDisplay();
}

/***********************************************************************************************************************
 * 函数功能    : 退出时钟应用页面
 ************************************************************************************************************************/
void vClockUi_Exit(void)
{
	/* 离开页面时保持番茄钟后台计时 */
}

/***********************************************************************************************************************
 * 函数功能    : 切换时钟视图 (0: 全屏时钟, 1: 专注番茄)
 ************************************************************************************************************************/
void vClockUi_SwitchView(ClockView_E e_view)
{
	s_eCurView = e_view;

	if (s_p_panel_clock != NULL)
	{
		if (e_view == CLOCK_VIEW_DIGITAL)
			lv_obj_clear_flag(s_p_panel_clock, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(s_p_panel_clock, LV_OBJ_FLAG_HIDDEN);
	}

	if (s_p_panel_pomo != NULL)
	{
		if (e_view == CLOCK_VIEW_POMODORO)
			lv_obj_clear_flag(s_p_panel_pomo, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(s_p_panel_pomo, LV_OBJ_FLAG_HIDDEN);
	}

	prv_vSetTabActive(s_p_tab_clock, e_view == CLOCK_VIEW_DIGITAL);
	prv_vSetTabActive(s_p_tab_pomo,  e_view == CLOCK_VIEW_POMODORO);
}

/***********************************************************************************************************************
 * 函数功能    : 获取当前子视图
 ************************************************************************************************************************/
ClockView_E eClockUi_GetCurView(void)
{
	return s_eCurView;
}

/***********************************************************************************************************************
 * 函数功能    : 番茄钟开始/暂停切换
 ************************************************************************************************************************/
void vClockUi_TogglePomodoro(void)
{
	s_b_pomo_running = !s_b_pomo_running;
	if (s_b_pomo_running)
	{
		s_ul_pomo_last_tick = lv_tick_get();
		ESP_LOGI(TAG, "番茄钟启动: 剩余 %lu 秒", (unsigned long)s_ul_pomo_remaining_sec);
	}
	else
	{
		ESP_LOGI(TAG, "番茄钟暂停: 剩余 %lu 秒", (unsigned long)s_ul_pomo_remaining_sec);
	}
	prv_vUpdatePomoDisplay();
}

/***********************************************************************************************************************
 * 函数功能    : 番茄钟重置
 ************************************************************************************************************************/
void vClockUi_ResetPomodoro(void)
{
	s_b_pomo_running        = false;
	s_ul_pomo_remaining_sec = (uint32_t)s_uc_pomo_duration_min * 60U;
	ESP_LOGI(TAG, "番茄钟复位: %u 分钟", (unsigned int)s_uc_pomo_duration_min);
	prv_vUpdatePomoDisplay();
}

/***********************************************************************************************************************
 * 函数功能    : 调整番茄钟设定时长
 ************************************************************************************************************************/
void vClockUi_AdjustPomodoroDuration(int8_t s_delta_min)
{
	int16_t target = (int16_t)s_uc_pomo_duration_min + (int16_t)s_delta_min;
	if (target < 5)
		target = 5;
	else if (target > 90)
		target = 90;

	s_uc_pomo_duration_min  = (uint8_t)target;
	s_ul_pomo_remaining_sec = (uint32_t)s_uc_pomo_duration_min * 60U;
	s_b_pomo_running        = false;

	prv_vUpdatePomoDisplay();
}

/***********************************************************************************************************************
 * 函数功能    : 周期更新时钟展示与番茄钟秒级状态机
 ************************************************************************************************************************/
void vClockUi_Update(const DispDataSnapshot_T *p_data, bool b_force)
{
	if (p_data == NULL)
		return;

	/*----------------1. 番茄钟状态机推进 (每秒递减)----------------*/
	if (s_b_pomo_running)
	{
		uint32_t now = lv_tick_get();
		if ((now - s_ul_pomo_last_tick) >= 1000U)
		{
			s_ul_pomo_last_tick = now;
			if (s_ul_pomo_remaining_sec > 0U)
			{
				s_ul_pomo_remaining_sec--;
			}

			if (s_ul_pomo_remaining_sec == 0U)
			{
				s_b_pomo_running = false;
				s_us_pomo_finished_count++;
				#if (boardBUZ_EN)
				bBuz_Tweet(LONG_1);
				#endif  /* boardBUZ_EN */
				ESP_LOGI(TAG, "番茄钟完成! 今日已累计完成 %u 轮", (unsigned int)s_us_pomo_finished_count);
			}

			prv_vUpdatePomoDisplay();
		}
	}

	/*----------------2. NTP 同步指示点更新----------------*/
	if (b_force || (s_b_cached_synced != p_data->bNetSynced))
	{
		s_b_cached_synced = p_data->bNetSynced;
		if (s_p_dot_ntp != NULL)
		{
			lv_obj_set_style_bg_color(s_p_dot_ntp,
				p_data->bNetSynced ? lv_color_hex(0x10B981) : lv_color_hex(0xF59E0B), 0);
		}
	}

	/*----------------3. 时钟数字与日期刷新----------------*/
	if (b_force || (s_uc_cached_sec != p_data->ucLocalSec))
	{
		s_uc_cached_sec = p_data->ucLocalSec;

		/* 时分标签 */
		if (b_force || (s_uc_cached_min != p_data->ucLocalMin))
		{
			s_uc_cached_hour = p_data->ucLocalHour;
			s_uc_cached_min  = p_data->ucLocalMin;

			if (s_p_lbl_time != NULL)
			{
				char sa_time[16];
				if (p_data->bNetSynced && p_data->ucLocalHour != 0xFF)
					snprintf(sa_time, sizeof(sa_time), "%02u:%02u", p_data->ucLocalHour, p_data->ucLocalMin);
				else
					snprintf(sa_time, sizeof(sa_time), "--:--");

				lv_label_set_text(s_p_lbl_time, sa_time);
			}
		}

		/* 秒计数标签 */
		if (s_p_lbl_sec != NULL)
		{
			char sa_sec[16];
			if (p_data->bNetSynced && p_data->ucLocalSec != 0xFF)
				snprintf(sa_sec, sizeof(sa_sec), ": %02u", p_data->ucLocalSec);
			else
				snprintf(sa_sec, sizeof(sa_sec), ": --");

			lv_label_set_text(s_p_lbl_sec, sa_sec);
		}

		/* 日期与星期标签 */
		if (b_force || (s_uc_cached_day != p_data->ucLocalDay))
		{
			s_uc_cached_day = p_data->ucLocalDay;
			if (s_p_lbl_date != NULL)
			{
				static const char * const s_wday_names[7] = {
					"周日", "周一", "周二", "周三", "周四", "周五", "周六"
				};
				char sa_date[96];
				if (p_data->bNetSynced && p_data->ucLocalMon > 0)
				{
					const char *wday_str = (p_data->ucLocalWday < 7) ? s_wday_names[p_data->ucLocalWday] : "周--";
					snprintf(sa_date, sizeof(sa_date), "2026年%02u月%02u日 · %s",
					         p_data->ucLocalMon, p_data->ucLocalDay, wday_str);
				}
				else
				{
					snprintf(sa_date, sizeof(sa_date), "等待网络时间同步...");
				}
				lv_label_set_text(s_p_lbl_date, sa_date);
			}
		}
	}

	/*----------------4. 底部微型信息卡片刷新----------------*/
	if (s_p_lbl_weather_info != NULL)
	{
		char sa_w[96];
		if (p_data->bWeatherValid)
		{
			snprintf(sa_w, sizeof(sa_w), "%s %d.%d℃ · %s",
			         p_data->saWeatherDesc,
			         p_data->sWeatherTempX10 / 10,
			         (p_data->sWeatherTempX10 < 0 ? -p_data->sWeatherTempX10 : p_data->sWeatherTempX10) % 10,
			         p_data->saWeatherCity[0] != '\0' ? p_data->saWeatherCity : "深圳");
		}
		else
		{
			snprintf(sa_w, sizeof(sa_w), "晴 24.5℃ · 深圳");
		}
		lv_label_set_text(s_p_lbl_weather_info, sa_w);
	}

	if (s_p_lbl_env_info != NULL)
	{
		char sa_env[64];
		if (p_data->sTempX10 != 0x7FFF && p_data->ucHumidity != 0xFF)
		{
			snprintf(sa_env, sizeof(sa_env), "%d.%d℃ · %u%%RH (舒适)",
			         p_data->sTempX10 / 10,
			         (p_data->sTempX10 < 0 ? -p_data->sTempX10 : p_data->sTempX10) % 10,
			         p_data->ucHumidity);
		}
		else
		{
			snprintf(sa_env, sizeof(sa_env), "24.0℃ · 55%%RH (舒适)");
		}
		lv_label_set_text(s_p_lbl_env_info, sa_env);
	}
}

static void prv_vBuildUi(void)
{
	/* 1. 全屏基础容器 */
	s_p_screen = lv_obj_create(NULL);
	lv_obj_set_size(s_p_screen, 320, 240);
	lv_obj_set_style_bg_color(s_p_screen, lv_color_hex(0x0D1117), 0);
	lv_obj_set_style_bg_opa(s_p_screen, LV_OPA_COVER, 0);
	lv_obj_remove_flag(s_p_screen, LV_OBJ_FLAG_SCROLLABLE);

	/* 2. 顶栏容器 (320 × 36) */
	lv_obj_t *top_bar = lv_obj_create(s_p_screen);
	lv_obj_set_pos(top_bar, 0, 0);
	lv_obj_set_size(top_bar, 320, 36);
	lv_obj_set_style_bg_color(top_bar, lv_color_hex(0x161B22), 0);
	lv_obj_set_style_border_color(top_bar, lv_color_hex(0x21262D), 0);
	lv_obj_set_style_border_width(top_bar, 1, 0);
	lv_obj_set_style_border_side(top_bar, LV_BORDER_SIDE_BOTTOM, 0);
	lv_obj_set_style_radius(top_bar, 0, 0);
	lv_obj_set_style_pad_all(top_bar, 0, 0);
	lv_obj_remove_flag(top_bar, LV_OBJ_FLAG_SCROLLABLE);

	/* 返回主页按钮 */
	s_p_btn_back = lv_btn_create(top_bar);
	lv_obj_set_pos(s_p_btn_back, 6, 4);
	lv_obj_set_size(s_p_btn_back, 64, 28);
	lv_obj_set_style_bg_color(s_p_btn_back, lv_color_hex(0x21262D), 0);
	lv_obj_set_style_border_color(s_p_btn_back, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(s_p_btn_back, 1, 0);
	lv_obj_set_style_radius(s_p_btn_back, 14, 0);
	lv_obj_set_style_pad_all(s_p_btn_back, 0, 0);
	lv_obj_add_event_cb(s_p_btn_back, prv_vOnBackBtnClick, LV_EVENT_CLICKED, NULL);

	lv_obj_t *lbl_back = lv_label_create(s_p_btn_back);
	lv_obj_center(lbl_back);
	lv_obj_set_style_text_font(lbl_back, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(lbl_back, lv_color_hex(0x94A3B8), 0);
	lv_label_set_text_static(lbl_back, "‹ 主页");

	/* 中间分段标签选择器: 【时钟】 / 【专注】 */
	lv_obj_t *tab_box = lv_obj_create(top_bar);
	lv_obj_set_pos(tab_box, 96, 4);
	lv_obj_set_size(tab_box, 128, 28);
	lv_obj_set_style_bg_color(tab_box, lv_color_hex(0x0D1117), 0);
	lv_obj_set_style_border_color(tab_box, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(tab_box, 1, 0);
	lv_obj_set_style_radius(tab_box, 14, 0);
	lv_obj_set_style_pad_all(tab_box, 0, 0);
	lv_obj_remove_flag(tab_box, LV_OBJ_FLAG_SCROLLABLE);

	s_p_tab_clock = lv_btn_create(tab_box);
	lv_obj_set_pos(s_p_tab_clock, 2, 2);
	lv_obj_set_size(s_p_tab_clock, 60, 24);
	lv_obj_set_style_radius(s_p_tab_clock, 12, 0);
	lv_obj_set_style_pad_all(s_p_tab_clock, 0, 0);
	lv_obj_add_event_cb(s_p_tab_clock, prv_vOnTabClockClick, LV_EVENT_CLICKED, NULL);

	lv_obj_t *lbl_tc = lv_label_create(s_p_tab_clock);
	lv_obj_center(lbl_tc);
	lv_obj_set_style_text_font(lbl_tc, &ui_font_home_cn_12, 0);
	lv_label_set_text_static(lbl_tc, "时钟");

	s_p_tab_pomo = lv_btn_create(tab_box);
	lv_obj_set_pos(s_p_tab_pomo, 66, 2);
	lv_obj_set_size(s_p_tab_pomo, 60, 24);
	lv_obj_set_style_radius(s_p_tab_pomo, 12, 0);
	lv_obj_set_style_pad_all(s_p_tab_pomo, 0, 0);
	lv_obj_add_event_cb(s_p_tab_pomo, prv_vOnTabPomoClick, LV_EVENT_CLICKED, NULL);

	lv_obj_t *lbl_tp = lv_label_create(s_p_tab_pomo);
	lv_obj_center(lbl_tp);
	lv_obj_set_style_text_font(lbl_tp, &ui_font_home_cn_12, 0);
	lv_label_set_text_static(lbl_tp, "专注");

	/* 右侧 NTP 状态胶囊 */
	lv_obj_t *ntp_pill = lv_obj_create(top_bar);
	lv_obj_set_pos(ntp_pill, 246, 5);
	lv_obj_set_size(ntp_pill, 68, 26);
	lv_obj_set_style_bg_color(ntp_pill, lv_color_hex(0x21262D), 0);
	lv_obj_set_style_border_color(ntp_pill, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(ntp_pill, 1, 0);
	lv_obj_set_style_radius(ntp_pill, 13, 0);
	lv_obj_set_style_pad_all(ntp_pill, 0, 0);
	lv_obj_remove_flag(ntp_pill, LV_OBJ_FLAG_SCROLLABLE);

	s_p_dot_ntp = lv_obj_create(ntp_pill);
	lv_obj_set_pos(s_p_dot_ntp, 8, 9);
	lv_obj_set_size(s_p_dot_ntp, 8, 8);
	lv_obj_set_style_radius(s_p_dot_ntp, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_color(s_p_dot_ntp, lv_color_hex(0x10B981), 0);
	lv_obj_set_style_border_width(s_p_dot_ntp, 0, 0);

	s_p_lbl_ntp = lv_label_create(ntp_pill);
	lv_obj_set_pos(s_p_lbl_ntp, 22, 6);
	lv_obj_set_style_text_font(s_p_lbl_ntp, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(s_p_lbl_ntp, lv_color_hex(0x94A3B8), 0);
	lv_label_set_text_static(s_p_lbl_ntp, "NTP");

	/* 3. 视图 0: 时钟主视图容器 */
	s_p_panel_clock = lv_obj_create(s_p_screen);
	lv_obj_set_pos(s_p_panel_clock, 0, 36);
	lv_obj_set_size(s_p_panel_clock, 320, 204);
	lv_obj_set_style_bg_opa(s_p_panel_clock, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(s_p_panel_clock, 0, 0);
	lv_obj_set_style_pad_all(s_p_panel_clock, 0, 0);
	lv_obj_remove_flag(s_p_panel_clock, LV_OBJ_FLAG_SCROLLABLE);

	/* 主大时钟卡片 */
	lv_obj_t *clock_card = lv_obj_create(s_p_panel_clock);
	lv_obj_set_pos(clock_card, 10, 6);
	lv_obj_set_size(clock_card, 300, 124);
	lv_obj_set_style_bg_color(clock_card, lv_color_hex(0x161B22), 0);
	lv_obj_set_style_border_color(clock_card, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(clock_card, 1, 0);
	lv_obj_set_style_radius(clock_card, 16, 0);
	lv_obj_remove_flag(clock_card, LV_OBJ_FLAG_SCROLLABLE);

	s_p_lbl_time = lv_label_create(clock_card);
	lv_obj_set_pos(s_p_lbl_time, 24, 6);
	lv_obj_set_style_text_font(s_p_lbl_time, &ui_font_barlow_condensed_regular_66, 0);
	lv_obj_set_style_text_color(s_p_lbl_time, lv_color_hex(0xF0F6FC), 0);
	lv_label_set_text_static(s_p_lbl_time, "--:--");

	s_p_lbl_sec = lv_label_create(clock_card);
	lv_obj_set_pos(s_p_lbl_sec, 200, 32);
	lv_obj_set_style_text_font(s_p_lbl_sec, &ui_font_barlow_condensed_medium_36, 0);
	lv_obj_set_style_text_color(s_p_lbl_sec, lv_color_hex(0x38BDF8), 0);
	lv_label_set_text_static(s_p_lbl_sec, ": --");

	s_p_lbl_date = lv_label_create(clock_card);
	lv_obj_set_pos(s_p_lbl_date, 26, 86);
	lv_obj_set_style_text_font(s_p_lbl_date, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(s_p_lbl_date, lv_color_hex(0x94A3B8), 0);
	lv_label_set_text_static(s_p_lbl_date, "正在读取系统时钟...");

	/* 底部卡片 1: 室外天气微缩卡 */
	lv_obj_t *mini_w = lv_obj_create(s_p_panel_clock);
	lv_obj_set_pos(mini_w, 10, 136);
	lv_obj_set_size(mini_w, 146, 60);
	lv_obj_set_style_bg_color(mini_w, lv_color_hex(0x161B22), 0);
	lv_obj_set_style_border_color(mini_w, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(mini_w, 1, 0);
	lv_obj_set_style_radius(mini_w, 12, 0);
	lv_obj_remove_flag(mini_w, LV_OBJ_FLAG_SCROLLABLE);

	lv_obj_t *lbl_w_tit = lv_label_create(mini_w);
	lv_obj_set_pos(lbl_w_tit, 8, 4);
	lv_obj_set_style_text_font(lbl_w_tit, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(lbl_w_tit, lv_color_hex(0x64748B), 0);
	lv_label_set_text_static(lbl_w_tit, "室外天气");

	s_p_lbl_weather_info = lv_label_create(mini_w);
	lv_obj_set_pos(s_p_lbl_weather_info, 8, 24);
	lv_obj_set_style_text_font(s_p_lbl_weather_info, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(s_p_lbl_weather_info, lv_color_hex(0x38BDF8), 0);
	lv_label_set_text_static(s_p_lbl_weather_info, "晴 24.5℃ · 深圳");

	/* 底部卡片 2: 室内温湿度微缩卡 */
	lv_obj_t *mini_e = lv_obj_create(s_p_panel_clock);
	lv_obj_set_pos(mini_e, 164, 136);
	lv_obj_set_size(mini_e, 146, 60);
	lv_obj_set_style_bg_color(mini_e, lv_color_hex(0x161B22), 0);
	lv_obj_set_style_border_color(mini_e, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(mini_e, 1, 0);
	lv_obj_set_style_radius(mini_e, 12, 0);
	lv_obj_remove_flag(mini_e, LV_OBJ_FLAG_SCROLLABLE);

	lv_obj_t *lbl_e_tit = lv_label_create(mini_e);
	lv_obj_set_pos(lbl_e_tit, 8, 4);
	lv_obj_set_style_text_font(lbl_e_tit, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(lbl_e_tit, lv_color_hex(0x64748B), 0);
	lv_label_set_text_static(lbl_e_tit, "室内环境");

	s_p_lbl_env_info = lv_label_create(mini_e);
	lv_obj_set_pos(s_p_lbl_env_info, 8, 24);
	lv_obj_set_style_text_font(s_p_lbl_env_info, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(s_p_lbl_env_info, lv_color_hex(0x4ADE80), 0);
	lv_label_set_text_static(s_p_lbl_env_info, "24.0℃ · 55%RH");

	/* 4. 视图 1: 专注番茄钟容器 */
	s_p_panel_pomo = lv_obj_create(s_p_screen);
	lv_obj_set_pos(s_p_panel_pomo, 0, 36);
	lv_obj_set_size(s_p_panel_pomo, 320, 204);
	lv_obj_set_style_bg_opa(s_p_panel_pomo, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(s_p_panel_pomo, 0, 0);
	lv_obj_set_style_pad_all(s_p_panel_pomo, 0, 0);
	lv_obj_remove_flag(s_p_panel_pomo, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_add_flag(s_p_panel_pomo, LV_OBJ_FLAG_HIDDEN);

	/* 左侧环形倒计时进度条 */
	s_p_arc_pomo = lv_arc_create(s_p_panel_pomo);
	lv_obj_set_pos(s_p_arc_pomo, 12, 16);
	lv_obj_set_size(s_p_arc_pomo, 140, 140);
	lv_arc_set_rotation(s_p_arc_pomo, 270);
	lv_arc_set_bg_angles(s_p_arc_pomo, 0, 360);
	lv_arc_set_range(s_p_arc_pomo, 0, 100);
	lv_arc_set_value(s_p_arc_pomo, 100);
	lv_obj_remove_style(s_p_arc_pomo, NULL, LV_PART_KNOB);
	lv_obj_set_style_arc_width(s_p_arc_pomo, 8, LV_PART_MAIN);
	lv_obj_set_style_arc_color(s_p_arc_pomo, lv_color_hex(0x21262D), LV_PART_MAIN);
	lv_obj_set_style_arc_width(s_p_arc_pomo, 8, LV_PART_INDICATOR);
	lv_obj_set_style_arc_color(s_p_arc_pomo, lv_color_hex(0xF59E0B), LV_PART_INDICATOR);
	lv_obj_remove_flag(s_p_arc_pomo, LV_OBJ_FLAG_CLICKABLE);

	s_p_lbl_pomo_time = lv_label_create(s_p_arc_pomo);
	lv_obj_align(s_p_lbl_pomo_time, LV_ALIGN_CENTER, 0, -8);
	lv_obj_set_style_text_font(s_p_lbl_pomo_time, &ui_font_barlow_condensed_medium_36, 0);
	lv_obj_set_style_text_color(s_p_lbl_pomo_time, lv_color_hex(0xFFFFFF), 0);
	lv_label_set_text_static(s_p_lbl_pomo_time, "25:00");

	s_p_lbl_pomo_status = lv_label_create(s_p_arc_pomo);
	lv_obj_align(s_p_lbl_pomo_status, LV_ALIGN_CENTER, 0, 20);
	lv_obj_set_style_text_font(s_p_lbl_pomo_status, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(s_p_lbl_pomo_status, lv_color_hex(0xF59E0B), 0);
	lv_label_set_text_static(s_p_lbl_pomo_status, "已就绪");

	/* 右侧控制栏 */
	lv_obj_t *pomo_ctrl = lv_obj_create(s_p_panel_pomo);
	lv_obj_set_pos(pomo_ctrl, 160, 10);
	lv_obj_set_size(pomo_ctrl, 150, 184);
	lv_obj_set_style_bg_opa(pomo_ctrl, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(pomo_ctrl, 0, 0);
	lv_obj_set_style_pad_all(pomo_ctrl, 0, 0);
	lv_obj_remove_flag(pomo_ctrl, LV_OBJ_FLAG_SCROLLABLE);

	/* 统计小胶囊 */
	lv_obj_t *stats_box = lv_obj_create(pomo_ctrl);
	lv_obj_set_pos(stats_box, 0, 0);
	lv_obj_set_size(stats_box, 150, 30);
	lv_obj_set_style_bg_color(stats_box, lv_color_hex(0x161B22), 0);
	lv_obj_set_style_border_color(stats_box, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(stats_box, 1, 0);
	lv_obj_set_style_radius(stats_box, 10, 0);
	lv_obj_set_style_pad_all(stats_box, 0, 0);
	lv_obj_remove_flag(stats_box, LV_OBJ_FLAG_SCROLLABLE);

	s_p_lbl_pomo_stats = lv_label_create(stats_box);
	lv_obj_center(s_p_lbl_pomo_stats);
	lv_obj_set_style_text_font(s_p_lbl_pomo_stats, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(s_p_lbl_pomo_stats, lv_color_hex(0xF59E0B), 0);
	lv_label_set_text_static(s_p_lbl_pomo_stats, "今日已完成: 0 轮");

	/* 时长微调行 (-5分 / 25m / +5分) */
	s_p_btn_pomo_minus = lv_btn_create(pomo_ctrl);
	lv_obj_set_pos(s_p_btn_pomo_minus, 0, 38);
	lv_obj_set_size(s_p_btn_pomo_minus, 44, 30);
	lv_obj_set_style_bg_color(s_p_btn_pomo_minus, lv_color_hex(0x21262D), 0);
	lv_obj_set_style_border_color(s_p_btn_pomo_minus, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(s_p_btn_pomo_minus, 1, 0);
	lv_obj_set_style_radius(s_p_btn_pomo_minus, 8, 0);
	lv_obj_add_event_cb(s_p_btn_pomo_minus, prv_vOnPomoMinusClick, LV_EVENT_CLICKED, NULL);

	lv_obj_t *lbl_minus = lv_label_create(s_p_btn_pomo_minus);
	lv_obj_center(lbl_minus);
	lv_obj_set_style_text_font(lbl_minus, &ui_font_home_cn_12, 0);
	lv_label_set_text_static(lbl_minus, "-5m");

	s_p_lbl_pomo_dur = lv_label_create(pomo_ctrl);
	lv_obj_set_pos(s_p_lbl_pomo_dur, 48, 44);
	lv_obj_set_size(s_p_lbl_pomo_dur, 54, 20);
	lv_obj_set_style_text_align(s_p_lbl_pomo_dur, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_style_text_font(s_p_lbl_pomo_dur, &ui_font_barlow_condensed_medium_16, 0);
	lv_obj_set_style_text_color(s_p_lbl_pomo_dur, lv_color_hex(0xF3F4F6), 0);
	lv_label_set_text_static(s_p_lbl_pomo_dur, "25 min");

	s_p_btn_pomo_plus = lv_btn_create(pomo_ctrl);
	lv_obj_set_pos(s_p_btn_pomo_plus, 106, 38);
	lv_obj_set_size(s_p_btn_pomo_plus, 44, 30);
	lv_obj_set_style_bg_color(s_p_btn_pomo_plus, lv_color_hex(0x21262D), 0);
	lv_obj_set_style_border_color(s_p_btn_pomo_plus, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(s_p_btn_pomo_plus, 1, 0);
	lv_obj_set_style_radius(s_p_btn_pomo_plus, 8, 0);
	lv_obj_add_event_cb(s_p_btn_pomo_plus, prv_vOnPomoPlusClick, LV_EVENT_CLICKED, NULL);

	lv_obj_t *lbl_plus = lv_label_create(s_p_btn_pomo_plus);
	lv_obj_center(lbl_plus);
	lv_obj_set_style_text_font(lbl_plus, &ui_font_home_cn_12, 0);
	lv_label_set_text_static(lbl_plus, "+5m");

	/* 主操作大按钮 (开始 / 暂停) */
	s_p_btn_pomo_action = lv_btn_create(pomo_ctrl);
	lv_obj_set_pos(s_p_btn_pomo_action, 0, 78);
	lv_obj_set_size(s_p_btn_pomo_action, 150, 42);
	lv_obj_set_style_bg_color(s_p_btn_pomo_action, lv_color_hex(0x10B981), 0);
	lv_obj_set_style_radius(s_p_btn_pomo_action, 10, 0);
	lv_obj_add_event_cb(s_p_btn_pomo_action, prv_vOnPomoActionClick, LV_EVENT_CLICKED, NULL);

	s_p_lbl_pomo_action = lv_label_create(s_p_btn_pomo_action);
	lv_obj_center(s_p_lbl_pomo_action);
	lv_obj_set_style_text_font(s_p_lbl_pomo_action, &ui_font_home_cn_16, 0);
	lv_obj_set_style_text_color(s_p_lbl_pomo_action, lv_color_hex(0xFFFFFF), 0);
	lv_label_set_text_static(s_p_lbl_pomo_action, "开始专注");

	/* 复位按钮 */
	s_p_btn_pomo_reset = lv_btn_create(pomo_ctrl);
	lv_obj_set_pos(s_p_btn_pomo_reset, 0, 130);
	lv_obj_set_size(s_p_btn_pomo_reset, 150, 32);
	lv_obj_set_style_bg_color(s_p_btn_pomo_reset, lv_color_hex(0x21262D), 0);
	lv_obj_set_style_border_color(s_p_btn_pomo_reset, lv_color_hex(0x30363D), 0);
	lv_obj_set_style_border_width(s_p_btn_pomo_reset, 1, 0);
	lv_obj_set_style_radius(s_p_btn_pomo_reset, 10, 0);
	lv_obj_add_event_cb(s_p_btn_pomo_reset, prv_vOnPomoResetClick, LV_EVENT_CLICKED, NULL);

	lv_obj_t *lbl_reset = lv_label_create(s_p_btn_pomo_reset);
	lv_obj_center(lbl_reset);
	lv_obj_set_style_text_font(lbl_reset, &ui_font_home_cn_12, 0);
	lv_obj_set_style_text_color(lbl_reset, lv_color_hex(0x94A3B8), 0);
	lv_label_set_text_static(lbl_reset, "重置归零");
}

static void prv_vSetTabActive(lv_obj_t *btn, bool active)
{
	if (btn == NULL) return;
	if (active)
	{
		lv_obj_set_style_bg_color(btn, lv_color_hex(0x2563EB), 0);
		lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
	}
	else
	{
		lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
	}
}

static void prv_vUpdatePomoDisplay(void)
{
	if (s_p_lbl_pomo_time != NULL)
	{
		char sa_time[16];
		uint32_t m = s_ul_pomo_remaining_sec / 60U;
		uint32_t s = s_ul_pomo_remaining_sec % 60U;
		snprintf(sa_time, sizeof(sa_time), "%02lu:%02lu", (unsigned long)m, (unsigned long)s);
		lv_label_set_text(s_p_lbl_pomo_time, sa_time);
	}

	if (s_p_arc_pomo != NULL)
	{
		uint32_t total = (uint32_t)s_uc_pomo_duration_min * 60U;
		int32_t val = (total > 0) ? (int32_t)((s_ul_pomo_remaining_sec * 100U) / total) : 0;
		lv_arc_set_value(s_p_arc_pomo, val);
	}

	if (s_p_lbl_pomo_status != NULL)
	{
		if (s_b_pomo_running)
			lv_label_set_text_static(s_p_lbl_pomo_status, "专注中...");
		else if (s_ul_pomo_remaining_sec < ((uint32_t)s_uc_pomo_duration_min * 60U) && s_ul_pomo_remaining_sec > 0)
			lv_label_set_text_static(s_p_lbl_pomo_status, "已暂停");
		else if (s_ul_pomo_remaining_sec == 0)
			lv_label_set_text_static(s_p_lbl_pomo_status, "已完成!");
		else
			lv_label_set_text_static(s_p_lbl_pomo_status, "已就绪");
	}

	if (s_p_btn_pomo_action != NULL && s_p_lbl_pomo_action != NULL)
	{
		if (s_b_pomo_running)
		{
			lv_obj_set_style_bg_color(s_p_btn_pomo_action, lv_color_hex(0xF59E0B), 0);
			lv_label_set_text_static(s_p_lbl_pomo_action, "暂停计时");
		}
		else
		{
			lv_obj_set_style_bg_color(s_p_btn_pomo_action, lv_color_hex(0x10B981), 0);
			lv_label_set_text_static(s_p_lbl_pomo_action, "开始专注");
		}
	}

	if (s_p_lbl_pomo_dur != NULL)
	{
		char sa_dur[16];
		snprintf(sa_dur, sizeof(sa_dur), "%u min", (unsigned int)s_uc_pomo_duration_min);
		lv_label_set_text(s_p_lbl_pomo_dur, sa_dur);
	}

	if (s_p_lbl_pomo_stats != NULL)
	{
		char sa_stats[32];
		snprintf(sa_stats, sizeof(sa_stats), "今日已完成: %u 轮", (unsigned int)s_us_pomo_finished_count);
		lv_label_set_text(s_p_lbl_pomo_stats, sa_stats);
	}
}

//****************************************************Callbacks*****************************************************************//
static void prv_vOnBackBtnClick(lv_event_t *e)
{
	(void)e;
	/* 弹栈返回主页 Tile 1 (应用网格) */
	if (!bDisp_PagePop(1U))
		vDisp_RequestPageEx(PAGE_ID_WORK, 1U);
}

static void prv_vOnTabClockClick(lv_event_t *e)
{
	(void)e;
	vClockUi_SwitchView(CLOCK_VIEW_DIGITAL);
}

static void prv_vOnTabPomoClick(lv_event_t *e)
{
	(void)e;
	vClockUi_SwitchView(CLOCK_VIEW_POMODORO);
}

static void prv_vOnPomoMinusClick(lv_event_t *e)
{
	(void)e;
	vClockUi_AdjustPomodoroDuration(-5);
}

static void prv_vOnPomoPlusClick(lv_event_t *e)
{
	(void)e;
	vClockUi_AdjustPomodoroDuration(5);
}

static void prv_vOnPomoActionClick(lv_event_t *e)
{
	(void)e;
	vClockUi_TogglePomodoro();
}

static void prv_vOnPomoResetClick(lv_event_t *e)
{
	(void)e;
	vClockUi_ResetPomodoro();
}

#endif  /* boardDISPLAY_EN */
