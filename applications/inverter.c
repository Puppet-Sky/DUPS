/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-06-13     18197       the first version
 */

#define DBG_TAG "Inver"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include "global.h"
#include "drv_wk2124.h"
#include "stdlib.h"


#define INVERTER_EVENTS        (VIRTUAL_SERIAL1_RECIEVE_EVENT | INVERTER_SEND_QUARRY_EVENT)
uint8_t InverterProcessBuff[INVERTER_PROCESS_BUFF_SIZE] = {0};

#pragma pack(1)
typedef struct
{
    uint16_t ACOutputVoltage;        // 逆变器输出交流电压
    uint16_t OutputLoad;             // 输出功率百分比
    uint16_t BatteryVoltage;         // 输入电池电压
    uint16_t Temperature;            // 温度
    uint16_t OutputFrequency;        // 输出频率
}InverterData_t;
#pragma pack()


rt_err_t analyse_inverter_pack(void *PackBuff, uint16_t PackSize, InverterData_t *Data)
{
    int OutVolatge, OutLoad, BVoltage_int, BVoltage_f, Capcity, Temp_int, Temp_f, inputVoltage, Frequency_int, Frequency_f;
    char *Buff = (char *)PackBuff;
    char TempBuff[10] = {0};
    if(PackBuff == RT_NULL)
        return RT_ERROR;

    if(Buff[0] == '(' && Buff[4] == ' ')
    {
        rt_memset(TempBuff, 0, sizeof(TempBuff));
        rt_memcpy(TempBuff, Buff + 1, 3);
        OutVolatge = atoi(TempBuff);
    }

    if(Buff[8] == ' ' && Buff[11] == '.' && Buff[13] == ' ')
    {
        rt_memset(TempBuff, 0, sizeof(TempBuff));
        rt_memcpy(TempBuff, Buff + 9, 4);
        TempBuff[2] = 0;
        BVoltage_int = atoi(TempBuff)*10 + atoi(TempBuff + 3);
    }

    if(Buff[17] == ' ' && Buff[20] == '.' && Buff[22] == ' ')
    {
        rt_memset(TempBuff, 0, sizeof(TempBuff));
        rt_memcpy(TempBuff, Buff + 18, 4);
        TempBuff[2] = 0;
        Temp_int = atoi(TempBuff)*10 + atoi(TempBuff + 3);
    }

    if(Buff[26] == ' ' && Buff[29] == '.' && Buff[31] == ' ')
    {
        rt_memset(TempBuff, 0, sizeof(TempBuff));
        rt_memcpy(TempBuff, Buff + 27, 4);
        TempBuff[2] = 0;
        Frequency_int = atoi(TempBuff)*10 + atoi(TempBuff + 3);
    }

    Data->ACOutputVoltage = OutVolatge;
    Data->BatteryVoltage = BVoltage_int;
    Data->OutputFrequency = Frequency_int;
    Data->Temperature = Temp_int;

    LOG_D("ACOutputVoltage      : %d", Data->ACOutputVoltage);
    LOG_D("BatteryVoltage       : %d", Data->BatteryVoltage);
    LOG_D("OutputFrequency      : %d", Data->OutputFrequency);
    LOG_D("Temperature          : %d", Data->Temperature);


    return RT_EOK;
}


void _recv_and_analyse_packet(rt_uint32_t RecvEvents)
{
    for(int i = 0; i < 4; i++)
    {
        // 查询各个串口消息情况
        if(RecvEvents & (0x0001 << i))
        {
            uint16_t RecvLen;
            rt_err_t Result;
            InverterData_t RecvData;
            RecvLen = wk2124_recv_packet(i, InverterProcessBuff, INVERTER_PROCESS_BUFF_SIZE, 60, 100);

            // 数据校验
            if(RecvLen > 0)
            {
                rt_kprintf("Channel[%d]", i);
                mem_printfx(" recv data: ", InverterProcessBuff, RecvLen);
            }
            else
            {
                LOG_D("Channel[%d] don't recv response", i);
            }

            Result = analyse_inverter_pack(InverterProcessBuff, RecvLen, &RecvData);

            if(Result != RT_EOK)
                return;

            // 更新数据到数据中心
            Inverter_Data_t *InData = &get_data_center_info()->InverterData;

            InData->BatteryVoltage = RecvData.BatteryVoltage;
            InData->Frequency = RecvData.OutputFrequency;
            InData->OutputVoltage = RecvData.ACOutputVoltage;
//            InData->PerserveData = RecvData.PerserveData;
            InData->Power = RecvData.OutputLoad;
            InData->Temperature = RecvData.Temperature;

            LOG_D("BatteryVoltage:    %d", InData->BatteryVoltage);
            LOG_D("Frequency:    %d", InData->Frequency);
            LOG_D("OutputVoltage:    %d", InData->OutputVoltage);
            LOG_D("PerserveData:    %d", InData->PerserveData);
            LOG_D("Power:    %d", InData->Power);
            LOG_D("Temperature:    %d", InData->Temperature);

            rt_event_t SendEvent = get_synch_data_event();
            rt_event_send(SendEvent, SYNCH_INVERTER_EVENT);
        }
    }

}

void init_inverter(void)
{
    // 初始化串口扩展芯片
    wk2124_init();

    // 初始化data center
}

void _send_inverter_quarry_pack()
{
    uint8_t Pack[] = {'Q', '\r'};

    wk2124_send_packet(WK2124_SERIAL_PORT_1, Pack, 2, 100);
}

void _periodic_query_timeout(void *parameter)
{
    rt_event_t SendEvent = get_virtual_serial_event();

    rt_event_send(SendEvent, INVERTER_SEND_QUARRY_EVENT);
}
struct rt_timer PeriodicTimer;
void inverter_thread_entry(void *parameter)
{
    rt_event_t RecvEvent = get_virtual_serial_event();

    init_inverter();

    LOG_D("inverter thread running");
    rt_timer_init(&PeriodicTimer, "Inver", _periodic_query_timeout, RT_NULL, 2000, RT_TIMER_FLAG_SOFT_TIMER | RT_TIMER_FLAG_PERIODIC);
    rt_timer_start(&PeriodicTimer);
    while(1)
    {
        rt_uint32_t RecEvents = 0;

        if(rt_event_recv(RecvEvent, INVERTER_EVENTS, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, 1000, &RecEvents) == RT_EOK)
        {
            // 读取WK2124串口数据包
            if(RecEvents & VIRTUAL_SERIAL1_RECIEVE_EVENT)
            {
                _recv_and_analyse_packet(RecEvents);
            }

            if(RecEvents & INVERTER_SEND_QUARRY_EVENT)
            {
                _send_inverter_quarry_pack();
            }
        }
    }
}


uint8_t InverterThreadStack[INVERTER_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread inverter_thread;
static int inverter_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&inverter_thread, "Inverter", inverter_thread_entry, RT_NULL, InverterThreadStack,
            INVERTER_THREAD_STACK_SIZE, INVERTER_THREAD_PRIORITY, INVERTER_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", inverter_thread.name);
        rt_thread_startup(&inverter_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(inverter_thread_init);










