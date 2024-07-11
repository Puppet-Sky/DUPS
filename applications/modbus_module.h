/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-07     18197       the first version
 */
#ifndef APPLICATIONS_MODBUS_MODULE_H_
#define APPLICATIONS_MODBUS_MODULE_H_

#define MODBUS_DEBUG
/****************************************************************************************************/
typedef unsigned char       m_uint8_t;
typedef unsigned short int  m_uint16_t;
typedef unsigned int        m_uint32_t;
typedef char                m_int8_t;
typedef short int           m_int16_t;
typedef int                 m_int32_t;

typedef m_int32_t             base_t;

/* 错误标志码*/
typedef base_t             err_t;
#define MODBUS_EOK                          0               /**< There is no error */
#define MODBUS_ERROR                        1               /**< A generic error happens */
#define MODBUS_ETIMEOUT                     2               /**< Timed out */
#define MODBUS_EFULL                        3               /**< The resource is full */
#define MODBUS_EEMPTY                       4               /**< The resource is empty */
#define MODBUS_ENOMEM                       5               /**< No memory */
#define MODBUS_ENOSYS                       6               /**< No system */
#define MODBUS_EBUSY                        7               /**< Busy */
#define MODBUS_EIO                          8               /**< IO error */
#define MODBUS_EINTR                        9               /**< Interrupted system call */
#define MODBUS_EINVAL                       10              /**< Invalid argument */

/* 数据类型定义 */
typedef base_t           tick_t;                  /**< Timestamp */
typedef int (*ModbusCallbackFunc)(m_uint16_t Register);

/********************************* 每个需要MODBUS设置参数  ********************************************/
#define MODBUS_DEFAULT_ADDRESS          251           //设备地址

#define MODBUS_MAX_ADDRESS              212              //Modus 最大寄存器地址

//对MODBUS进行读写操作
#define MODBUS_READ_REGISTERS       0x03
#define MODBUS_WRITE_REGISTERS      0x10

/************************************ MODBUS 数据结构体  **********************************************/
#define BATTERY_INFO(x)         \
    m_uint16_t SingleBatteryVoltage##x;\
    m_uint16_t SingleBatteryBalanceStatus##x;\
    m_int16_t SingleBatteryTemperature##x;\

#define SINGLE_BATTERY_CONFIG \
        BATTERY_INFO(1);\
        BATTERY_INFO(2);\
        BATTERY_INFO(3);\
        BATTERY_INFO(4);\
        BATTERY_INFO(5);\
        BATTERY_INFO(6);\
        BATTERY_INFO(7);\
        BATTERY_INFO(8);\
        BATTERY_INFO(9);\
        BATTERY_INFO(10);\
        BATTERY_INFO(11);\
        BATTERY_INFO(12);\
        BATTERY_INFO(13);\
        BATTERY_INFO(14);\
        BATTERY_INFO(15);\
        BATTERY_INFO(16);\
        BATTERY_INFO(17);\
        BATTERY_INFO(18);\
        BATTERY_INFO(19);\
        BATTERY_INFO(20);\
        BATTERY_INFO(21);\
        BATTERY_INFO(22);\
        BATTERY_INFO(23);\
        BATTERY_INFO(24);\
        BATTERY_INFO(25);\
        BATTERY_INFO(26);\
        BATTERY_INFO(27);\
        BATTERY_INFO(28);\
        BATTERY_INFO(29);\
        BATTERY_INFO(30);\
        BATTERY_INFO(31);\
        BATTERY_INFO(32)

#define OUTPUT_CHANNEL_INFO(x)  \
    m_uint16_t OutputChannelVoltage##x;\
    m_uint16_t OutputChannelCurrent##x;\
    m_uint16_t OutputChannelPower##x;\
    m_uint16_t OutputChannelFrequency##x;\
    m_uint16_t OutputChannelFactor##x\


#define OUTPUT_CHANNEL_CONFIG   \
        OUTPUT_CHANNEL_INFO(1);\
        OUTPUT_CHANNEL_INFO(2);\
        OUTPUT_CHANNEL_INFO(3);\
        OUTPUT_CHANNEL_INFO(4);\
        OUTPUT_CHANNEL_INFO(5);\
        OUTPUT_CHANNEL_INFO(6);\
        OUTPUT_CHANNEL_INFO(7);\
        OUTPUT_CHANNEL_INFO(8)\

#define SLOT_OUTPUT_INFO(x) \
    m_uint16_t  SlotChannelVoltage##x;\
    m_uint16_t  SlotChannelCurrent##x

#define SLOT_OUTPUT_CONFIG  \
        SLOT_OUTPUT_INFO(1);\
        SLOT_OUTPUT_INFO(2);\
        SLOT_OUTPUT_INFO(3);\
        SLOT_OUTPUT_INFO(4);\
        SLOT_OUTPUT_INFO(5);\
        SLOT_OUTPUT_INFO(6);\
        SLOT_OUTPUT_INFO(7);\
        SLOT_OUTPUT_INFO(8)


