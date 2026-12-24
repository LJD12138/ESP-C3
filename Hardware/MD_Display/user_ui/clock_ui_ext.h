/***********************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display\user_ui
 * File    : clock_ui_ext.h
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : 时钟与番茄钟应用 UI 扩展控制逻辑头文件 (全屏大字号翻页时钟 + 专注环形番茄钟)
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 ************************************************************************************************************************/

#ifndef CLOCK_UI_EXT_H_
#define CLOCK_UI_EXT_H_

#ifdef __cplusplus
extern "C" {
#endif  /* __cplusplus */

//****************************************************Includes******************************************************************//
#include "main.h"

#if (boardDISPLAY_EN)
#include "MD_Display/md_display_data.h"
#include "lvgl.h"

//****************************************************Macros********************************************************************//

//****************************************************Types*********************************************************************//
/* 时钟与番茄钟子视图枚举 */
typedef enum
{
	CLOCK_VIEW_DIGITAL = 0,	/* 0: 全屏大字号数字翻页时钟 */
	CLOCK_VIEW_POMODORO,	/* 1: 专注环形番茄钟 */
	CLOCK_VIEW_MAX
}ClockView_E;

//****************************************************Globals*******************************************************************//

//****************************************************Extern********************************************************************//
lv_obj_t   *pClockUi_GetScreen(void);
void        vClockUi_Init(void);
void        vClockUi_Enter(void);
void        vClockUi_Exit(void);
void        vClockUi_Update(const DispDataSnapshot_T *p_data, bool b_force);
void        vClockUi_SwitchView(ClockView_E e_view);
ClockView_E eClockUi_GetCurView(void);
void        vClockUi_TogglePomodoro(void);
void        vClockUi_ResetPomodoro(void);
void        vClockUi_AdjustPomodoroDuration(int8_t s_delta_min);

#endif  /* boardDISPLAY_EN */

#ifdef __cplusplus
}
#endif  /* __cplusplus */

#endif  /* CLOCK_UI_EXT_H_ */
