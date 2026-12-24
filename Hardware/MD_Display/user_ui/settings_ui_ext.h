/***********************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display\user_ui
 * File    : settings_ui_ext.h
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : 系统设置与 WiFi 配网 UI 扩展控制逻辑头文件 (子视图栈/6槽位热点复用/密码输入与软键盘)
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 ************************************************************************************************************************/

#ifndef SETTINGS_UI_EXT_H_
#define SETTINGS_UI_EXT_H_

#ifdef __cplusplus
extern "C" {
#endif  /* __cplusplus */

//****************************************************Includes******************************************************************//
#include "main.h"

#if (boardDISPLAY_EN)
#include "MD_Display/md_display_data.h"

//****************************************************Macros********************************************************************//

//****************************************************Types*********************************************************************//
/* 设置中心子视图枚举 */
typedef enum
{
	SET_VIEW_HOME = 0,	/* 0: 2x2 设置主菜单 */
	SET_VIEW_WIFI_LIST,	/* 1: WiFi 扫描与选网列表 */
	SET_VIEW_WIFI_PWD,	/* 2: WiFi 密码软键盘输入 */
	SET_VIEW_DISPLAY,	/* 3: 显示与亮度设置 */
	SET_VIEW_TIME,		/* 4: 时间与地区设置 */
	SET_VIEW_ABOUT,		/* 5: 关于本机与系统信息 */
	SET_VIEW_MAX
}SettingsSubView_E;

//****************************************************Globals*******************************************************************//

//****************************************************Extern********************************************************************//
void              vSettingsUi_Init(void);
void              vSettingsUi_Update(const DispDataSnapshot_T *p_data, bool b_force);
void              vSettingsUi_Enter(void);
void              vSettingsUi_Exit(void);
void              vSettingsUi_SwitchSubView(SettingsSubView_E e_target);
SettingsSubView_E eSettingsUi_GetCurSubView(void);
bool              bSettingsUi_NavigateBack(void);

#endif  /* boardDISPLAY_EN */

#ifdef __cplusplus
}
#endif  /* __cplusplus */

#endif  /* SETTINGS_UI_EXT_H_ */
