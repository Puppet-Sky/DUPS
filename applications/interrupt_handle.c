/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-16     18197       the first version
 */
#include "global.h"
#include "board.h"
#include "drv_pin.h"
#include <rtthread.h>

void EXTI0_IRQHandler(void)
{
    rt_event_t ReEvent = get_interrupt_event();

    rt_interrupt_enter();

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(IR_K1)->pin) != 0x00u)
    {
        rt_event_send(ReEvent, INTERRUPT_IR_K1_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(IR_K1)->pin);
    }

    rt_interrupt_leave();
}

void EXTI1_IRQHandler(void)
{
    rt_event_t ReEvent = get_interrupt_event();

    rt_interrupt_enter();

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(IR_K2)->pin) != 0x00u)
    {
        rt_event_send(ReEvent, INTERRUPT_IR_K2_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(IR_K2)->pin);
    }

    rt_interrupt_leave();
}

void EXTI2_IRQHandler(void)
{
    rt_event_t ReEvent = get_interrupt_event();

    rt_interrupt_enter();

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(IR_K3)->pin) != 0x00u)
    {
        rt_event_send(ReEvent, INTERRUPT_IR_K3_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(IR_K3)->pin);
    }

    rt_interrupt_leave();
}

void EXTI3_IRQHandler(void)
{
    rt_event_t ReEvent = get_interrupt_event();

    rt_interrupt_enter();

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(IR_K4)->pin) != 0x00u)
    {
        rt_event_send(ReEvent, INTERRUPT_IR_K4_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(IR_K4)->pin);
    }

    rt_interrupt_leave();
}

void EXTI4_IRQHandler(void)
{
    rt_event_t ReEvent = get_interrupt_event();

    rt_interrupt_enter();

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(IR_K5)->pin) != 0x00u)
    {
        rt_event_send(ReEvent, INTERRUPT_IR_K5_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(IR_K5)->pin);
    }

    rt_interrupt_leave();
}

void EXTI9_5_IRQHandler(void)
{
    rt_event_t ReEvent = get_interrupt_event();

    rt_interrupt_enter();

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(DSG_P_IN)->pin) != 0x00u)
    {
        rt_event_send(ReEvent, INTERRUPT_DSG_PROTECT_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(DSG_P_IN)->pin);
    }

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(CHG_P_IN)->pin) != 0x00u)
    {
        rt_event_send(ReEvent, INTERRUPT_CHG_PROTECT_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(CHG_P_IN)->pin);
    }

    rt_interrupt_leave();
}

void EXTI15_10_IRQHandler(void)
{
    rt_event_t ReEvent = get_interrupt_event();

    rt_interrupt_enter();

    if(__HAL_GPIO_EXTI_GET_IT(get_pin_from_name(AC_IN)->pin) != 0x00u)
    {
        if(gpio_read_input(AC_IN) == GPIO_PIN_SET)
            rt_event_send(ReEvent, INTERRUPT_AC_INPUT_EVENT);
        else
            rt_event_send(ReEvent, INTERRUPT_AC_CLOSE_EVENT);
        __HAL_GPIO_EXTI_CLEAR_IT(get_pin_from_name(AC_IN)->pin);
    }

    rt_interrupt_leave();
}
