/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display
 * File    : md_display_page_clock.c
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : UniDisplay 时钟与番茄钟专注应用页面 (TFT+LVGL) - 全屏大字号翻页时钟与环形专注计时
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
#include "user_ui/clock_ui_ext.h"

#include "lvgl.h"
#include "esp_log.h"

//****************************************************Macros********************************************************************//
#ifndef SCREEN_ID_MAIN_CLOCK
#define			SCREEN_ID_MAIN_CLOCK					8
#endif

//****************************************************Parameter Initialization**************************************************//

//****************************************************Function Declaration******************************************************//
static void v_page_clock_enter(void);
static void v_page_clock_exit(void);
static void v_page_clock_update(const DispDataSnapshot_T *p_data, bool b_force);
static bool b_page_clock_event(DispEvent_E e_event, uint32_t ul_param);

const DispPage_T G_tPageClock =
{
	.ePageId     = PAGE_ID_APP_CLOCK,
	.vOnEnter    = v_page_clock_enter,
	.vOnExit     = v_page_clock_exit,
	.vOnUpdate   = v_page_clock_update,
	.bOnEvent    = b_page_clock_event,
	.usRefreshMs = 33,      /* 30FPS，与框架下限 dispFRAME_PERIOD_MIN_MS 对齐 */
};

/***********************************************************************************************************************
 * 函数功能    : 进入时钟与番茄钟应用页面
 * 说明(备注)  : 加载时钟主屏幕，初始化子视图状态，首刷快照数据并确保背光开启
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_clock_enter(void)
{
	DispDataSnapshot_T t_snapshot;

	/* 1. 加载时钟主屏幕 */
	vDisp_LoadScreen(SCREEN_ID_MAIN_CLOCK);

	/* 2. 初始化时钟与番茄钟 UI 状态 */
	vClockUi_Init();
	vClockUi_Enter();

	/* 3. 抓取一次快照用于首帧数据渲染 */
	vDisp_DataCaptureSnapshot(&t_snapshot);
	vClockUi_Update(&t_snapshot, true);

	lv_refr_now(NULL);

	/* 4. 进入页面若背光未开启，显式点亮背光 */
	if (bDisp_IsBacklightOn() == false)
		bDisp_Switch(ST_ON, false);
}

/***********************************************************************************************************************
 * 函数功能    : 退出时钟与番茄钟页面
 ************************************************************************************************************************/
static void v_page_clock_exit(void)
{
	vClockUi_Exit();
}

/***********************************************************************************************************************
 * 函数功能    : 时钟页面帧更新
 * 传入参数    : p_data: 快照数据指针, b_force: 强制刷新标志
 ************************************************************************************************************************/
static void v_page_clock_update(const DispDataSnapshot_T *p_data, bool b_force)
{
	vClockUi_Update(p_data, b_force);
}

/***********************************************************************************************************************
 * 函数功能    : 时钟页事件回调
 * 说明(备注)  : 短按切换时钟模式/番茄钟开始暂停，长按返回主页 Tile 1 (应用网格)
 * 传入参数    : e_event: 事件类型, ul_param: 事件参数
 * 返回值      : true: 已消费事件, false: 透传给框架
 ************************************************************************************************************************/
static bool b_page_clock_event(DispEvent_E e_event, uint32_t ul_param)
{
	(void)ul_param;

	if (e_event == DISP_EVT_KEY_SHORT)
	{
		/* 若当前在专注番茄钟视图，短按实体按键触发开始/暂停；若在时钟视图则切换到番茄钟 */
		if (eClockUi_GetCurView() == CLOCK_VIEW_POMODORO)
		{
			vClockUi_TogglePomodoro();
		}
		else
		{
			vClockUi_SwitchView(CLOCK_VIEW_POMODORO);
		}
		return true;
	}
	else if (e_event == DISP_EVT_KEY_LONG)
	{
		/* 长按实体按键弹栈回父页并带回结果 1 (主页应用网格); 空栈时退化为显式导航 */
		if (!bDisp_PagePop(1U))
			vDisp_RequestPageEx(PAGE_ID_WORK, 1U);
		return true;
	}

	return false;
}

#endif  /* boardDISPLAY_EN */
