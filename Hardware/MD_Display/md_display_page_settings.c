/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display
 * File    : md_display_page_settings.c
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : UniDisplay 系统设置与 WiFi 配网页面 (TFT+LVGL) - 调度 EEZ Main_Settings 界面与多子视图路由
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 *******************************************************************************************************************************/

//****************************************************Includes******************************************************************//
#include "MD_Display/md_display_data.h"

#if (boardDISPLAY_EN)
#include "uni_disp_core.h"
#include "MD_Display/md_display_task.h"
#include "MD_Display/md_display_api.h"
#include "user_ui/settings_ui_ext.h"

#include "lvgl.h"
#include "esp_log.h"
#include "eez_ui/screens.h"

//****************************************************Macros********************************************************************//
#ifndef SCREEN_ID_MAIN_SETTINGS
#define			SCREEN_ID_MAIN_SETTINGS					7
#endif

//****************************************************Parameter Initialization**************************************************//

//****************************************************Function Declaration******************************************************//
static void v_page_settings_enter(void);
static void v_page_settings_exit(void);
static void v_page_settings_update(const DispDataSnapshot_T *p_data, bool b_force);
static bool b_page_settings_event(DispEvent_E e_event, uint32_t ul_param);

const DispPage_T G_tPageSettings =
{
	.ePageId     = PAGE_ID_APP_SETTINGS,
	.vOnEnter    = v_page_settings_enter,
	.vOnExit     = v_page_settings_exit,
	.vOnUpdate   = v_page_settings_update,
	.bOnEvent    = b_page_settings_event,
	.usRefreshMs = 33,      /* 30FPS，与框架下限 dispFRAME_PERIOD_MIN_MS 对齐 */
};

/***********************************************************************************************************************
 * 函数功能    : 进入设置页面
 * 说明(备注)  : 加载设置主屏幕，初始化多子视图状态，绑定交互事件
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_settings_enter(void)
{
	DispDataSnapshot_T t_snapshot;

	/* 1. 加载设置主屏幕 (若尚未处于该屏) */
	vDisp_LoadScreen(SCREEN_ID_MAIN_SETTINGS);

	/* 2. 初始化子视图栈与事件绑定 */
	vSettingsUi_Init();
	vSettingsUi_Enter();

	/* 检查导航入参，支持外部直达特定子视图 (如主页快捷卡片直达 WiFi 选网或关于本机) */
	uint32_t ul_param = ulDisp_GetNavParam();
	if (ul_param < (uint32_t)SET_VIEW_MAX && ul_param != (uint32_t)SET_VIEW_HOME)
	{
		vSettingsUi_SwitchSubView((SettingsSubView_E)ul_param);
	}

	/* 3. 抓取一次快照用于首帧数据渲染 */
	vDisp_DataCaptureSnapshot(&t_snapshot);
	vSettingsUi_Update(&t_snapshot, true);

	lv_refr_now(NULL);

	/* 4. 进入工作页若背光未开启，显式点亮背光 */
	if (bDisp_IsBacklightOn() == false)
		bDisp_Switch(ST_ON, false);
}

/***********************************************************************************************************************
 * 函数功能    : 退出设置页面
 ************************************************************************************************************************/
static void v_page_settings_exit(void)
{
	vSettingsUi_Exit();
}

/***********************************************************************************************************************
 * 函数功能    : 设置页面帧更新
 * 传入参数    : p_data: 快照数据指针, b_force: 强制刷新标志
 ************************************************************************************************************************/
static void v_page_settings_update(const DispDataSnapshot_T *p_data, bool b_force)
{
	vSettingsUi_Update(p_data, b_force);
}

/***********************************************************************************************************************
 * 函数功能    : 设置页事件回调
 * 说明(备注)  : 短按逐级回退，根视图长按返回主页2应用网格
 * 传入参数    : e_event: 事件类型, ul_param: 事件参数
 * 返回值      : true: 已消费事件, false: 透传给框架
 ************************************************************************************************************************/
static bool b_page_settings_event(DispEvent_E e_event, uint32_t ul_param)
{
	(void)ul_param;

	if (e_event == DISP_EVT_KEY_SHORT)
	{
		/* 短按逐级返回子视图；若已在根视图则弹栈回父页 (结果 1 = 主页应用网格) */
		if (!bSettingsUi_NavigateBack())
		{
			if (!bDisp_PagePop(1U))
				vDisp_RequestPageEx(PAGE_ID_WORK, 1U);
		}
		return true;
	}
	else if (e_event == DISP_EVT_KEY_LONG)
	{
		/* 长按实体按键返回父页并带回结果 1 (主页应用网格); 空栈时退化为显式导航 */
		if (!bDisp_PagePop(1U))
			vDisp_RequestPageEx(PAGE_ID_WORK, 1U);
		return true;
	}

	return false;   /* 透传框架默认处理: 按键重置息屏倒计时, 故障自动弹窗等 */
}

#endif  /* boardDISPLAY_EN */
