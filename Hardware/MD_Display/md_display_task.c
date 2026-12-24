/*******************************************************************************************************************************
 * Project : ESP-C3
 * Module  : ESP-C3\Hardware\MD_Display
 * File    : md_display_task.c
 * Date    : 2026-10-10
 * Author  : LJD(291483914@qq.com)
 * Desc    : UniDisplay 显示任务外壳实现 - 调度引擎驱动/页面注册/兼容控制
 * -------------------------------------------------------
 * todo    :
 * 1. none
 * -------------------------------------------------------
 * Copyright (c) 2026 -inc
 *******************************************************************************************************************************/

//****************************************************Includes******************************************************************//
#include "MD_Display/md_display_task.h"

#if (boardDISPLAY_EN)
#include "MD_Display/md_display_iface.h"
#include "MD_Display/md_display_api.h"
#include "MD_Display/md_display_data.h"

#include "uni_disp_port.h"
#include "app_info.h"

#if (boardBUZ_EN)
#include "Buz/buz_task.h"
#endif  /* boardBUZ_EN */


//****************************************************Task Declaration**********************************************************//
#if (boardUSE_OS)
#define			dispTASK_PRIO							4U		/* 任务优先级 */
#define			dispTASK_STK_SIZE						(1024U * 8U)	/* 任务堆栈大小 (字节, 容纳 LVGL 9 + EEZ 深层组件渲染) */
TaskHandle_t    tDispTaskHandler = NULL;
void            vDisp_Task(void *pvParameters);
#endif  /* boardUSE_OS */

//****************************************************Parameter Initialization**************************************************//
/* 项目操作集: 框架唯一项目耦合点 (未赋值项使用框架默认行为) */
static const DispOps_T tDispOps =
{
	.pGetSnapshot           = pDisp_DataSnapshot,
	.ucGetDevState          = ucDisp_DataGetDevState,
	.eMapDevStateToScene    = eDisp_MapDevStateToScene,
	.pGetSceneSteps         = pDisp_GetSceneSteps,
	.ucSceneEntryStep       = ucDisp_SceneEntryStep,
	.bAutoOffArmed          = bDisp_DataAutoOffArmed,
	.vFlush                 = vDisp_PortUiRefresh,
	.vPostSwitchAudit       = vDisp_PortMemAudit,
	.vBacklight             = vDisp_PortSetBacklight,
	.bDisplayActive         = NULL,							/* TFT: 跟随背光状态 */
	#if (boardUSE_OS)
	.ulGetTickMs            = ulDisp_PortGetTickMs,
	#else
	.ulGetTickMs            = NULL,							/* 裸机无时基: 按帧周期累计驻留 */
	#endif  /* boardUSE_OS */
	.vEnterCritical         = vDisp_PortEnterCritical,
	.vExitCritical          = vDisp_PortExitCritical,
	.usDefaultFramePeriodMs = boardDISP_REFRESH_TIME,		/* 页面未声明周期/空页回退值 */
	.bOverlayActive         = bDisp_PortIsOverlayActive,
	.eOverlayPage           = eDisp_PortGetOverlayPage,
	.usGetAutoOffTime       = usDisp_PortGetAutoOffTime,
	#if (boardUSE_OS)
	.vWakeTask              = vDisp_PortWakeTask,
	#else
	.vWakeTask              = NULL,
	#endif  /* boardUSE_OS */
	.vBeepOnLightOn         = vDisp_PortBeepOnLightOn,
};

/* 页面静态注册表 (新增页面只改这里) */
static const DispPage_T *const S_apDispPages[] =
{
	&G_tPageInit,
	&G_tPageBoot,
	&G_tPageWork,
	&G_tPageFault,
	&G_tPageClosing,
	&G_tPageShutDown,
	&G_tPageWeather,
	&G_tPageSettings,
	&G_tPageClock,

	#if (boardUPDATE)
	&G_tPageUpdate,
	#endif  /* boardUPDATE */

	#if (boardENG_MODE_EN)
	&G_tPageEng,
	#endif  /* boardENG_MODE_EN */
};

#if (boardENG_MODE_EN)
/* 显示记忆参数步进配置表 */
typedef struct
{
	void				*pParam;
	int32_t				lMin;
	int32_t				lMax;
	uint8_t				ucType;				/* 0: uint16_t, 1: int8_t, 2: uint8_t */
}DispParamStep_T;

