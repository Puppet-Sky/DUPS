/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-05-21     18197       the first version
 */
#ifndef APPLICATIONS_COMMUNICATION_H_
#define APPLICATIONS_COMMUNICATION_H_
#include "global.h"

typedef enum{
    AC_COMMAND_VERSION = 0xA0,                   // DC板查询版本信息
    AC_COMMAND_POLL_DATA ,                 //周期查询数据命令
    AC_COMMAND_ISSUE_INSTRUCTION,                //BMS控制指令
}BMS_COMMUNICATION_CMD;                   //BMS 通讯命令

typedef enum
{
    COMM_NORMAL,
    COMM_DISCONNECT,
    COMM_HEAD_ERROR,
    COMM_CRC_ERROR
}COMM_Status_e;


#pragma pack(1)
#define COMM_FRAME_HEAD         0xA55A           //引导符，小端在前
typedef struct PackHeader
{
    uint16_t FrameHead;                     //两字节引导符
    uint8_t Command;                        //数据指令
    uint16_t Length;                         //数据体长度 除开数据帧外的长度
}PackHeader_t;

//查询 软件版本号, 查询周期数据
typedef struct
{
    PackHeader_t Head;
    uint16_t PackCRC;
}PollVersionPack_t, PollDataPack_t;

// AC板回复软件版本号
typedef struct VersionPack
{
    PackHeader_t Head;
    uint8_t  ACControlFlag;                         // 获取初始控制标志位
    uint8_t  ACChannelNums;                         // 获取最大输出路数
    uint8_t  ACSerial;                              // AC系列，涉及到保护参数设置
    uint8_t  ACInputStatus;                         // 交流输入情况
    uint8_t  ACSWStatus;                            // ACDC开关状态
    uint16_t SoftwareVersion;                       // 软件版本号 100 -> 1.00
    uint16_t PackCRC;
}VersionPack_t;

// 下发控制指令
typedef struct
{
    PackHeader_t Head;
    uint8_t ACControlFlag;         // 8路交流输出控制标志
    uint8_t  ACSWControlFlag;       // AC DC 切换控制标志
    uint16_t PackCRC;
}ControlPack_t;

typedef struct
{
    PackHeader_t Head;
    uint8_t ACOutputChannel;       // AC 输出路数
    uint8_t ErrorFlag;             // 通讯出错标志
    uint8_t ACControlFlag;         // 8路交流输出控制标志
    uint8_t ACSWControlFlag;       // AC DC 切换控制标志
    uint8_t ACState;               // 交流状态
    ACOutputData_t ChannelData[8];
    uint16_t PackCRC;
}PollData_t;


#pragma pack()
#endif /* APPLICATIONS_COMMUNICATION_H_ */
