/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-17     18197       the first version
 */
#ifndef APPLICATIONS_OUTPUT_SLOT_H_
#define APPLICATIONS_OUTPUT_SLOT_H_
#include <stdint.h>

#include "soft_iic.h"
#include <rtthread.h>
#include "global.h"

#define MAX_SLOT_NUM                8

typedef enum SlotID
{
    OUTPUT_SLOT1 = 0x00,
    OUTPUT_SLOT2,
    OUTPUT_SLOT3,
    OUTPUT_SLOT4,
    OUTPUT_SLOT5,
    OUTPUT_SLOT6,
    OUTPUT_SLOT7,
    OUTPUT_SLOT8,
}SlotID_e;



#define MAX_ERROR_TIME              20

typedef struct Output_Slot
{
    i2c_struct_t IIC;               // IIC 设置
    char        *ControlPin;        // 控制引脚

    uint16_t    Voltage;            // 电压数据
    uint16_t    Current;            // 电流数据

    rt_tick_t   RebootTimestamp;    // 重启时间戳
    uint16_t    FaultRebootTimes;    // 故障重启次数
    Slotstatus_e     SlotStatus;          // 输出槽状态
    uint8_t     FaultTimes;          // 通讯出错次数
}Output_Slot_t;


void slot_init(void);
rt_err_t slot_read(void);
void reset_slot_control(SlotID_e Slotx);
void set_slot_control(SlotID_e Slotx);

#endif /* APPLICATIONS_OUTPUT_SLOT_H_ */
