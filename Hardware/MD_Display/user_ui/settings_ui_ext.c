/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display\user_ui
 * File    : settings_ui_ext.c
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : 系统设置与 WiFi 配网 UI 扩展控制逻辑实现 (纯 objects 结构体引用/6大子视图栈/背光亮度与NTP对时)
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 *******************************************************************************************************************************/

//****************************************************Includes******************************************************************//
#include <stdio.h>
#include <string.h>

#include "settings_ui_ext.h"

#if (boardDISPLAY_EN)
#include "lvgl.h"
#include "uni_disp_core.h"
#include "eez_ui/screens.h"
#include "eez_ui/fonts.h"
#include "eez_ui/vars.h"
#include "esp_log.h"
#include "esp_system.h"
#include "app_info.h"
#include "Hardware/WiFi/wifi_task.h"
#include "MD_Display/md_display_task.h"
#include "MD_Display/md_display_iface.h"

//****************************************************Macros********************************************************************//
#ifndef SCREEN_ID_MAIN_SETTINGS
#define			SCREEN_ID_MAIN_SETTINGS					7
#endif

//****************************************************Parameter Initialization**************************************************//
static const char       *TAG                     = "SettingsUi";
static SettingsSubView_E s_eCurSubView           = SET_VIEW_HOME;
static bool              s_b_events_bound        = false;
static bool              s_b_pwd_plain           = false;
static bool              s_b_ntp_enabled         = true;
static uint8_t           s_uc_current_brightness = 50;
static char              s_sa_selected_ssid[33]  = "YF-Home";
static lv_obj_t         *s_p_kb                  = NULL;
static lv_obj_t         *s_p_ta                  = NULL;
static lv_obj_t         *s_p_lbl_scan_tip        = NULL;

//****************************************************Function Declaration******************************************************//
static void prv_vOnCardWifiClick(lv_event_t *e);
static void prv_vOnCardDisplayClick(lv_event_t *e);
static void prv_vOnCardTimeClick(lv_event_t *e);
static void prv_vOnCardAboutClick(lv_event_t *e);
static void prv_vOnBackBtnClick(lv_event_t *e);
static void prv_vOnWifiSwClick(lv_event_t *e);
static void prv_vOnWifiScanClick(lv_event_t *e);
static void prv_vOnApItemClick(lv_event_t *e);
static void prv_vOnEyeBtnClick(lv_event_t *e);
static void prv_vOnConnectBtnClick(lv_event_t *e);
static void prv_vOnKeyboardEvent(lv_event_t *e);
static void prv_vOnBrightClick(lv_event_t *e);
static void prv_vOnAutoOffClick(lv_event_t *e);
static void prv_vOnTimeNtpSwClick(lv_event_t *e);
static void prv_vOnTimeSyncClick(lv_event_t *e);
static void prv_vSetBtnActive(lv_obj_t *btn, bool active);
static void prv_vUpdateBrightBtns(uint8_t pct);
static void prv_vUpdateAutoOffBtns(uint16_t sec);
static void prv_vUpdateTimeNtpUi(void);

// AP Slot Helper Functions
static inline lv_obj_t *prv_pGetApItem(uint8_t idx);
static inline lv_obj_t *prv_pGetApSsid(uint8_t idx);
static inline lv_obj_t *prv_pGetApSub(uint8_t idx);
static inline lv_obj_t *prv_pGetApRssi(uint8_t idx);
static inline lv_obj_t *prv_pGetApLock(uint8_t idx);

