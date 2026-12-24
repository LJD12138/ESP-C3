/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display
 * File    : md_display_page_weather.c
 * Date    : 2026-10-19
 * Author  : LJD(291483914@qq.com)
 * Desc    : UniDisplay 天气全景应用页面 (TFT+LVGL) - 调度 EEZ Main_Weather 界面与全景预报渲染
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
#include "user_ui/weather_ui_ext.h"

#include "lvgl.h"
#include "esp_log.h"
#include "eez_ui/screens.h"

//****************************************************Parameter Initialization**************************************************//

//****************************************************Function Declaration******************************************************//
static void prv_vOnBtnBackClicked(lv_event_t *e);
static void prv_vOnTileviewScroll(lv_event_t *e);
static void v_page_weather_enter(void);
static void v_page_weather_exit(void);
static void v_page_weather_update(const DispDataSnapshot_T *p_data, bool b_force);
static bool b_page_weather_event(DispEvent_E e_event, uint32_t ul_param);

const DispPage_T G_tPageWeather =
{
	.ePageId     = PAGE_ID_APP_WEATHER,
	.vOnEnter    = v_page_weather_enter,
	.vOnExit     = v_page_weather_exit,
	.vOnUpdate   = v_page_weather_update,
	.bOnEvent    = b_page_weather_event,
	.usRefreshMs = 33,      /* 30FPS，与框架下限 dispFRAME_PERIOD_MIN_MS 对齐 */
};

/***********************************************************************************************************************
 * 函数功能    : 顶栏返回按钮点击事件处理
 * 说明(备注)  : 记忆切回主页 Tile 1 (应用网格)，并请求切回主工作页
 * 传入参数    : e: 事件对象指针
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void prv_vOnBtnBackClicked(lv_event_t *e)
{
	(void)e;

	/* 页内钻取返回: 弹栈回父页并带回结果 1 (主页应用网格); 空栈时退化为显式导航 */
	if (!bDisp_PagePop(1U))
		vDisp_RequestPageEx(PAGE_ID_WORK, 1U);
}

/***********************************************************************************************************************
 * 函数功能    : 天气 Tileview 滚动事件处理
 * 说明(备注)  : 视口滑动过程中实时同步底部指示点
 * 传入参数    : e: 事件对象指针
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void prv_vOnTileviewScroll(lv_event_t *e)
{
	(void)e;
	vWeatherUi_UpdatePageDots();
}

/***********************************************************************************************************************
 * 函数功能    : 进入天气页面
 * 说明(备注)  : 加载天气主界面，初始化扩展 UI，绑定事件并启动序列帧动效
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_weather_enter(void)
{
	DispDataSnapshot_T t_snapshot;

	/* 1. 确保当前活动屏幕为天气主屏幕 */
	if (lv_screen_active() != objects.main_weather)
		vDisp_LoadScreen(SCREEN_ID_MAIN_WEATHER);

	/* 2. 初始化天气状态机与动画帧索引 */
	vWeatherUi_Init();

	/* 3. 绑定顶栏返回按钮点击事件 (先移除以防重复添加) */
	if (objects.weather_nav_bar__btn_back != NULL)
	{
		lv_obj_add_flag(objects.weather_nav_bar__btn_back, LV_OBJ_FLAG_CLICKABLE);
		lv_obj_remove_event_cb(objects.weather_nav_bar__btn_back, prv_vOnBtnBackClicked);
		lv_obj_add_event_cb(objects.weather_nav_bar__btn_back, prv_vOnBtnBackClicked, LV_EVENT_CLICKED, NULL);
	}

	/* 4. 绑定 Tileview 滚动监听事件并重置对齐 Tile 0 */
	if (objects.weather_tileview != NULL)
	{
		lv_obj_remove_event_cb(objects.weather_tileview, prv_vOnTileviewScroll);
		lv_obj_add_event_cb(objects.weather_tileview, prv_vOnTileviewScroll, LV_EVENT_SCROLL, NULL);
		lv_obj_scroll_to_x(objects.weather_tileview, 0, LV_ANIM_OFF);
	}

	/* 5. 同步底部指示点初始状态 */
	vWeatherUi_UpdatePageDots();

	/* 6. 抓取一次快照用于首帧数据渲染与直驱更新 */
	vDisp_DataCaptureSnapshot(&t_snapshot);
	vWeatherUi_Update(&t_snapshot, true);

	/* 7. 启动天气动态动效 */
	vWeatherUi_AnimaEnter();

	lv_refr_now(NULL);

	/* 8. 进入工作页若背光未开启，显式点亮背光 */
	if (bDisp_IsBacklightOn() == false)
		bDisp_Switch(ST_ON, false);
}

/***********************************************************************************************************************
 * 函数功能    : 退出天气页面
 * 说明(备注)  : 停止天气动画，挂起序列帧切帧，防止退页后产生无效脏矩形重绘
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_weather_exit(void)
{
	/* 停止天气动画，防止退页后产生无效脏矩形重绘 */
	vWeatherUi_AnimaStop();
}

/***********************************************************************************************************************
 * 函数功能    : 天气页面帧更新
 * 说明(备注)  : 单时基推进天气序列帧动画，同步指示点并周期渲染气象快照
 * 传入参数    : p_data: 快照数据指针, b_force: 强制刷新标志
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_weather_update(const DispDataSnapshot_T *p_data, bool b_force)
{
	/* 1. 单时基推进序列帧动画 (滑动时自动挂起) */
	vWeatherUi_ManualTick();

	/* 2. 同步 Tileview 指示点 */
	vWeatherUi_UpdatePageDots();

	/* 3. 周期刷新天气业务快照数据 (驱动 Native 变量桥与 Tile 1 直驱) */
	vWeatherUi_Update(p_data, b_force);
}

/***********************************************************************************************************************
 * 函数功能    : 天气页事件回调
 * 说明(备注)  : 短按切换双 Tile，长按返回主页 2，其余透传框架
 * 传入参数    : e_event: 事件类型, ul_param: 事件参数
 * 输出参数    : 无
 * 返回值      : true: 已消费事件, false: 透传给框架
 ************************************************************************************************************************/
static bool b_page_weather_event(DispEvent_E e_event, uint32_t ul_param)
{
	(void)ul_param;

	if (e_event == DISP_EVT_KEY_SHORT)
	{
		/* 短按切换 Tile 0 (今日全景) 与 Tile 1 (趋势与预报) */
		uint8_t cur_tile = ucWeatherUi_GetTile();
		bWeatherUi_SetTile(cur_tile ^ 1U, true);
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
