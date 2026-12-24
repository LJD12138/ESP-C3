/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display
 * File    : md_display_page_init.c
 * Date    : 2026-10-10
 * Author  : LJD(291483914@qq.com)
 * Desc    : UniDisplay 初始化页面 - 系统上电初始化态息屏与环境准备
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
#include "Sys/sys_task.h"

#include "app_info.h"

//****************************************************Function Declaration******************************************************//
static void v_page_init_enter(void);
static void v_page_init_exit(void);
static void v_page_init_update(const DispDataSnapshot_T *p_data, bool b_force);
static bool b_page_init_event(DispEvent_E e_event, uint32_t ul_param);

const DispPage_T G_tPageInit =
{
    .ePageId     = PAGE_ID_INIT,
    .vOnEnter    = v_page_init_enter,
    .vOnExit     = v_page_init_exit,
    .vOnUpdate   = v_page_init_update,
    .bOnEvent    = b_page_init_event,
    .usRefreshMs = 100,
};


/***********************************************************************************************************************
 * 函数功能    : 进入初始化页
 * 说明(备注)  : 清空显存、初始化屏幕驱动并熄灭背光
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_init_enter(void)
{
    /* 1. 初始化屏幕驱动 */
    vDisp_Init();

    /* 2. 标记系统显示任务已就绪 */
    tSysInfo.uInit.tFinish.bIF_DispTask = 1;

    /* 3. 保持息屏 */
    bDisp_Switch(ST_OFF, false);

    /* 显示任务初始化早于 SysTask 中 cApp_AppInfoInit 的 ENV 加载, 此处自行将 tDISP 读入RAM镜像,
    * 否则 tDISP 始终为BSS零值, 亮度/息屏参数断电后丢失 (未初始化设备返回UNINIT, 由下方范围检查回退默认值) */
   (void)cApp_GetMemParam(tDispMemParamStr);
}

/***********************************************************************************************************************
 * 函数功能    : 退出初始化页
 * 说明(备注)  : 离开初始化阶段进入启动动画
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_init_exit(void)
{
   
}

/***********************************************************************************************************************
 * 函数功能    : 初始化页帧刷新
 * 说明(备注)  : 保持息屏状态
 * 传入参数    : p_data: 数据快照, b_force: 强制刷新标志
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_page_init_update(const DispDataSnapshot_T *p_data, bool b_force)
{
    (void)p_data;
    (void)b_force;

    /* 保持息屏，等待系统状态机流转后由引擎沿触发切页 */
}

/***********************************************************************************************************************
 * 函数功能    : 初始化页事件回调 (透传框架默认处理)
 * 说明(备注)  : 无需新增事件处理
 * 传入参数    : e_event: 事件类型, ul_param: 事件参数
 * 输出参数    : 无
 * 返回值      : false (事件透传给框架)
 ************************************************************************************************************************/
static bool b_page_init_event(DispEvent_E e_event, uint32_t ul_param)
{
    (void)e_event;
    (void)ul_param;
    return false;
}

#endif  /* boardDISPLAY_EN */