/***********************************************************************************************************************
 * 函数功能    : 设置中心 UI 初始化
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vSettingsUi_Init(void)
{
	s_eCurSubView           = SET_VIEW_HOME;
	s_b_pwd_plain           = false;
	s_b_ntp_enabled         = true;
	s_uc_current_brightness = ucDisp_GetBacklightBrightness();
}

/***********************************************************************************************************************
 * 函数功能    : 切换子视图并同步顶栏文案与互斥显隐
 * 传入参数    : e_target: 目标子视图枚举值
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vSettingsUi_SwitchSubView(SettingsSubView_E e_target)
{
	s_eCurSubView = e_target;

	/* 1. 通过 objects 结构体互斥显隐 6 个子面板 (消除脆弱的子对象数字索引) */
	if (objects.panel_set_home != NULL)
	{
		if (e_target == SET_VIEW_HOME)
			lv_obj_clear_flag(objects.panel_set_home, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(objects.panel_set_home, LV_OBJ_FLAG_HIDDEN);
	}

	if (objects.panel_wifi_list != NULL)
	{
		if (e_target == SET_VIEW_WIFI_LIST)
			lv_obj_clear_flag(objects.panel_wifi_list, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(objects.panel_wifi_list, LV_OBJ_FLAG_HIDDEN);
	}

	if (objects.panel_wifi_pwd != NULL)
	{
		if (e_target == SET_VIEW_WIFI_PWD)
			lv_obj_clear_flag(objects.panel_wifi_pwd, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(objects.panel_wifi_pwd, LV_OBJ_FLAG_HIDDEN);
	}

	if (objects.panel_set_display != NULL)
	{
		if (e_target == SET_VIEW_DISPLAY)
			lv_obj_clear_flag(objects.panel_set_display, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(objects.panel_set_display, LV_OBJ_FLAG_HIDDEN);
	}

	if (objects.panel_set_time != NULL)
	{
		if (e_target == SET_VIEW_TIME)
			lv_obj_clear_flag(objects.panel_set_time, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(objects.panel_set_time, LV_OBJ_FLAG_HIDDEN);
	}

	if (objects.panel_set_about != NULL)
	{
		if (e_target == SET_VIEW_ABOUT)
			lv_obj_clear_flag(objects.panel_set_about, LV_OBJ_FLAG_HIDDEN);
		else
			lv_obj_add_flag(objects.panel_set_about, LV_OBJ_FLAG_HIDDEN);
	}

	/* 2. 更新顶栏标题与返回按钮文案 */
	switch (e_target)
	{
		case SET_VIEW_HOME:
			set_var_settings_nav_title("系统设置");
			set_var_settings_back_label("‹ 主页");
			break;

		case SET_VIEW_WIFI_LIST:
			set_var_settings_nav_title("无线网络");
			set_var_settings_back_label("‹ 设置");
			/* 进入 WiFi 列表时自动触发一次后台热点扫描 */
			if (!bWiFi_IsScanning())
			{
				bWiFi_StartScan();
			}
			break;

		case SET_VIEW_WIFI_PWD:
			set_var_settings_nav_title("输入密钥");
			set_var_settings_back_label("‹ 列表");
			if (objects.lbl_pwd_target != NULL)
			{
				char sa_buf[64];
				snprintf(sa_buf, sizeof(sa_buf), "连接至: %s", s_sa_selected_ssid);
				lv_label_set_text(objects.lbl_pwd_target, sa_buf);
			}
			if (s_p_ta != NULL)
			{
				lv_textarea_set_text(s_p_ta, "");
			}
			break;

		case SET_VIEW_DISPLAY:
			set_var_settings_nav_title("显示与亮度");
			set_var_settings_back_label("‹ 设置");
			prv_vUpdateBrightBtns(s_uc_current_brightness);
			prv_vUpdateAutoOffBtns(tAppMemParam.tDISP.usAutoOffTime);
			break;

		case SET_VIEW_TIME:
			set_var_settings_nav_title("时间与地区");
			set_var_settings_back_label("‹ 设置");
			prv_vUpdateTimeNtpUi();
			break;

		case SET_VIEW_ABOUT:
			set_var_settings_nav_title("关于本机");
			set_var_settings_back_label("‹ 设置");
			if (objects.obj60 != NULL)
			{
				char sa_heap[32];
				snprintf(sa_heap, sizeof(sa_heap), "%lu KB (空闲)", (unsigned long)(esp_get_free_heap_size() / 1024));
				lv_label_set_text(objects.obj60, sa_heap);
			}
			break;

		default:
			break;
	}
}

/***********************************************************************************************************************
 * 函数功能    : 获取当前子视图
 * 返回值      : SettingsSubView_E
 ************************************************************************************************************************/
SettingsSubView_E eSettingsUi_GetCurSubView(void)
{
	return s_eCurSubView;
}

/***********************************************************************************************************************
 * 函数功能    : 处理逐级回退逻辑
 * 说明(备注)  : 在子视图内消费并返回 true；在根设置页返回 false (交由页面切回主页2)
 * 返回值      : true: 已在子视图间回退; false: 需退出设置页面
 ************************************************************************************************************************/
bool bSettingsUi_NavigateBack(void)
{
	if (s_eCurSubView == SET_VIEW_WIFI_PWD)
	{
		vSettingsUi_SwitchSubView(SET_VIEW_WIFI_LIST);
		return true;
	}
	else if (s_eCurSubView != SET_VIEW_HOME)
	{
		vSettingsUi_SwitchSubView(SET_VIEW_HOME);
		return true;
	}
	else
	{
		return false;
	}
}

/***********************************************************************************************************************
 * 函数功能    : 进入设置页面事件绑定与组件创建
 ************************************************************************************************************************/
void vSettingsUi_Enter(void)
{
	/* 从硬件或记忆参数同步当前亮度 */
	s_uc_current_brightness = ucDisp_GetBacklightBrightness();

	/* 1. 默认切入设置主菜单 */
	vSettingsUi_SwitchSubView(SET_VIEW_HOME);

	/* 若已完成事件绑定与组件创建，无需重复初始化 */
	if (s_b_events_bound)
	{
		return;
	}

	/* 2. 顶栏返回按钮事件绑定 */
	if (objects.btn_settings_back != NULL)
	{
		lv_obj_add_event_cb(objects.btn_settings_back, prv_vOnBackBtnClick, LV_EVENT_CLICKED, NULL);
	}

	/* 3. 视图 0: 卡片点击事件绑定 */
	if (objects.card_set_wifi != NULL)
		lv_obj_add_event_cb(objects.card_set_wifi, prv_vOnCardWifiClick, LV_EVENT_CLICKED, NULL);
	if (objects.card_set_display != NULL)
		lv_obj_add_event_cb(objects.card_set_display, prv_vOnCardDisplayClick, LV_EVENT_CLICKED, NULL);
	if (objects.card_set_time != NULL)
		lv_obj_add_event_cb(objects.card_set_time, prv_vOnCardTimeClick, LV_EVENT_CLICKED, NULL);
	if (objects.card_set_about != NULL)
		lv_obj_add_event_cb(objects.card_set_about, prv_vOnCardAboutClick, LV_EVENT_CLICKED, NULL);

	/* 4. 视图 1: WiFi 开关与扫描、列表项点击绑定 */
	if (objects.btn_wifi_sw != NULL)
	{
		lv_obj_add_flag(objects.btn_wifi_sw, LV_OBJ_FLAG_CLICKABLE);
		lv_obj_add_event_cb(objects.btn_wifi_sw, prv_vOnWifiSwClick, LV_EVENT_CLICKED, NULL);
	}
	if (objects.btn_wifi_scan != NULL)
	{
		lv_obj_add_flag(objects.btn_wifi_scan, LV_OBJ_FLAG_CLICKABLE);
		lv_obj_add_event_cb(objects.btn_wifi_scan, prv_vOnWifiScanClick, LV_EVENT_CLICKED, NULL);
	}
	if (objects.lbl_wifi_scan_txt != NULL)
	{
		lv_obj_add_flag(objects.lbl_wifi_scan_txt, LV_OBJ_FLAG_EVENT_BUBBLE);
	}
	if (objects.img_wifi_scan != NULL)
	{
		lv_obj_add_flag(objects.img_wifi_scan, LV_OBJ_FLAG_EVENT_BUBBLE);
	}

	if (objects.list_wifi_aps != NULL && s_p_lbl_scan_tip == NULL)
	{
		s_p_lbl_scan_tip = lv_label_create(objects.list_wifi_aps);
		lv_obj_set_pos(s_p_lbl_scan_tip, 0, 50);
		lv_obj_set_size(s_p_lbl_scan_tip, 296, 40);
		lv_obj_set_style_text_align(s_p_lbl_scan_tip, LV_TEXT_ALIGN_CENTER, 0);
		lv_obj_set_style_text_color(s_p_lbl_scan_tip, lv_color_hex(0x94A3B8), 0);
		lv_obj_set_style_text_font(s_p_lbl_scan_tip, &ui_font_home_cn_12, 0);
		lv_obj_add_flag(s_p_lbl_scan_tip, LV_OBJ_FLAG_HIDDEN);
	}

	for (uint8_t i = 0; i < dispWIFI_MAX_SCAN_ITEMS; i++)
	{
		lv_obj_t *item = prv_pGetApItem(i);
		if (item != NULL)
		{
			lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
			lv_obj_add_event_cb(item, prv_vOnApItemClick, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
		}
	}

	/* 5. 视图 2: 密码输入区与软键盘实例化 */
	if (objects.box_pwd_input != NULL && s_p_ta == NULL)
	{
		s_p_ta = lv_textarea_create(objects.box_pwd_input);
		lv_obj_set_size(s_p_ta, 190, 26);
		lv_obj_set_pos(s_p_ta, 6, 3);
		lv_textarea_set_one_line(s_p_ta, true);
		lv_textarea_set_password_mode(s_p_ta, true);
		lv_textarea_set_max_length(s_p_ta, 32);
		lv_obj_set_style_bg_opa(s_p_ta, 0, 0);
		lv_obj_set_style_border_width(s_p_ta, 0, 0);
		lv_obj_set_style_text_color(s_p_ta, lv_color_hex(0xFFFFFF), 0);
	}

	if (objects.btn_pwd_eye != NULL)
	{
		lv_obj_add_event_cb(objects.btn_pwd_eye, prv_vOnEyeBtnClick, LV_EVENT_CLICKED, NULL);
	}

	if (objects.btn_pwd_connect != NULL)
	{
		lv_obj_add_event_cb(objects.btn_pwd_connect, prv_vOnConnectBtnClick, LV_EVENT_CLICKED, NULL);
	}

	if (objects.box_pwd_keyboard != NULL && s_p_kb == NULL)
	{
		s_p_kb = lv_keyboard_create(objects.box_pwd_keyboard);
		lv_obj_set_size(s_p_kb, 304, 132);
		lv_obj_set_pos(s_p_kb, 0, 0);
		lv_keyboard_set_mode(s_p_kb, LV_KEYBOARD_MODE_TEXT_LOWER);
		if (s_p_ta != NULL)
		{
			lv_keyboard_set_textarea(s_p_kb, s_p_ta);
		}
		lv_obj_add_event_cb(s_p_kb, prv_vOnKeyboardEvent, LV_EVENT_ALL, NULL);
	}

	/* 6. 视图 3: 显示与亮度预设按键绑定 */
	if (objects.btn_bright_25 != NULL)
		lv_obj_add_event_cb(objects.btn_bright_25, prv_vOnBrightClick, LV_EVENT_CLICKED, (void *)(uintptr_t)25);
	if (objects.btn_bright_50 != NULL)
		lv_obj_add_event_cb(objects.btn_bright_50, prv_vOnBrightClick, LV_EVENT_CLICKED, (void *)(uintptr_t)50);
	if (objects.btn_bright_75 != NULL)
		lv_obj_add_event_cb(objects.btn_bright_75, prv_vOnBrightClick, LV_EVENT_CLICKED, (void *)(uintptr_t)75);
	if (objects.btn_bright_100 != NULL)
		lv_obj_add_event_cb(objects.btn_bright_100, prv_vOnBrightClick, LV_EVENT_CLICKED, (void *)(uintptr_t)100);

	if (objects.btn_off_none != NULL)
		lv_obj_add_event_cb(objects.btn_off_none, prv_vOnAutoOffClick, LV_EVENT_CLICKED, (void *)(uintptr_t)0);
	if (objects.btn_off_15s != NULL)
		lv_obj_add_event_cb(objects.btn_off_15s, prv_vOnAutoOffClick, LV_EVENT_CLICKED, (void *)(uintptr_t)15);
	if (objects.btn_off_30s != NULL)
		lv_obj_add_event_cb(objects.btn_off_30s, prv_vOnAutoOffClick, LV_EVENT_CLICKED, (void *)(uintptr_t)30);
	if (objects.btn_off_1m != NULL)
		lv_obj_add_event_cb(objects.btn_off_1m, prv_vOnAutoOffClick, LV_EVENT_CLICKED, (void *)(uintptr_t)60);

	/* 7. 视图 4: 时间与地区对时与开关绑定 */
	if (objects.btn_time_ntp_sw != NULL)
		lv_obj_add_event_cb(objects.btn_time_ntp_sw, prv_vOnTimeNtpSwClick, LV_EVENT_CLICKED, NULL);
	if (objects.btn_time_sync != NULL)
		lv_obj_add_event_cb(objects.btn_time_sync, prv_vOnTimeSyncClick, LV_EVENT_CLICKED, NULL);

	s_b_events_bound = true;
}

/***********************************************************************************************************************
 * 函数功能    : 退出设置页面清理
 ************************************************************************************************************************/
void vSettingsUi_Exit(void)
{
	/* 切回主菜单，保持事件与已分配原生组件复用 */
	s_eCurSubView = SET_VIEW_HOME;
}

/***********************************************************************************************************************
 * 函数功能    : 依快照刷新设置中心数据
 ************************************************************************************************************************/
void vSettingsUi_Update(const DispDataSnapshot_T *p_data, bool b_force)
{
	if (p_data == NULL)
	{
		return;
	}

	/* 1. 更新顶部当前 WiFi SSID 与首页卡片副标题 */
	if (b_force || (p_data->eWifiState == WIFI_CONN_CONNECTED))
	{
		if (p_data->eWifiState == WIFI_CONN_CONNECTED && p_data->saConnectedSsid[0] != '\0')
		{
			set_var_settings_top_ssid(p_data->saConnectedSsid);
			char sa_sub[64];
			snprintf(sa_sub, sizeof(sa_sub), "%s · 已连接", p_data->saConnectedSsid);
			set_var_settings_wifi_sub(sa_sub);
			set_var_settings_wifi_badge("已连接");
		}
		else if (p_data->eWifiState == WIFI_CONN_CONNECTING)
		{
			set_var_settings_top_ssid("连接中...");
			set_var_settings_wifi_badge("连接中");
			set_var_settings_wifi_sub("正在获取网络地址");
		}
		else
		{
			set_var_settings_top_ssid("未连接");
			set_var_settings_wifi_badge("待连接");
			set_var_settings_wifi_sub("点击搜索并连接");
		}
	}

	/* 2. 若当前在 WiFi 列表视图，刷新开关状态、扫描状态与 6 槽位热点数据 */
	if (s_eCurSubView == SET_VIEW_WIFI_LIST)
	{
		/* 2.1 WiFi 开启状态文案同步 */
		if (objects.lbl_wifi_sw_state != NULL)
		{
			if (p_data->bWifiEnabled)
			{
				lv_label_set_text_static(objects.lbl_wifi_sw_state, "Wi-Fi 已开启");
				lv_obj_set_style_text_color(objects.lbl_wifi_sw_state, lv_color_hex(0xFFFFFF), 0);
			}
			else
			{
				lv_label_set_text_static(objects.lbl_wifi_sw_state, "Wi-Fi 已关闭");
				lv_obj_set_style_text_color(objects.lbl_wifi_sw_state, lv_color_hex(0x6B7280), 0);
			}
		}

		/* 2.2 扫描按键文案与视觉状态反馈 */
		bool b_scanning = (p_data->eWifiState == WIFI_CONN_SCANNING);
		if (objects.lbl_wifi_scan_txt != NULL)
		{
			lv_label_set_text_static(objects.lbl_wifi_scan_txt, b_scanning ? "扫描中..." : "扫描网络");
		}
		if (objects.btn_wifi_scan != NULL)
		{
			lv_obj_set_style_bg_opa(objects.btn_wifi_scan, b_scanning ? 100 : 36, LV_PART_MAIN | LV_STATE_DEFAULT);
			lv_obj_set_style_border_color(objects.btn_wifi_scan, b_scanning ? lv_color_hex(0x60A5FA) : lv_color_hex(0x38BDF8), LV_PART_MAIN | LV_STATE_DEFAULT);
		}

		/* 2.3 空白提示或热点列表展示 */
		if (s_p_lbl_scan_tip != NULL)
		{
			if (p_data->ucWifiApCount == 0)
			{
				lv_obj_clear_flag(s_p_lbl_scan_tip, LV_OBJ_FLAG_HIDDEN);
				if (b_scanning)
					lv_label_set_text_static(s_p_lbl_scan_tip, "正在搜索周边无线网络...\n请稍候");
				else if (!p_data->bWifiEnabled)
					lv_label_set_text_static(s_p_lbl_scan_tip, "Wi-Fi 射频已关闭\n请点击左侧开关开启");
				else
					lv_label_set_text_static(s_p_lbl_scan_tip, "未发现 Wi-Fi 热点\n请点击右上角「扫描网络」");
			}
			else
			{
				lv_obj_add_flag(s_p_lbl_scan_tip, LV_OBJ_FLAG_HIDDEN);
			}
		}

		/* 2.4 刷新 6 槽位热点数据 */
		for (uint8_t i = 0; i < dispWIFI_MAX_SCAN_ITEMS; i++)
		{
			lv_obj_t *item = prv_pGetApItem(i);
			if (item == NULL) continue;

			if (i < p_data->ucWifiApCount)
			{
				lv_obj_clear_flag(item, LV_OBJ_FLAG_HIDDEN);
				const WifiApNode_T *p_ap = &p_data->taWifiApList[i];

				/* SSID Label */
				lv_obj_t *lbl_ssid = prv_pGetApSsid(i);
				if (lbl_ssid != NULL)
				{
					lv_label_set_text(lbl_ssid, p_ap->saSsid);
				}

				/* Sub Label */
				lv_obj_t *lbl_sub = prv_pGetApSub(i);
				if (lbl_sub != NULL)
				{
					if (p_ap->bConnected)
					{
						char sa_ip_txt[48];
						snprintf(sa_ip_txt, sizeof(sa_ip_txt), "✓ 已连接 · %s", p_data->saLocalIp);
						lv_label_set_text(lbl_sub, sa_ip_txt);
						lv_obj_set_style_text_color(lbl_sub, lv_color_hex(0x4ADE80), 0);
					}
					else
					{
						lv_label_set_text_static(lbl_sub, p_ap->bSecure ? "点击输入密码连接" : "开放网络 · 点击直连");
						lv_obj_set_style_text_color(lbl_sub, lv_color_hex(0x6B7280), 0);
					}
				}

				/* RSSI Label */
				lv_obj_t *lbl_rssi = prv_pGetApRssi(i);
				if (lbl_rssi != NULL)
				{
					char sa_rssi[16];
					snprintf(sa_rssi, sizeof(sa_rssi), "%ddBm", p_ap->cRssi);
					lv_label_set_text(lbl_rssi, sa_rssi);
				}

				/* Lock Image */
				lv_obj_t *img_lock = prv_pGetApLock(i);
				if (img_lock != NULL)
				{
					if (p_ap->bSecure)
						lv_obj_clear_flag(img_lock, LV_OBJ_FLAG_HIDDEN);
					else
						lv_obj_add_flag(img_lock, LV_OBJ_FLAG_HIDDEN);
				}
			}
			else
			{
				/* 多余槽位隐藏 */
				lv_obj_add_flag(item, LV_OBJ_FLAG_HIDDEN);
			}
		}
	}
	/* 3. 若当前在时间与地区视图，更新本地时间与对时状态 */
	else if (s_eCurSubView == SET_VIEW_TIME)
	{
		char sa_time[32];
		vWiFi_SntpGetTimeStr(sa_time, sizeof(sa_time));
		if (sa_time[0] != '\0')
		{
			set_var_settings_time_str(sa_time);
			if (objects.lbl_time_sync_txt != NULL)
			{
				lv_label_set_text_static(objects.lbl_time_sync_txt, "立即对时");
			}
		}
		else
		{
			set_var_settings_time_str("未对时 (待同步)");
		}
	}
	/* 4. 若当前在关于本机视图，更新实时空闲内存 */
	else if (s_eCurSubView == SET_VIEW_ABOUT)
	{
		if (objects.obj60 != NULL)
		{
			char sa_heap[32];
			snprintf(sa_heap, sizeof(sa_heap), "%lu KB (空闲)", (unsigned long)(esp_get_free_heap_size() / 1024));
			lv_label_set_text(objects.obj60, sa_heap);
		}
	}
}

//****************************************************Callbacks*****************************************************************//
static void prv_vOnCardWifiClick(lv_event_t *e)
{
	(void)e;
	vSettingsUi_SwitchSubView(SET_VIEW_WIFI_LIST);
}

static void prv_vOnCardDisplayClick(lv_event_t *e)
{
	(void)e;
	vSettingsUi_SwitchSubView(SET_VIEW_DISPLAY);
}

static void prv_vOnCardTimeClick(lv_event_t *e)
{
	(void)e;
	vSettingsUi_SwitchSubView(SET_VIEW_TIME);
}

static void prv_vOnCardAboutClick(lv_event_t *e)
{
	(void)e;
	vSettingsUi_SwitchSubView(SET_VIEW_ABOUT);
}

static void prv_vOnBackBtnClick(lv_event_t *e)
{
	(void)e;
	if (!bSettingsUi_NavigateBack())
	{
		/* 根设置页返回: 弹栈回父页并带回结果 1 (主页应用网格); 空栈时退化为显式导航 */
		if (!bDisp_PagePop(1U))
			vDisp_RequestPageEx(PAGE_ID_WORK, 1U);
	}
}

static void prv_vOnWifiSwClick(lv_event_t *e)
{
	(void)e;
	if (bWiFi_IsConnected())
	{
		ESP_LOGI(TAG, "用户触发断开当前 WiFi 连接");
		bWiFi_Disconnect();
	}
	else
	{
		ESP_LOGI(TAG, "用户触发启动 WiFi 扫描与自动重连");
		bWiFi_StartScan();
	}
}

static void prv_vOnWifiScanClick(lv_event_t *e)
{
	(void)e;
	ESP_LOGI(TAG, "用户触发 WiFi 重新扫描");
	if (bWiFi_StartScan())
	{
		if (objects.lbl_wifi_scan_txt != NULL)
			lv_label_set_text_static(objects.lbl_wifi_scan_txt, "扫描中...");
		if (objects.btn_wifi_scan != NULL)
		{
			lv_obj_set_style_bg_opa(objects.btn_wifi_scan, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
			lv_obj_set_style_border_color(objects.btn_wifi_scan, lv_color_hex(0x60A5FA), LV_PART_MAIN | LV_STATE_DEFAULT);
		}
	}
	else
	{
		ESP_LOGW(TAG, "WiFi 扫描正在进行中或射频已停用");
	}
}

static void prv_vOnApItemClick(lv_event_t *e)
{
	uintptr_t idx = (uintptr_t)lv_event_get_user_data(e);
	if (idx >= dispWIFI_MAX_SCAN_ITEMS)
		return;

	lv_obj_t *lbl_ssid = prv_pGetApSsid((uint8_t)idx);
	if (lbl_ssid != NULL)
	{
		const char *text = lv_label_get_text(lbl_ssid);
		if (text != NULL && text[0] != '\0')
		{
			strncpy(s_sa_selected_ssid, text, sizeof(s_sa_selected_ssid) - 1);
			s_sa_selected_ssid[sizeof(s_sa_selected_ssid) - 1] = '\0';
		}
	}

	/* 检查该热点是否已经处于连接态 */
	lv_obj_t *lbl_sub = prv_pGetApSub((uint8_t)idx);
	if (lbl_sub != NULL)
	{
		const char *sub_text = lv_label_get_text(lbl_sub);
		if (sub_text != NULL && strstr(sub_text, "已连接") != NULL)
		{
			ESP_LOGI(TAG, "热点 [%s] 已经处于已连接状态", s_sa_selected_ssid);
			return;
		}
	}

	/* 检查是否为开放热点 (通过 lock 图标显隐状态判断) */
	lv_obj_t *img_lock = prv_pGetApLock((uint8_t)idx);
	bool b_locked = (img_lock != NULL) && !lv_obj_has_flag(img_lock, LV_OBJ_FLAG_HIDDEN);

	if (!b_locked)
	{
		/* 开放网络免密码直接发起连接 */
		ESP_LOGI(TAG, "连接至开放网络 [%s] (无密码)", s_sa_selected_ssid);
		bWiFi_Connect(s_sa_selected_ssid, "");
		return;
	}

	/* 切入密码输入子页 */
	vSettingsUi_SwitchSubView(SET_VIEW_WIFI_PWD);
}

static void prv_vOnEyeBtnClick(lv_event_t *e)
{
	(void)e;
	s_b_pwd_plain = !s_b_pwd_plain;
	if (s_p_ta != NULL)
	{
		lv_textarea_set_password_mode(s_p_ta, !s_b_pwd_plain);
	}
}

static void prv_vOnConnectBtnClick(lv_event_t *e)
{
	(void)e;
	const char *pwd = (s_p_ta != NULL) ? lv_textarea_get_text(s_p_ta) : "";
	size_t len = strlen(pwd);

	if (len < 8U)
	{
		ESP_LOGW(TAG, "密码不足8位, 拦截连接请求");
		return;
	}

	ESP_LOGI(TAG, "下发连接指令: SSID=%s, PWD=%s", s_sa_selected_ssid, pwd);
	bWiFi_Connect(s_sa_selected_ssid, pwd);
	vSettingsUi_SwitchSubView(SET_VIEW_WIFI_LIST);
}

static void prv_vOnKeyboardEvent(lv_event_t *e)
{
	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_READY)
	{
		prv_vOnConnectBtnClick(NULL);
	}
	else if (code == LV_EVENT_CANCEL)
	{
		vSettingsUi_SwitchSubView(SET_VIEW_WIFI_LIST);
	}
}

static void prv_vOnBrightClick(lv_event_t *e)
{
	uintptr_t pct = (uintptr_t)lv_event_get_user_data(e);
	s_uc_current_brightness = (uint8_t)pct;

	/* 1. 硬件 PWM 输出调光 */
	vDisp_SetBacklightBrightness(s_uc_current_brightness);

	/* 2. 更新显示记忆参数并持久化至 EasyFlash */
	tAppMemParam.tDISP.ucHighLightValue = s_uc_current_brightness;
	cApp_UpdateMemParam(tDispMemParamStr);

	/* 3. 刷新按钮选中外观 */
	prv_vUpdateBrightBtns(s_uc_current_brightness);
	ESP_LOGI(TAG, "设置屏幕亮度: %u%% (硬件PWM已输出并持久化)", (unsigned int)pct);
}

static void prv_vOnAutoOffClick(lv_event_t *e)
{
	uintptr_t sec = (uintptr_t)lv_event_get_user_data(e);

	/* 1. 更新息屏时间并持久化至 EasyFlash */
	tAppMemParam.tDISP.usAutoOffTime = (uint16_t)sec;
	cApp_UpdateMemParam(tDispMemParamStr);

	/* 2. 刷新按钮选中外观 */
	prv_vUpdateAutoOffBtns((uint16_t)sec);
	ESP_LOGI(TAG, "设置自动息屏时间: %u秒 (已持久化)", (unsigned int)sec);
}

static void prv_vOnTimeNtpSwClick(lv_event_t *e)
{
	(void)e;
	s_b_ntp_enabled = !s_b_ntp_enabled;
	prv_vUpdateTimeNtpUi();
	ESP_LOGI(TAG, "NTP 自动对时开关: %s", s_b_ntp_enabled ? "开启" : "关闭");
}

static void prv_vOnTimeSyncClick(lv_event_t *e)
{
	(void)e;
	ESP_LOGI(TAG, "用户触发立即对时");
	if (bWiFi_SntpSync())
	{
		if (objects.lbl_time_sync_txt != NULL)
		{
			lv_label_set_text_static(objects.lbl_time_sync_txt, "对时中...");
		}
	}
	else
	{
		ESP_LOGW(TAG, "WiFi 未连接，对时请求失败");
	}
}

static void prv_vSetBtnActive(lv_obj_t *btn, bool active)
{
	if (btn == NULL) return;
	if (active)
	{
		lv_obj_set_style_bg_color(btn, lv_color_hex(0x2563eb), LV_PART_MAIN | LV_STATE_DEFAULT);
		lv_obj_set_style_border_color(btn, lv_color_hex(0x60a5fa), LV_PART_MAIN | LV_STATE_DEFAULT);
	}
	else
	{
		lv_obj_set_style_bg_color(btn, lv_color_hex(0x21262d), LV_PART_MAIN | LV_STATE_DEFAULT);
		lv_obj_set_style_border_color(btn, lv_color_hex(0x30363d), LV_PART_MAIN | LV_STATE_DEFAULT);
	}
}

static void prv_vUpdateBrightBtns(uint8_t pct)
{
	prv_vSetBtnActive(objects.btn_bright_25,  pct == 25);
	prv_vSetBtnActive(objects.btn_bright_50,  pct == 50);
	prv_vSetBtnActive(objects.btn_bright_75,  pct == 75);
	prv_vSetBtnActive(objects.btn_bright_100, pct == 100);

	char sa_val[16];
	snprintf(sa_val, sizeof(sa_val), "%u%%", pct);
	set_var_settings_disp_brightness(sa_val);
}

static void prv_vUpdateAutoOffBtns(uint16_t sec)
{
	prv_vSetBtnActive(objects.btn_off_none, sec == 0);
	prv_vSetBtnActive(objects.btn_off_15s,  sec == 15);
	prv_vSetBtnActive(objects.btn_off_30s,  sec == 30);
	prv_vSetBtnActive(objects.btn_off_1m,   sec == 60);

	const char *str = "常亮";
	if (sec == 15) str = "15秒";
	else if (sec == 30) str = "30秒";
	else if (sec == 60) str = "1分钟";
	else if (sec > 0)
	{
		static char sa_sec[16];
		snprintf(sa_sec, sizeof(sa_sec), "%u秒", sec);
		str = sa_sec;
	}
	set_var_settings_disp_auto_off(str);
}

static void prv_vUpdateTimeNtpUi(void)
{
	if (objects.btn_time_ntp_sw != NULL)
	{
		if (s_b_ntp_enabled)
		{
			lv_obj_set_style_bg_color(objects.btn_time_ntp_sw, lv_color_hex(0x2563eb), LV_PART_MAIN | LV_STATE_DEFAULT);
		}
		else
		{
			lv_obj_set_style_bg_color(objects.btn_time_ntp_sw, lv_color_hex(0x374151), LV_PART_MAIN | LV_STATE_DEFAULT);
		}
	}
	set_var_settings_time_ntp_status(s_b_ntp_enabled ? "开启" : "关闭");
}

static inline lv_obj_t *prv_pGetApItem(uint8_t idx)
{
	switch (idx)
	{
		case 0: return objects.wifi_item_0;
		case 1: return objects.wifi_item_1;
		case 2: return objects.wifi_item_2;
		case 3: return objects.wifi_item_3;
		case 4: return objects.wifi_item_4;
		case 5: return objects.wifi_item_5;
		default: return NULL;
	}
}

static inline lv_obj_t *prv_pGetApSsid(uint8_t idx)
{
	switch (idx)
	{
		case 0: return objects.wifi_item_ssid_0;
		case 1: return objects.wifi_item_ssid_1;
		case 2: return objects.wifi_item_ssid_2;
		case 3: return objects.wifi_item_ssid_3;
		case 4: return objects.wifi_item_ssid_4;
		case 5: return objects.wifi_item_ssid_5;
		default: return NULL;
	}
}

static inline lv_obj_t *prv_pGetApSub(uint8_t idx)
{
	switch (idx)
	{
		case 0: return objects.wifi_item_sub_0;
		case 1: return objects.wifi_item_sub_1;
		case 2: return objects.wifi_item_sub_2;
		case 3: return objects.wifi_item_sub_3;
		case 4: return objects.wifi_item_sub_4;
		case 5: return objects.wifi_item_sub_5;
		default: return NULL;
	}
}

static inline lv_obj_t *prv_pGetApRssi(uint8_t idx)
{
	switch (idx)
	{
		case 0: return objects.wifi_item_rssi_0;
		case 1: return objects.wifi_item_rssi_1;
		case 2: return objects.wifi_item_rssi_2;
		case 3: return objects.wifi_item_rssi_3;
		case 4: return objects.wifi_item_rssi_4;
		case 5: return objects.wifi_item_rssi_5;
		default: return NULL;
	}
}

static inline lv_obj_t *prv_pGetApLock(uint8_t idx)
{
	switch (idx)
	{
		case 0: return objects.wifi_item_lock_0;
		case 1: return objects.wifi_item_lock_1;
		case 2: return objects.wifi_item_lock_2;
		case 3: return objects.wifi_item_lock_3;
		case 4: return objects.wifi_item_lock_4;
		case 5: return objects.wifi_item_lock_5;
		default: return NULL;
	}
}

#endif  /* boardDISPLAY_EN */
