/***********************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display\user_ui
 * File    : weather_ui_ext.h
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : 天气应用 UI 扩展控制逻辑头文件 (Tileview横滑/8态序列帧/动态徽章/微柱状图与预报直驱)
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 ************************************************************************************************************************/

#ifndef WEATHER_UI_EXT_H_
#define WEATHER_UI_EXT_H_

#ifdef __cplusplus
extern "C" {
#endif  /* __cplusplus */

//****************************************************Includes******************************************************************//
#include "main.h"

#if (boardDISPLAY_EN)
#include "MD_Display/md_display_data.h"

//****************************************************Macros********************************************************************//
#define			weatheruiTILE_COUNT						2		/* Tile 数量 (Tile 0: 今日核心, Tile 1: 趋势与预报) */
#define			weatheruiANIM_FRAME_MS					150		/* 天气动画每帧间隔 ms */
#define			weatheruiSWIPE_ANIM_MS					250		/* 逻辑切换动画时长 ms */

//****************************************************Types*********************************************************************//

//****************************************************Globals*******************************************************************//

//****************************************************Extern********************************************************************//
void     vWeatherUi_Init(void);
void     vWeatherUi_Update(const DispDataSnapshot_T *p_data, bool b_force);
void     vWeatherUi_AnimaEnter(void);
void     vWeatherUi_AnimaStop(void);
void     vWeatherUi_ManualTick(void);

bool     bWeatherUi_SetTile(uint8_t uc_idx, bool b_anim);
uint8_t  ucWeatherUi_GetTile(void);
void     vWeatherUi_UpdatePageDots(void);

#endif  /* boardDISPLAY_EN */

#ifdef __cplusplus
}
#endif  /* __cplusplus */

#endif  /* WEATHER_UI_EXT_H_ */
