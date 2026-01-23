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
#include "power_board.h"



#define INVERTER_EVENTS        (VIRTUAL_SERIAL1_RECIEVE_EVENT)
uint8_t InverterProcessBuff[INVERTER_PROCESS_BUFF_SIZE] = {0};

#pragma pack(1)
typedef struct
{
    uint16_t    BatteryVoltage;         // 逆变器输入电压
    uint8_t     Frequency;
    uint8_t     Temperature;            // 温度
    uint16_t     Power;                  // 功率
    uint8_t     OutputVoltage;          // 输出电压
    uint8_t     PerserveData;           // 保护数据按位确定
}InverterData_t;

typedef struct
{
//    uint8_t     Head1;                  // 帧头1
    uint16_t    Head;                   // 帧头
    InverterData_t  Data;               // 数据
    uint8_t     PackCRC;                // 帧校验
}InverterPack_t;
#pragma pack()


rt_err_t analyse_inverter_pack(void *PackBuff, uint16_t PackSize, InverterData_t *Data)
{
    if(PackBuff == RT_NULL)
        return RT_ERROR;

    InverterPack_t *Pack = (InverterPack_t *)PackBuff;
    uint8_t CalcCRC = 0;

    // 计算CRC
    for(int i = 0; i < (sizeof(InverterPack_t) - 1); i++)
        CalcCRC += *((uint8_t *)PackBuff + i);

    if(CalcCRC != Pack->PackCRC)
    {
        LOG_E("Calc CRC not equal to Recv CRC, CalcCRC：%d, Recv CRC: %d", CalcCRC, Pack->PackCRC);
        return RT_ERROR;
    }

    *Data = Pack->Data;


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
            RecvLen = wk2124_recv_packet(i, InverterProcessBuff, INVERTER_PROCESS_BUFF_SIZE, sizeof(InverterPack_t), 100);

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

            // InData->BatteryVoltage = BSWAP_16(RecvData.BatteryVoltage);
            // InData->Frequency = RecvData.Frequency;
            // InData->OutputVoltage = RecvData.OutputVoltage;
            // InData->PerserveData = RecvData.PerserveData;
            // InData->Power = BSWAP_16(RecvData.Power);
            InData->Temperature = RecvData.Temperature;

//            if(InData->PerserveData & (0x01 << 2))
//                power_board_alarm_state_update(ALARM_AC_SHORT_CIRCUIT, ALARM_SET);

//            LOG_D("BatteryVoltage:    %d", InData->BatteryVoltage);
//            LOG_D("Frequency:    %d", InData->Frequency);
//            LOG_D("OutputVoltage:    %d", InData->OutputVoltage);
//            LOG_D("PerserveData:    %d", InData->PerserveData);
//            LOG_D("Power:    %d", InData->Power);
//            LOG_D("Temperature:    %d", InData->Temperature);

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

struct rt_timer InverterTimer;

void inverter_comm_timeout(void *parameter)
{
    // 更新数据到数据中心
    rt_event_t SynchEvent = get_synch_data_event();
    Inverter_Data_t *InData = &get_data_center_info()->InverterData;

    // InData->BatteryVoltage = 0;
    // InData->Frequency = 0;
    // InData->OutputVoltage = 0;
    // InData->PerserveData = 0;
    // InData->Power = 0;
    InData->Temperature = 0;

    rt_event_send(SynchEvent, SYNCH_INVERTER_EVENT);
}


void inverter_thread_entry(void *parameter)
{
    rt_event_t RecvEvent = get_virtual_serial_event();

    init_inverter();

    rt_timer_init(&InverterTimer, "invertT", inverter_comm_timeout, RT_NULL, 5000, RT_TIMER_FLAG_ONE_SHOT | RT_TIMER_FLAG_SOFT_TIMER);

    LOG_D("inverter thread running");

    while(1)
    {
        rt_uint32_t RecEvents = 0;

        if(rt_event_recv(RecvEvent, INVERTER_EVENTS, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, 1000, &RecEvents) == RT_EOK)
        {
            // 读取WK2124串口数据包
            if(RecEvents & VIRTUAL_SERIAL1_RECIEVE_EVENT)
            {
                _recv_and_analyse_packet(RecEvents);
                rt_timer_start(&InverterTimer);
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










