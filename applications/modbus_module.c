/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-07     18197       the first version
 */
#include "modbus_module.h"
#include <stdlib.h>
#include <rtthread.h>
#include "stm32f1xx_hal.h"
#include "global.h"

#define DBG_TAG "MODBUS"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>


#define MODBUS_BSWAP_16(x) (m_uint16_t)((((m_uint16_t)(x) & 0xff00) >> 8) | (((m_uint16_t)(x) & 0x00ff) << 8))
#define MODBUS_BSWAP_32(x) (m_uint32_t)((((m_uint32_t)(x) & 0xff000000) >> 24) | (((m_uint32_t)(x) & 0x00ff0000) >> 8) | \
                               (((m_uint32_t)(x) & 0x0000ff00) << 8) | (((m_uint32_t)(x) & 0x000000ff) << 24))
/************************************* MODBUS 寄存器映射 ***************************************************/
ModbusRegisterMapping ModBusData;                               //MODBUS寄存器
#define BATTERY_DEVICE_NUM                      32          // 电池数量
#define BATTERY_DEVICE_START_ADDRESS            101         // 第一个电池起始地址
#define BATTERY_DEVICE_TOTAL_SIZE               3          // 一个寄存器占13个地址

#define OUTPUT_CHANNEL_NUM                      8
#define OUTPUT_CHANNEL_STARTADDRESS             39
#define OUTPUT_CHANNEL_TOTAL_SIZE               5

#define SLOT_CHANNEL_NUM                        8
#define SLOT_CHANNEL_STARTADDRESS               81
#define SLOT_CHANNEL_TOTAL_SIZE                 2

#define SENSOR_DEVICE_PULL_INFO_START_ADDRESS   101        // 第一个传感器轮询数据起始地址
#define SENSOR_DEVICE_PULL_INFO_TOTAL_SIZE      3           // 一个传感器轮询的数据总量
//#define READ_ONLY       0x00
//#define READ_WRITE      0x01

typedef enum {
    READ_ONLY = 0x00,       //只读
    READ_WRITE = 0x01,      //读写
    ERROR_MODE,             //错误
}access_mode_e;

//寄存器映射
typedef struct {
    m_uint16_t address;       // 寄存器地址
    size_t offset;          // 结构体成员的偏移量
    access_mode_e accessMode;     // 寄存器访问方式（0x00为读取，0x01为写入）
} RegisterMapping;