static const DispParamStep_T s_tDispParamTable[] =
{
	{(void *)&tAppMemParam.tDISP.ucHighLightValue, 0x88, 0x8F, 2}, /* item 0: 高亮值 */
	{(void *)&tAppMemParam.tDISP.ucLowLightValue,  0x88, 0x8F, 2}, /* item 1: 低亮值 */
	{(void *)&tAppMemParam.tDISP.usAutoOffTime,       0, 3600, 0}, /* item 2: 息屏时间 */
};
#endif  /* boardENG_MODE_EN */


//****************************************************Function Declaration******************************************************//
static bool b_task_param_init(void);

/***********************************************************************************************************************
 * 函数功能    : Disp 显示任务初始化
 * 说明(备注)  : 
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : 1: 成功, -1: 页面注册失败, -2: 任务创建失败
 ************************************************************************************************************************/
s8 cDisp_TaskInit(void)
{
    /* 1. 初始化 UniDisplay 调度核心 (注册项目操作集) */
    vDisp_CoreInit(&tDispOps);

    /* 2. 初始化显示接口引脚与时钟 */
    vDisp_IfaceInit();

    /* 3. 注册业务页面 */
    if (!b_task_param_init())
        return -1;

    #if (boardUSE_OS)
    if (xTaskCreate((TaskFunction_t )vDisp_Task,
                    (const char*    )"DispTask",
                    (uint16_t       )dispTASK_STK_SIZE,
                    (void*          )NULL,
                    (UBaseType_t    )dispTASK_PRIO,
                    (TaskHandle_t*  )&tDispTaskHandler) != pdPASS)
    {
        tDispTaskHandler = NULL;
        return -2;
    }

    /* 绑定唤醒钩子 (供 bDisp_PostEvent / bDisp_Switch 即时唤醒任务) */
    vDisp_PortSetTaskHandle(tDispTaskHandler);
    #endif  /* boardUSE_OS */

    return 1;
}

/***********************************************************************************************************************
 * 函数功能    : 任务参数与页面注册
 * 说明(备注)  : 静态注册显示页面
 * 传入参数    : 无
 * 输出参数    : 无
 * 返回值      : true: 成功
 ************************************************************************************************************************/
static bool b_task_param_init(void)
{
    /* 页面表批量注册 (项目件) */
    vDisp_PageRegisterAll(S_apDispPages, (uint8_t)mainARRAY_SIZE(S_apDispPages));
    return true;
}

/***********************************************************************************************************************
 * 函数功能    : Disp 显示任务主体
 * 说明(备注)  : 统一等待原语 (通知+超时): 亮屏按当前页帧周期做耗时补偿等待(扣除本次渲染已耗时, 保证
 *               实际帧周期贴近页面声明值), 息屏 2 秒低频挂起; 事件入队/背光点亮均触发任务通知提前唤醒
 * 传入参数    : pvParameters: 任务入参
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vDisp_Task(void *pvParameters)
{
    (void)pvParameters;

    #if (boardUSE_OS)
    TickType_t x_start;
    TickType_t x_period;
    TickType_t x_elapsed;
    uint16_t   us_frame_ms;

    for (;;)
    #endif  /* boardUSE_OS */
    {
        #if (boardUSE_OS)
        x_start = xTaskGetTickCount();

        /* 执行 UniDisplay 轮询引擎 (快照抓取 -> 状态路由 -> 事件分发 -> 切页 -> 适配器渲染);
         * 返回值 = 建议下次轮询间隔 ms (当前页帧周期), 直接用作帧节拍 */
        us_frame_ms = usDisp_EnginePoll();
        #else
        (void)usDisp_EnginePoll();
        #endif  /* boardUSE_OS */

        #if (boardUSE_OS)
        if (bDisp_IsDisplayActive() == false)
        {
            /* 显示关闭: 2 秒低频心跳挂起, CPU 占用 0% */
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2000));
        }
        else
        {
            /* 亮屏: 帧周期 - 已耗渲染时间 = 剩余等待时间 (已超时则立刻进入下一帧);
             * 帧内按 dispINDEV_POLL_PERIOD_MS 节拍插入触摸快泵, 缩短输入采样延迟 */
            x_period = pdMS_TO_TICKS(us_frame_ms);

            for (;;)
            {
                /* 帧时间到: 进入下一轮 EnginePoll */
                x_elapsed = xTaskGetTickCount() - x_start;
                if (x_elapsed >= x_period)
                    break;                              

                TickType_t x_wait = x_period - x_elapsed;
                if (x_wait > pdMS_TO_TICKS(dispINDEV_POLL_PERIOD_MS))
                    x_wait = pdMS_TO_TICKS(dispINDEV_POLL_PERIOD_MS);

                /* 事件/亮屏通知: 立即进引擎处理 */
                if (ulTaskNotifyTake(pdTRUE, x_wait) > 0U)
                    break;                              

                /* 快泵: 触摸采样 + LVGL 定时器 */
                if ((xTaskGetTickCount() - x_start) < x_period)
                    vDisp_UiPump();
            }
        }
        #endif  /* boardUSE_OS */
    }
}

