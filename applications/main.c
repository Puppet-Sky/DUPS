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

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

int main(void)
{
    int count = 1;

    char *DeviceName[] = {"uart1", "uart2", "uart3"};

    rt_device_t Device[3] = {0};

    for(int i = 0; i < 3; i++)
    {
        Device[i] = rt_device_find(DeviceName[i]);

        if (Device[i] != RT_NULL && rt_device_open(Device[i], RT_DEVICE_OFLAG_RDWR) == RT_EOK)
        {
            LOG_D("%s init OK", DeviceName[i]);
        }
        else
        {
            if (Device[i] != RT_NULL){
                /* close old finsh device */
                rt_device_close(Device[i]);
            }
            LOG_E("Can not find device: %s\n", DeviceName[i]);
        }
    }

    while (count++)
    {
        LOG_D("Hello RT-Thread!");

        for(int i = 0; i < 3; i++)
        {
            rt_device_write(Device[i], 0, DeviceName[i], 6);
        }

        rt_thread_mdelay(1000);
    }

    return RT_EOK;
}