#define OUTPUT_CHANNEL_MAPPING(x)   {OUTPUT_CHANNEL_STARTADDRESS + OUTPUT_CHANNEL_TOTAL_SIZE * (x - 1) + 0, offsetof(ModbusRegisterMapping, OutputChannelVoltage##x), READ_ONLY},\
                                    {OUTPUT_CHANNEL_STARTADDRESS + OUTPUT_CHANNEL_TOTAL_SIZE * (x - 1) + 1, offsetof(ModbusRegisterMapping, OutputChannelCurrent##x), READ_ONLY},\
                                    {OUTPUT_CHANNEL_STARTADDRESS + OUTPUT_CHANNEL_TOTAL_SIZE * (x - 1) + 2, offsetof(ModbusRegisterMapping, OutputChannelPower##x), READ_ONLY},\
                                    {OUTPUT_CHANNEL_STARTADDRESS + OUTPUT_CHANNEL_TOTAL_SIZE * (x - 1) + 3, offsetof(ModbusRegisterMapping, OutputChannelFrequency##x), READ_ONLY},\
                                    {OUTPUT_CHANNEL_STARTADDRESS + OUTPUT_CHANNEL_TOTAL_SIZE * (x - 1) + 4, offsetof(ModbusRegisterMapping, OutputChannelFactor##x), READ_ONLY}

#define SLOT_CHANNEL_MAPPING(x)     {SLOT_CHANNEL_STARTADDRESS + SLOT_CHANNEL_TOTAL_SIZE * (x - 1) + 0, offsetof(ModbusRegisterMapping, SlotChannelVoltage##x), READ_ONLY},\
                                    {SLOT_CHANNEL_STARTADDRESS + SLOT_CHANNEL_TOTAL_SIZE * (x - 1) + 1, offsetof(ModbusRegisterMapping, SlotChannelCurrent##x), READ_ONLY}

// 寄存器映射结构体数组             每一个
#define BATTERY_MAPPING(x)  {(BATTERY_DEVICE_START_ADDRESS + 4*(x-1) + 0), offsetof(ModbusRegisterMapping, SingleBatteryVoltage##x), READ_ONLY},\
                            {(BATTERY_DEVICE_START_ADDRESS + 4*(x-1) + 1), offsetof(ModbusRegisterMapping, SingleBatteryBalanceStatus##x),   READ_ONLY},\
                            {(BATTERY_DEVICE_START_ADDRESS + 4*(x-1) + 2), offsetof(ModbusRegisterMapping, SingleBatteryTemperature##x),   READ_ONLY}

//映射数组1 映射地址 1~100
#define MAPPING1_SATRT_ADDRESS      1
#define MAPPING1_END_ADDRESS        36
RegisterMapping ModbusMapping1[] = {
    {1,     offsetof(ModbusRegisterMapping, Address),                           READ_WRITE},    // 设备地址号 - 读写
    {2,     offsetof(ModbusRegisterMapping, ProgramVersion),                    READ_ONLY},     // 程序版本号 - 只读
    {3,     offsetof(ModbusRegisterMapping, UpsId),                             READ_ONLY},     // UPS ID - 只读
    {9,     offsetof(ModbusRegisterMapping, InverterOutputVoltage),                     READ_ONLY},     // 输出电压- 只读
    {11,    offsetof(ModbusRegisterMapping, OutputMode),                        READ_ONLY},     // 输出模式 - 只读
    {12,    offsetof(ModbusRegisterMapping, InventerOutputFrequency),                   READ_ONLY},     // 输出频率 - 只读
    {13,    offsetof(ModbusRegisterMapping, TotalLoadCurrent),                       READ_ONLY},     // 负载侧电流 - 只读
    {14,    offsetof(ModbusRegisterMapping, TotalLoadPower),                         READ_ONLY},     // 负载功率 - 只读
    {15,    offsetof(ModbusRegisterMapping, BatteryTotalVoltage),               READ_ONLY},     // 电池组总电压 - 只读
    {16,    offsetof(ModbusRegisterMapping, BatteryCapacity),                   READ_ONLY},     // 电量 - 只读
    {17,    offsetof(ModbusRegisterMapping, BatteryChargeCurrent),              READ_ONLY},     // 电池充电电流 - 只读
    {18,    offsetof(ModbusRegisterMapping, EstimatedChargeTime),               READ_ONLY},     // 预计充满时间 - 分 - 只读
    {19,    offsetof(ModbusRegisterMapping, EstimatedDischargeTime),            READ_ONLY},     // 预计放电时长 - 分 - 只读
    {20,    offsetof(ModbusRegisterMapping, BatteryHealth),                     READ_ONLY},     // 电池健康状态 - 只读
    {21,    offsetof(ModbusRegisterMapping, ChargeAlarm),                       READ_ONLY},     // 充电异常报警 - 只读
    {22,    offsetof(ModbusRegisterMapping, OpenCircuitAlarm),                  READ_ONLY},     // 采集线开路报警 - 只读
    {23,    offsetof(ModbusRegisterMapping, OverchargeProtectionAlarm),         READ_ONLY},     // 过充保护报警 - 只读
    {24,    offsetof(ModbusRegisterMapping, OverdischargeProtectionAlarm),      READ_ONLY},     // 电池过放报警 - 只读
    {25,    offsetof(ModbusRegisterMapping, OvertemperatureAlarm),              READ_ONLY},     // 过温报警 - 只读
    {26,    offsetof(ModbusRegisterMapping, BatteryCount),                      READ_ONLY},     // 电池节数 - 只读
    {27,    offsetof(ModbusRegisterMapping, ControlBoardOTA),                   READ_WRITE},     // 控制板OTA远程升级 - 只读
    {28,    offsetof(ModbusRegisterMapping, BMSBoardOTA),                       READ_WRITE},     // BMS板远程升级 - 只读
    {29,    offsetof(ModbusRegisterMapping, MaintenanceDischargeThreshold),     READ_WRITE},     // 维护放电截止电量 - 只读
    {30,    offsetof(ModbusRegisterMapping, MaintenanceDischarge),              READ_WRITE},     // 维护性放电 - 只读
    {31,    offsetof(ModbusRegisterMapping, ExternalOutput),                    READ_WRITE},     // 对外输出功能 - 只读
    {32,    offsetof(ModbusRegisterMapping, BMSVersion),                        READ_WRITE},     // BMS版本号 - 只读
    {33,    offsetof(ModbusRegisterMapping, OverchargeProtectionFailure),       READ_ONLY},     // 过充保护失效 - 只读
    {34,    offsetof(ModbusRegisterMapping, OverdischargeProtectionFailure),    READ_ONLY},     // 过放保护失效 - 只读
    {35,    offsetof(ModbusRegisterMapping, BatteryChargeControl),    READ_WRITE},     // 电池充电控制 - 只读
    {36,   offsetof(ModbusRegisterMapping, BatteryDischargeControl),    READ_WRITE},     // 电池放电控制 - 只读
};

//映射数组2 映射地址 101~179
#define MAPPING2_SATRT_ADDRESS      37
#define MAPPING2_END_ADDRESS        100
RegisterMapping ModbusMapping2[] = {
        {37,    offsetof(ModbusRegisterMapping, ACOutputChannelNums),    READ_ONLY},     // 交流输出路数 - 只读
        {38,    offsetof(ModbusRegisterMapping, ACOutputControlFlag),    READ_WRITE},     // 交流输出控制 - 只读
        OUTPUT_CHANNEL_MAPPING(1),
        OUTPUT_CHANNEL_MAPPING(2),
        OUTPUT_CHANNEL_MAPPING(3),
        OUTPUT_CHANNEL_MAPPING(4),
        OUTPUT_CHANNEL_MAPPING(5),
        OUTPUT_CHANNEL_MAPPING(6),
        OUTPUT_CHANNEL_MAPPING(7),
        OUTPUT_CHANNEL_MAPPING(8),
        {79,    offsetof(ModbusRegisterMapping, SlotChannelNums),    READ_ONLY},        // 安全栅输出路数 - 只读
        {80,    offsetof(ModbusRegisterMapping, SlotControlFlag),    READ_WRITE},       // 安全栅输出控制 - 读写
        SLOT_CHANNEL_MAPPING(1),
        SLOT_CHANNEL_MAPPING(2),
        SLOT_CHANNEL_MAPPING(3),
        SLOT_CHANNEL_MAPPING(4),
        SLOT_CHANNEL_MAPPING(5),
        SLOT_CHANNEL_MAPPING(6),
        SLOT_CHANNEL_MAPPING(7),
        SLOT_CHANNEL_MAPPING(8),
        {97, offsetof(ModbusRegisterMapping, Reserved4),    READ_ONLY}

};

// 主机下级设备定义标记之后的寄存器映射 映射地址 435~564
#define MAPPING3_SATRT_ADDRESS      101
#define MAPPING3_END_ADDRESS        196
RegisterMapping ModbusMapping3[] = {
        BATTERY_MAPPING(1),
        BATTERY_MAPPING(2),
        BATTERY_MAPPING(3),
        BATTERY_MAPPING(4),
        BATTERY_MAPPING(5),
        BATTERY_MAPPING(6),
        BATTERY_MAPPING(7),
        BATTERY_MAPPING(8),
        BATTERY_MAPPING(9),
        BATTERY_MAPPING(10),
        BATTERY_MAPPING(11),
        BATTERY_MAPPING(12),
        BATTERY_MAPPING(13),
        BATTERY_MAPPING(14),
        BATTERY_MAPPING(15),
        BATTERY_MAPPING(16),
        BATTERY_MAPPING(17),
        BATTERY_MAPPING(18),
        BATTERY_MAPPING(19),
        BATTERY_MAPPING(20),
        BATTERY_MAPPING(21),
        BATTERY_MAPPING(22),
        BATTERY_MAPPING(23),
        BATTERY_MAPPING(24),
        BATTERY_MAPPING(25),
        BATTERY_MAPPING(26),
        BATTERY_MAPPING(27),
        BATTERY_MAPPING(28),
        BATTERY_MAPPING(29),
        BATTERY_MAPPING(30),
        BATTERY_MAPPING(31),
        BATTERY_MAPPING(32),
};

// 主机下级设备定义标记之后的寄存器映射 映射地址1001~1128
#define MAPPING4_SATRT_ADDRESS      197
#define MAPPING4_END_ADDRESS        206

RegisterMapping ModbusMapping4[] = {
        {197,    offsetof(ModbusRegisterMapping, TempVoltage),    READ_ONLY},
        {198,    offsetof(ModbusRegisterMapping, TempCHGCurrent),    READ_ONLY},
        {199,    offsetof(ModbusRegisterMapping, TempDSGCurrent),    READ_ONLY},
        {200,    offsetof(ModbusRegisterMapping, TempSOC),    READ_ONLY},
        {201,    offsetof(ModbusRegisterMapping, MaxTemp),    READ_ONLY},
        {202,    offsetof(ModbusRegisterMapping, MiniTemp),    READ_ONLY},
        {203,    offsetof(ModbusRegisterMapping, MaxVoltage),    READ_ONLY},
        {204,    offsetof(ModbusRegisterMapping, MiniVoltage),    READ_ONLY},
        {205,    offsetof(ModbusRegisterMapping, Resistance_P),    READ_ONLY},
        {206,    offsetof(ModbusRegisterMapping, Resistance_N),    READ_ONLY},
};

/***************************************** 源程序 **********************************************************************/
//查表方式实现
static const m_uint8_t aucCRCHi[] = {
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40
};

static const m_uint8_t aucCRCLo[] = {
    0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06, 0x07, 0xC7,
    0x05, 0xC5, 0xC4, 0x04, 0xCC, 0x0C, 0x0D, 0xCD, 0x0F, 0xCF, 0xCE, 0x0E,
    0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09, 0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9,
    0x1B, 0xDB, 0xDA, 0x1A, 0x1E, 0xDE, 0xDF, 0x1F, 0xDD, 0x1D, 0x1C, 0xDC,
    0x14, 0xD4, 0xD5, 0x15, 0xD7, 0x17, 0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3,
    0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3, 0xF2, 0x32,
    0x36, 0xF6, 0xF7, 0x37, 0xF5, 0x35, 0x34, 0xF4, 0x3C, 0xFC, 0xFD, 0x3D,
    0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A, 0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38,
    0x28, 0xE8, 0xE9, 0x29, 0xEB, 0x2B, 0x2A, 0xEA, 0xEE, 0x2E, 0x2F, 0xEF,
    0x2D, 0xED, 0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26,
    0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21, 0x20, 0xE0, 0xA0, 0x60, 0x61, 0xA1,
    0x63, 0xA3, 0xA2, 0x62, 0x66, 0xA6, 0xA7, 0x67, 0xA5, 0x65, 0x64, 0xA4,
    0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F, 0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB,
    0x69, 0xA9, 0xA8, 0x68, 0x78, 0xB8, 0xB9, 0x79, 0xBB, 0x7B, 0x7A, 0xBA,
    0xBE, 0x7E, 0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
    0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71, 0x70, 0xB0,
    0x50, 0x90, 0x91, 0x51, 0x93, 0x53, 0x52, 0x92, 0x96, 0x56, 0x57, 0x97,
    0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C, 0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E,
    0x5A, 0x9A, 0x9B, 0x5B, 0x99, 0x59, 0x58, 0x98, 0x88, 0x48, 0x49, 0x89,
    0x4B, 0x8B, 0x8A, 0x4A, 0x4E, 0x8E, 0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C,
    0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42, 0x43, 0x83,
    0x41, 0x81, 0x80, 0x40
};

static m_uint16_t __modbus_CRC16( m_uint8_t * pucFrame, m_uint16_t usLen )
{
    m_uint8_t ucCRCHi = 0xFF;
    m_uint8_t ucCRCLo = 0xFF;
    int iIndex;

    while( usLen-- )
    {
        iIndex = ucCRCLo ^ *( pucFrame++ );
        ucCRCLo = ( m_uint8_t )( ucCRCHi ^ aucCRCHi[iIndex] );
        ucCRCHi = aucCRCLo[iIndex];

    }
    return ( m_uint16_t )( ucCRCLo << 8 | ucCRCHi );
}


err_t _modbus_read_register(void *data, m_uint16_t register_addr, m_uint16_t register_num, void *modbus_pull_message, m_uint16_t *message_size);
err_t _modbus_write_registers(void *data, m_uint16_t register_addr, m_uint16_t register_num, void *modbus_pull_message, m_uint16_t *message_size);

//初始化modbus 寄存器
void modbus_register_init(m_uint16_t Address, m_uint16_t Threshold)
{
    // 清空寄存器
    rt_memset(&ModBusData, 0, sizeof(ModBusData));

    ModBusData.Address = Address;
    ModBusData.ProgramVersion = POWER_BOARD_SOFTWARE_VERSION;
    ModBusData.BatteryCapacity = -1;
    ModBusData.MaintenanceDischargeThreshold = Threshold;
    ModBusData.ExternalOutput = SET;
    ModBusData.BatteryChargeControl = ENABLE;
    ModBusData.BatteryDischargeControl = ENABLE;
    ModBusData.ACOutputControlFlag = 0x0F;

    //获取STM32唯一标识码 按照MODBUS
    ModBusData.UpsId[0] = (uint16_t)(HAL_GetUIDw0() >> 16);
    ModBusData.UpsId[1] = (uint16_t)(HAL_GetUIDw0());
    ModBusData.UpsId[2] = (uint16_t)(HAL_GetUIDw1() >> 16);
    ModBusData.UpsId[3] = (uint16_t)(HAL_GetUIDw1());
    ModBusData.UpsId[4] = (uint16_t)(HAL_GetUIDw2() >> 16);
    ModBusData.UpsId[5] = (uint16_t)(HAL_GetUIDw2());

#pragma pack(1)
    typedef struct {
        m_uint16_t SingleBatteryVoltage;
        m_uint16_t SingleBatteryBalanceStatus;
        m_int16_t SingleBatteryTemperature;
    }BatteryDevice;
#pragma pack()

    BatteryDevice *Sensor = (BatteryDevice *)&ModBusData.SingleBatteryVoltage1;
    for(int i = 0; i < BATTERY_DEVICE_NUM; i++)
    {
        Sensor[i].SingleBatteryVoltage = 0;
        Sensor[i].SingleBatteryBalanceStatus = 0;
        Sensor[i].SingleBatteryTemperature = 0;
    }

    ModBusData.SlotChannelNums = 4;
    ModBusData.SlotControlFlag = 0xFF;

}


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
err_t analyse_modbus_command(void *modbus_command, m_uint16_t command_size, void *modbus_pull_message, m_uint16_t *message_size, m_uint16_t pull_buff_size)
{
    m_uint8_t *pdata = (m_uint8_t *)modbus_command;
    m_uint8_t Addr = pdata[0];            //设备地址
    m_uint8_t Cmd = pdata[1];             //功能码
    m_uint16_t RegisterAddr = 0;          //寄存器地址
    m_uint16_t RegisterNum = 0;           //操作的寄存器数目

    RegisterAddr = (pdata[2] << 8) + pdata[3];
    RegisterNum  = (pdata[4] << 8) + pdata[5];

    if(Addr != ModBusData.Address)
    {
        LOG_D("Modbus slave addr[0x%04X] verify failed\n", Addr);
        return MODBUS_EINVAL;
    }

    switch(Cmd)
    {
        case MODBUS_READ_REGISTERS:
        {
            //检测返回缓冲区空间是否充足
            if(pull_buff_size < RegisterNum*2 + 5)
                return MODBUS_ENOMEM;

            return _modbus_read_register(modbus_command, RegisterAddr, RegisterNum, modbus_pull_message, message_size);
            break;
        }

        case MODBUS_WRITE_REGISTERS:
        {
            if(pull_buff_size < 8)      //MODBUS 写寄存器 返回ACK固定长度为8
                return MODBUS_ENOMEM;

            return _modbus_write_registers(modbus_command, RegisterAddr, RegisterNum, modbus_pull_message, message_size);
            break;
        }

        default:
            return MODBUS_EINVAL;
    }

    return MODBUS_ERROR;
}

/**
 * @brief 从ModbusData 按地址读取数据，并转换成大端数据
 * @param Address       设备地址
 * @param ReadDatas     读取缓冲区
 * @param ReadNum       读取的寄存器个数
 * @return 实际读取的寄存器个数
 */
m_uint16_t __modbus_read_data(m_uint16_t Address, m_uint16_t *ReadDatas, m_uint16_t ReadNum)
{
    if(ReadNum > 128)
    {
        ReadNum = 128;      //一次最多读100个寄存器0
    }

    *ReadDatas = *((m_uint16_t *)&ModBusData + Address);
    for(int i = 0; i < ReadNum; i++)
    {
        //小端数据转换成大端数据  统一按照16位数据进行大小端状态， 在进行32位数据更新的时候，需要额外注意一下
        *(ReadDatas + i) = *((m_uint16_t *)&ModBusData + Address + i);
        ReadDatas[i] = MODBUS_BSWAP_16(ReadDatas[i]);
    }
    return ReadNum;
}


/**
 * @brief MODBUS 读指令，从指定寄存器读出指定长度的数据，按照大端格式存放
 * @param pdata                 指令数据
 * @param register_addr         开始读取的寄存器
 * @param register_num          读取的寄存器个数
 * @param modbus_pull_message   读取数据存放处
 * @param message_size          返回的数据长度
 * @return
 */
err_t _modbus_read_register(void *data, m_uint16_t register_addr, m_uint16_t register_num, void *modbus_pull_message, m_uint16_t *message_size)
{
    m_uint16_t ReadNum = 0;
    m_uint16_t CRC16 = 0;
    m_uint16_t RegisterAddr = register_addr;          //寄存器地址
    m_uint16_t RegisterNum = register_num;           //操作的寄存器数目
    m_uint8_t *pdata = (m_uint8_t *)data;
    m_uint8_t *pAck = (m_uint8_t *)modbus_pull_message; //ACK返回

    //校验读取范围
    if(RegisterAddr + RegisterNum - 1 > MODBUS_MAX_ADDRESS)
    {
        LOG_D("Register and register number verify failed\n");
        return MODBUS_EINVAL;
    }

    CRC16 = __modbus_CRC16(pdata, 6);
    m_uint16_t RecvCRC = (pdata[6] << 8) + pdata[7];
    if(RecvCRC != CRC16)
    {
        LOG_D("Recieve CRC[0x%04X] don't equal to calculate CRC[0x%04X]", RecvCRC, CRC16);
        return MODBUS_EINVAL;
    }

    LOG_D("Satrt Register[%04X], read register num: %d\n", RegisterAddr, RegisterNum);

    pAck[0] = ModBusData.Address;
    pAck[1]  = pdata[1];

    ReadNum = __modbus_read_data(RegisterAddr, (m_uint16_t *)(pAck + 3), RegisterNum);
    pAck[2] = ReadNum * 2;

    //读取
    CRC16 = __modbus_CRC16(pAck, ReadNum * 2 + 3);
    pAck[3 + ReadNum * 2] = (m_uint8_t)(CRC16 >> 8);
    pAck[3 + ReadNum * 2 + 1] = (m_uint8_t)CRC16;

    //返回数据
    *message_size = 5 + ReadNum*2;

    return MODBUS_EOK;
}



err_t __modbus_write_single_register(m_uint16_t Address, m_uint16_t WriteData);
access_mode_e __get_register_access_mode(m_uint16_t Address);
m_uint16_t __build_modbus_write_ack(void *data, m_uint8_t Cmd, m_uint16_t Addr, m_uint8_t RegisterNum);
/**
 * @brief MODBUS 写指令，将数据按照寄存器地址连续写入，数据为大端格式，保存为小段格式
 * @param pdata                 指令数据
 * @param register_addr         开始读取的寄存器
 * @param register_num          读取的寄存器个数
 * @param modbus_pull_message   读取数据存放处
 * @param message_size          返回的数据长度
 * @return
 */
err_t _modbus_write_registers(void *data, m_uint16_t register_addr, m_uint16_t register_num, void *modbus_pull_message, m_uint16_t *message_size)
{
    m_uint16_t RegisterAddr = register_addr;          //寄存器地址
    m_uint16_t RegisterNum = register_num;           //操作的寄存器数目
    m_uint8_t *pdata = (m_uint8_t *)data;
    m_uint16_t RecieveCRC = 0;            //接收到的CRC
    m_uint16_t CalculateCRC = 0;
    m_uint8_t *pAck = (m_uint8_t *)modbus_pull_message; //ACK返回

    if(RegisterAddr + RegisterNum - 1> MODBUS_MAX_ADDRESS)
    {
        LOG_D("Register and register number verify failed\n");
        return MODBUS_EINVAL;
    }

    m_uint8_t DataByte =  pdata[6];
    //检验CRC
    RecieveCRC = (pdata[6 + DataByte + 1] << 8) + pdata[6 + DataByte + 2];
    CalculateCRC = __modbus_CRC16(pdata, DataByte + 7);

    if(RecieveCRC != CalculateCRC)
    {
        LOG_D("Recieve CRC[0x%04X] don't equal to calculate CRC[0x%04X]", RecieveCRC, CalculateCRC);
        return MODBUS_EINVAL;
    }

    LOG_D("Satrt Register[%04X], write register num: %d\n", RegisterAddr, RegisterNum);

    //向寄存器写入数据
    err_t WriteResult = MODBUS_EOK;
    for(int i = 0; i < RegisterNum; i++)
    {
        m_uint16_t WriteData = *((m_uint16_t *)(pdata + 7) + i);
        WriteData = MODBUS_BSWAP_16(WriteData);
        WriteResult = __modbus_write_single_register(RegisterAddr + i, WriteData);

        if(WriteResult != MODBUS_EOK)
        {
            *message_size = 0;       //没有ACK回应
            LOG_D("Write fail, please check the register access mode");
            return MODBUS_ERROR;
        }
    }

    *message_size = __build_modbus_write_ack(pAck, MODBUS_WRITE_REGISTERS, register_addr, register_num);

    return MODBUS_EOK;
}

/**
 * @brief 往寄存器中写入数据，每次写入一个寄存器，16位数，写入时执行回调函数
 * @param Address       写入的寄存器地址
 * @param WriteData     写入的数据
 * @return MODBUS_EOK              指令解析正确，并返回了正确的响应
 *         MODBUS_EEMPTY           指针为空
 *         MODBUS_EINVAL           MODBUS指令格式不正确或参数有问题
 */
err_t __modbus_write_single_register(m_uint16_t Address, m_uint16_t WriteData)
{
    m_uint8_t RegisterAccessMode;     //寄存器读写属性
    //获取当前地址的读写属性
    RegisterAccessMode = __get_register_access_mode(Address);

    //不可写，直接退出
    if(RegisterAccessMode != READ_WRITE)
    {
        LOG_D("Address access mode isn't READ_WRITE!!!");
        return MODBUS_EINVAL;
    }

    //根据地址访问寄存器偏移量，再访问数据
    *((m_uint16_t*)&ModBusData + Address) = WriteData;

    // 添加回调函数
    extern ModbusCallback CallbackAccess[10];
    // 执行回调
    m_uint16_t AccessLen = sizeof(CallbackAccess)/sizeof(CallbackAccess[0]);
    for(int i = 0; i < AccessLen; i++)
    {
        if(CallbackAccess[i].RegisterAddr == Address)
        {
            if(CallbackAccess[i].CallbackFunc != RT_NULL)
                CallbackAccess[i].CallbackFunc(WriteData);

            break;
        }
    }

    return MODBUS_EOK;
}

/**
 * @brief 获取寄存器读写属性
 * @param Address
 * @return
 */
access_mode_e __get_register_access_mode(m_uint16_t Address)
{
    access_mode_e Mode = READ_ONLY;
    RegisterMapping *RegisterMap = NULL;
    m_uint16_t MapSize = 0;

    if(Address >= MAPPING1_SATRT_ADDRESS && Address <= MAPPING1_END_ADDRESS)
    {
        RegisterMap = ModbusMapping1;
        MapSize = sizeof(ModbusMapping1) / sizeof(ModbusMapping1[0]);
    }
    else if(Address >= MAPPING2_SATRT_ADDRESS && Address <= MAPPING2_END_ADDRESS)
    {
        RegisterMap = ModbusMapping2;
        MapSize = sizeof(ModbusMapping2) / sizeof(ModbusMapping2[0]);

//        //当是传感器1~32的地址时，考虑将所有传感器都映射到一个上进行查找
//        Address = (Address - BATTERY_DEVICE_START_ADDRESS)%BATTERY_DEVICE_TOTAL_SIZE + BATTERY_DEVICE_START_ADDRESS;
    }
    else if(Address >= MAPPING3_SATRT_ADDRESS && Address <= MAPPING3_END_ADDRESS)
    {
        RegisterMap = ModbusMapping3;
        MapSize = sizeof(ModbusMapping3) / sizeof(ModbusMapping3[0]);
    }
    else if(Address >= MAPPING4_SATRT_ADDRESS && Address <= MAPPING4_END_ADDRESS)
    {
        RegisterMap = ModbusMapping4;
        MapSize = sizeof(ModbusMapping4) / sizeof(ModbusMapping4[0]);

        //当是传感器轮询数据1~32的地址时，考虑将所有传感器都映射到一个上进行查找
//        Address = (Address - SENSOR_DEVICE_PULL_INFO_START_ADDRESS)%SENSOR_DEVICE_PULL_INFO_TOTAL_SIZE + SENSOR_DEVICE_PULL_INFO_START_ADDRESS;
    }
    else
        return ERROR_MODE;

    //遍历映射表
    for(int i = 0; i < MapSize; i++)
    {
        //映射地址大于寄存器地址，访问属性为上一个映射的属性
        if(RegisterMap[i].address > Address)
            break;

        //当访问大于等于此映射地址时，改地址的访问属性接近此属性，继续遍历
        if(RegisterMap[i].address <= Address)
            Mode = RegisterMap[i].accessMode;
    }

    return Mode;
}

/**
 * @brief 建包，写完数据后对进行ACK回应
 * @param data          包缓冲区
 * @param Cmd           MODBUS指令
 * @param Addr          写寄存器起始地址
 * @param RegisterNum   写寄存器个数
 * @return  包长度
 */
m_uint16_t __build_modbus_write_ack(void *data, m_uint8_t Cmd, m_uint16_t Addr, m_uint8_t RegisterNum)
{
    m_uint8_t *pdata = (m_uint8_t *)data;
    m_uint8_t addr=0;
    m_uint16_t tCRC;
    //准备数据
    pdata[addr++]= ModBusData.Address;
    pdata[addr++]= Cmd;
    pdata[addr++]=(m_uint8_t)(Addr>>8);
    pdata[addr++]=(m_uint8_t)Addr;
    pdata[addr++]=(m_uint8_t)(RegisterNum>>8);
    pdata[addr++]=(m_uint8_t)RegisterNum;

    tCRC=__modbus_CRC16(pdata, 6);

    pdata[addr++]=(m_uint8_t)(tCRC >> 8);
    pdata[addr++]=(m_uint8_t)(tCRC);

    return addr;
}