#pragma pack(1)
typedef struct {
    m_uint16_t Invalid;                     //无效
    m_uint16_t Address;                     // 地址号
    m_uint16_t ProgramVersion;              // 程序版本号
    m_uint16_t UpsId[6];                    // UPS ID，每个ID占用两个字节
    m_uint16_t InverterOutputVoltage;       // 逆变器输出电压
    m_uint16_t OutputMode;                  // 输出模式
    m_uint16_t InventerOutputFrequency;     // 逆变器输出频率
    m_uint16_t TotalLoadCurrent;            // 负载侧总电流
    m_uint16_t TotalLoadPower;              // 负载总功率
    m_uint16_t BatteryTotalVoltage;         // 电池组总电压
    m_uint16_t BatteryCapacity;             // 电量
    m_uint16_t BatteryChargeCurrent;        // 电池充电电流
    m_uint16_t EstimatedChargeTime;         // 预计充满时长
    m_uint16_t EstimatedDischargeTime;      // 预计放电时长
    m_uint16_t BatteryHealth;               // 电池健康状态
    m_uint16_t ChargeAlarm;                 // 充电异常报警
    m_uint16_t OpenCircuitAlarm;            // 采集线开路报警
    m_uint16_t OverchargeProtectionAlarm;   // 过充保护报警
    m_uint16_t OverdischargeProtectionAlarm; // 电池过放报警
    m_uint16_t OvertemperatureAlarm;        // 过温报警
    m_uint16_t BatteryCount;                // 电池节数
    m_uint16_t ControlBoardOTA;             // 控制板OTA升级
    m_uint16_t BMSBoardOTA;                 // BMS OTA升级
    m_uint16_t MaintenanceDischargeThreshold; // 维护放电截止电量
    m_uint16_t MaintenanceDischarge;        // 维护性放电
    m_uint16_t ExternalOutput;              // 对外输出功能
    m_uint16_t BMSVersion;                  // BMS版本号
    m_uint16_t OverchargeProtectionFailure; // 过充保护失效
    m_uint16_t OverdischargeProtectionFailure; // 过放保护失效
    m_uint16_t BatteryChargeControl;        // 电池充电控制
    m_uint16_t BatteryDischargeControl;     // 电池放电控制

    m_uint16_t ACOutputChannelNums;         // 交流输出路数
    m_uint16_t ACOutputControlFlag;         // 交流输出控制
    OUTPUT_CHANNEL_CONFIG;

    m_uint16_t SlotChannelNums;             // 安全栅输出路数
    m_uint16_t SlotControlFlag;             // 安全栅输出控制
    SLOT_OUTPUT_CONFIG;

    m_uint16_t Reserved4[5];                // 保留

    SINGLE_BATTERY_CONFIG;

    m_uint16_t TempVoltage;                // 电池组重电压
    m_uint16_t CHGCurrent;                 // 充电电流
    m_uint16_t DSGCurrent;                 // 放电电流
    m_uint16_t TempSOC;                     // SOC
    m_uint16_t MaxTemp;                     // 最大温度
    m_uint16_t MinTemp;                     // 最低温度
    m_uint16_t MaxVoltage;                  // 最大电压
    m_uint16_t MiniVoltage;                 // 最小电压
    m_uint16_t Res_P;                       // 正极绝缘电阻
    m_uint16_t Res_N;                       // 负极绝缘电阻
    m_uint16_t MinVNum;                     // 最低电压节数
    m_uint16_t MaxVNum;                     // 最高电压节数
    m_uint16_t OpenVolLine;                 // 电压采集线断路
    m_uint16_t OpenTempLine;                // 温度采集线短路
    m_uint16_t MinVNumBlanace;              // 最低节电池均衡开关
} ModbusRegisterMapping;
#pragma pack()

// 写寄存器回调函数
typedef struct
{
    m_uint16_t  RegisterAddr;               // 寄存器地址
    ModbusCallbackFunc  CallbackFunc;           // 写成功后回调函数
}ModbusCallback;

/******************************** MODBUS 操作功能接口 *************************************************/
/**
 * @brief 解析MODBUS指令，并操作对应的MODBUS寄存器，返回对应的结果
 * @param modbus_command        需要进行解析的MODBUS指令
 * @param command_size          MODBUS指令长度
 * @param modbus_pull_message   当指令为读指令时，此BUFF缓存读取的数据；当为写指令时，返回写ACK。
 * @param message_size          返回的message数据长度
 * @param pull_buff_size        modbus_pull_message缓冲区大小
 * @return  MODBUS_EOK              指令解析正确，并返回了正确的响应
 *          MODBUS_EEMPTY           指针为空
 *          MODBUS_EFULL            pull_message buff 空间不足
 *          MODBUS_EINVAL           MODBUS指令格式不正确或参数有问题
 */
err_t analyse_modbus_command(void *modbus_command, m_uint16_t command_size, void *modbus_pull_message, m_uint16_t *message_size, m_uint16_t pull_buff_size);
void modbus_register_init(m_uint16_t Address, m_uint16_t Threshold);
#endif /* APPLICATIONS_MODBUS_MODULE_H_ */