/***********************************************************************************************************************
 * 函数功能    : 初始化显示记忆参数
 * 说明(备注)  : 写入显示模块默认亮度和自动息屏时间
 * 传入参数    : p_disp_mem: 显示记忆参数结构体指针
 * 输出参数    : p_disp_mem: 回填高亮亮度、低亮亮度与自动息屏时间
 * 返回值      : true: 成功
 ************************************************************************************************************************/
bool bDisp_MemParamInit(DispMemParam_T* p_disp_mem)
{
    if (p_disp_mem == NULL)
        return false;

    p_disp_mem->ucHighLightValue = 75;  /* 默认 75% 亮度 */
    p_disp_mem->ucLowLightValue  = 25;  /* 默认 25% 亮度 */
    p_disp_mem->usAutoOffTime    = boardDISP_OFF_TIME;
    return true;
}

/***********************************************************************************************************************
 * 函数功能    : 设置显示记忆参数 (表驱动版)
 * 说明(备注)  : 支持 uint8 与 uint16 类型，自动进行安全上下限防越界检查 (参考 sys_task.c:1070)
 * 传入参数    : item: 参数索引, add: true-增加, false-减少
 * 输出参数    : 无
 * 返回值      : void
 ***********************************************************************************************************************/
#if (boardENG_MODE_EN)
void vDisp_MemParamSet(u8 item, bool add)
{
	if ((item >= mainARRAY_SIZE(s_tDispParamTable)) || (s_tDispParamTable[item].pParam == NULL))
		return;

	const DispParamStep_T *p = &s_tDispParamTable[item];
	if (p->ucType == 2)
	{
		uint8_t *p_val = (uint8_t *)p->pParam;
		if (add && (*p_val < (uint8_t)p->lMax))
			(*p_val)++;
		else if (!add && (*p_val > (uint8_t)p->lMin))
			(*p_val)--;
	}
	else if (p->ucType == 1)
	{
		int8_t *p_val = (int8_t *)p->pParam;
		if (add && (*p_val < (int8_t)p->lMax))
			(*p_val)++;
		else if (!add && (*p_val > (int8_t)p->lMin))
			(*p_val)--;
	}
	else
	{
		uint16_t *p_val = (uint16_t *)p->pParam;
		if (add && (*p_val < (uint16_t)p->lMax))
			(*p_val)++;
		else if (!add && (*p_val > (uint16_t)p->lMin))
			(*p_val)--;
	}
}
#endif  /* boardENG_MODE_EN */

#if (boardLOW_POWER)
/***********************************************************************************************************************
 * 函数功能    : 选择显示供电通路
 * 说明(备注)  : 根据外部输入电源状态控制显示屏电池供电开关
 * 传入参数    : none
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
static void v_dis_power_select(void)
{
    if (bDisp_IsBacklightOn())
    {
        if (tAdcSamp.usSysInVolt >= boardBMS_MIN_VOLT)
            Disp_EN_OFF();
        else
            Disp_EN_ON();
    }
    else
        Disp_EN_OFF();
}

/***********************************************************************************************************************
 * 函数功能    : 进入显示低功耗
 * 说明(备注)  : 挂起显示任务以降低低功耗模式下的运行消耗
 * 传入参数    : none
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vLcd_EnterLowPower(void)
{
    #if (boardUSE_OS)
    if (tDispTaskHandler != NULL)
        vTaskSuspend(tDispTaskHandler);
    #endif  /* boardUSE_OS */
}

/***********************************************************************************************************************
 * 函数功能    : 退出显示低功耗
 * 说明(备注)  : 恢复显示任务运行
 * 传入参数    : none
 * 输出参数    : 无
 * 返回值      : 无
 ************************************************************************************************************************/
void vLcd_ExitLowPower(void)
{
    #if (boardUSE_OS)
    if (tDispTaskHandler != NULL)
        vTaskResume(tDispTaskHandler);
    #endif  /* boardUSE_OS */
}
#endif  /* boardLOW_POWER */

#endif  /* boardDISPLAY_EN */
