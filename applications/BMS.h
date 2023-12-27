/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-11     18197       the first version
 */
#ifndef MODBUS_REGISTER_H_BMS_H_
#define MODBUS_REGISTER_H_BMS_H_

#include <rtthread.h>
#include "global.h"

/***************************** BMS 通讯设置 ***************************/
typedef enum{
    BOARD_POLL_DATA = 0x01,                 //主板查询数据命令
    BOARD_POLL_BMS_VERSION,                 //主板查询BMS软件版本
    BOARD_POLL_BMS_OTA,                     //BMS 升级指令
    BOARD_PUSH_BMS_OTA_SUCCESS,             //BMS 升级完成

}BMS_COMMUNICATION_CMD;                     //BMS 通讯命令


#pragma pack(1)
#define BATTERY_NUM            8                      //UPS电源电池节数为16


#define BMS_FRAME_HEAD         0xA55A           //引导符，小端在前
typedef struct BMSPackHeader
{
    uint16_t FrameHead;                     //两字节引导符

    uint8_t Command;                        //数据指令
    uint8_t Length;                         //数据体长度
}BMSPackHeader_t;


//查询 BMS软件版本号
typedef struct BMSPollVersion
{
    BMSPackHeader_t Head;
    uint16_t BMSCRC;
}BMSPollVersionPack_t;

typedef struct BMSVersionPack
{
    BMSPackHeader_t Head;
    uint16_t Version;           //软件版本号 100 -> 1.00
    uint16_t BMSCRC;
}BMSVersionPack_t;


typedef struct BMSSendDataPack
{
    uint16_t    bat_charge_current;
    uint16_t     bat_discharge_current;

}BMSSendDataPack_t;                   //发送指令数据体

typedef struct BMSSendPack
{
    BMSPackHeader_t Head;
    BMSSendDataPack_t Data;
    uint16_t BMSCRC;
}BMSSendPack_t;                             //发送帧

typedef struct BMSRecievePack
{
    BMSPackHeader_t Head;
    BMS_Data_t Data;
    uint16_t BMSCRC;
}BMSRecievePack_t;                             //发送帧
#pragma pack()

//电池异常状态标志
#define BAT_CHARGE_ALARM_BIT                    (1 << 0)  // 充电过流报警
#define BAT_OPEN_CIRCUIT_ALARM_BIT              (1 << 1)  // 采集线开路报警
#define BAT_OVERCHARGE_ALARM_BIT                (1 << 2)  // 过充保护报警
#define BAT_OVERDISCHARGE_ALARM_BIT             (1 << 3)  // 电池过放报警
#define BAT_OVERTEMP_ALARM_BIT                  (1 << 4)  // 过温报警
#define BAT_OVERCHARGE_FAIL_BIT                 (1 << 5)  // 过充保护失效
#define BAT_OVERDISCHARGE_FAIL_BIT              (1 << 6)  // 过放保护失效
#define BAT_LOWTEMP_ALARM_BIT                   (1 << 7)  // 低温报警
#define BAT_OVERDISCHARGE_CURRENT_ALARM_BIT     (1 << 8)  // 放电过流报警
#define BAT_BATTERY_CHARGING_STATUS_BIT         (1 << 9)  // 电池充电状态

#define IS_BAT_CHARGE_ALARM_SET(value)               (((value) & BAT_CHARGE_ALARM_BIT) != 0)
#define IS_BAT_OPEN_CIRCUIT_ALARM_SET(value)         (((value) & BAT_OPEN_CIRCUIT_ALARM_BIT) != 0)
#define IS_BAT_OVERCHARGE_ALARM_SET(value)           (((value) & BAT_OVERCHARGE_ALARM_BIT) != 0)
#define IS_BAT_OVERDISCHARGE_ALARM_SET(value)        (((value) & BAT_OVERDISCHARGE_ALARM_BIT) != 0)
#define IS_BAT_OVERTEMP_ALARM_SET(value)             (((value) & BAT_OVERTEMP_ALARM_BIT) != 0)
#define IS_BAT_OVERCHARGE_FAIL_SET(value)            (((value) & BAT_OVERCHARGE_FAIL_BIT) != 0)
#define IS_BAT_OVERDISCHARGE_FAIL_SET(value)         (((value) & BAT_OVERDISCHARGE_FAIL_BIT) != 0)
#define IS_BAT_CHARGING(value)                       (((value) & BAT_CHARGE_STATUS_BIT) == 0)
#define IS_BAT_LOWTEMP_ALARM_SET(value)              (((value) & BAT_LOWTEMP_ALARM_BIT) != 0)
#define IS_BAT_OVERDISCHARGE_CURRENT_ALARM_BIT(value)              (((value) & BAT_OVERDISCHARGE_CURRENT_ALARM_BIT) != 0)
#define IS_BAT_BATTERY_CHARGING_STATUS_BIT(value)    (((value) & BAT_BATTERY_CHARGING_STATUS_BIT) != 0)

void update_bms_send_data_from_control(uint16_t charge_current, uint16_t discharge_current);

#endif /* MODBUS_REGISTER_H_BMS_H_ */
