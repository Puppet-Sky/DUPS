/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-05-23     18197       the first version
 */
#include "global.h"

#define DBG_TAG "PowB"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

void ac_thread_entery(void *parameter)
{

}
uint8_t ACThreadStack[AB_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread ac_thread;
static int ac_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&ac_thread, "ACBoard", ac_thread_entery, RT_NULL, ACThreadStack,
            AB_THREAD_STACK_SIZE, AB_THREAD_PRIORITY, AB_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", ac_thread.name);
        rt_thread_startup(&ac_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(ac_thread_init);
