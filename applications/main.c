/*
 * Copyright (c) 2006-2023, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-10-25     RT-Thread    first version
 */

#include <rtthread.h>
#include <stm32f1xx_hal.h>

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include "board.h"
#include "drv_pin.h"

#include "soft_iic.h"
#include "output_slot.h"
IWDG_HandleTypeDef hiwdg;
void IWDG_init(uint16_t TimeoutTick);

int main(void)
{
    extern void __init_control_board_gpio(void);
    rt_event_t WatchdogEvrnt = get_watchdog_event();
    rt_uint32_t RecvEvents= 0;

    rt_thread_delay(10);
    __init_control_board_gpio();
//    IWDG_init(3);

    while (1)
    {
        if(rt_event_recv(WatchdogEvrnt, WATCHDOG_ALL_EVENTS, RT_EVENT_FLAG_CLEAR | RT_EVENT_FLAG_AND, RT_WAITING_FOREVER, &RecvEvents) == RT_EOK)
        {
            HAL_IWDG_Refresh(&hiwdg);
            gpio_write_output_triggle(WDG);
        }
        rt_thread_mdelay(500);
    }

    return RT_EOK;
}

void IWDG_init(uint16_t TimeoutTick)
{
    uint16_t LoadTick = (TimeoutTick * 40000)/64;
    // 初始化独立看门狗
    hiwdg.Instance = IWDG;
    hiwdg.Init.Prescaler = IWDG_PRESCALER_64; // 设置分频值
    hiwdg.Init.Reload = LoadTick; // 设置重载值
    if (HAL_IWDG_Init(&hiwdg) != HAL_OK) {
      Error_Handler();
    }

//    __HAL_RCC_DBGMCU_CLK_ENABLE();  //打开时钟
    __HAL_DBGMCU_FREEZE_IWDG();   //调试模式下，冻结看门狗计数器时钟
//    __HAL_RCC_DBGMCU_CLK_DISABLE();   //关闭时钟
}
