/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-14     18197       the first version
 */
#ifndef APPLICATIONS_GLOBAL_H_
#define APPLICATIONS_GLOBAL_H_
#include <rtthread.h>
#include <stdint.h>

/********************************************************************************************************/
#define BSWAP_16(x) (uint16_t)((((uint16_t)(x) & 0xff00) >> 8) | (((uint16_t)(x) & 0x00ff) << 8))
#define BSWAP_32(x) (uint32_t)((((uint32_t)(x) & 0xff000000) >> 24) | (((uint32_t)(x) & 0x00ff0000) >> 8) | \
                               (((uint32_t)(x) & 0x0000ff00) << 8) | (((uint32_t)(x) & 0x000000ff) << 24))

/* ***************************************** 宏定义参数设置 开始*************************************** */
#define     MAX_OUTPUT_CHANNEL          8           // 本安输出最大路数， 暂定为8
#define     PARAMETER_SETTING_ADDR      (0x800 * 127)       // FLASH 页容量 2K
#define     APPLICATION_ADDRESS         (0x8000000)

#define     POWER_BOARD_SOFTWARE_VERSION    124
#define     HARDWARE_VERSION                100

// 启用bootloader
#define     USING_IAP_BOOTLOADER


/*-------------- GLOBAL 线程设置 -------------*/
#define Global_THREAD_STACK_SIZE  512
#define Global_THREAD_PRIORITY    10
#define Global_THREAD_TICK        5

/*-------------- LCD线程设置 --------------*/
#define LCD_THREAD_STACK_SIZE  768
#define LCD_THREAD_PRIORITY    10
#define LCD_THREAD_TICK        20

#define LCD_DEVICE_NAME         "uart1"

/*-------------- BMS 线程设置 -------------*/
#define BMS_THREAD_STACK_SIZE  512
#define BMS_THREAD_PRIORITY    10
#define BMS_THREAD_TICK        20

#define BMS_DEVICE_NAME         "uart5"

#define BMS_POLL_INTERVAL  (2000)           //主机轮询时间间隔，单位ms
#define BMS_TIMEOUT_TICK   (100)           //通讯超时时间间隔，单位ms
#define BMS_SYNC_SIZE      (4)
#define BMS_COMM_BUF_SIZE  (256)            //BMS 通讯缓冲区大小

/*-------------- PB 线程设置 --------------*/
#define PB_THREAD_STACK_SIZE  768
#define PB_THREAD_PRIORITY    10
#define PB_THREAD_TICK        20

#define ADC_SAMPLE_COUNT      90
#define ADC1_CHANNEL_CNT      4

/*---------------MODBUS线程-----------------*/
#define MODBUS_THREAD_STACK_SIZE  512
#define MODBUS_THREAD_PRIORITY    10
#define MODBUS_THREAD_TICK        20

#define MODBUS_PROCESS_BUFF_SIZE    128
#define MODBUS_TX_BUFF_SZIE         300

#define MODBUS_DEVICE_NAME         "uart3"

/*-------------- AC Board 线程设置 --------------*/
#define ACB_THREAD_STACK_SIZE  768
#define ACB_THREAD_PRIORITY    10
#define ACB_THREAD_TICK        20

#define ACB_DEVICE_NAME        "uart4"
#define AB_CHANNEL_NUMS       8         // 对外输出路数
#define AC_COMM_BUF_SIZE        300

/*-------------- Inverter 线程设置--------------*/
#define INVERTER_THREAD_STACK_SIZE  768
#define INVERTER_THREAD_PRIORITY    10
#define INVERTER_THREAD_TICK        20

#define INVERTER_SERIAL_BAUDRATE    9600
#define INVERTER_PROCESS_BUFF_SIZE  32

typedef enum
{
    BMS_NORMAL,
    BMS_DISCONNECT,
    BMS_HEAD_ERROR,
    BMS_CRC_ERROR
}BMS_Status_e;

typedef enum
{
    POWER_BOARD_NORMAL = 0x00,
    POWER_BOARD_CHARGE,
    POWER_BOARD_DISCHARG,
    POWER_BOARD_MAINTAIN_DISCHARGE,
    POWER_BOARD_LOW_POWER,                       // 电池低电量状态
    POWER_BAORD_CONTROLED_CHARGE,                // 电池充电受控
    POWER_BOARD_CONTROLED_DISCHARGE,             // 电池放电受控
    POWER_BOARD_CONTROLED_CHARGE_DISCHARGE,      // 电池充放电受控
    POWER_BOARD_CHARGING_ALARM,                  // 设备充电异常
    POWER_BOARD_DISCHARGING_ALARM,               // 设备放电异常
    POWER_BOARD_BATTERY_ERROR,                   // 设备电池故障， 充放电都不能进行
    POWER_BOARD_FLOAT_CHARGING,                  // 浮充状态
    POWER_BOARD_CHARGER_ERROR,                   // 充电器故障重启, 40S后自动退出
    POWER_BOARD_CHARGER_ERROR_FAULT,             // 充电器故障
}Power_Board_e;

typedef enum
{
    GATEWAY_NORMAL,
    GATEWAY_DISCONNECT,
}Gateway_Status_e;

/* ***************************************** 宏定义参数设置 结束 *************************************** */
typedef enum
{
    ALARM_UNSET = 0,                    // 未报警
    ALARM_SET,                          // 报警，可以取消
    ALARM_SET_LOCK,                     // 报警，死锁
    ALARM_CLEAR_FORCE,                   // 强制清除报警
}Alarm_Flag_e;;

// 报警状态信息
typedef struct Power_Board_Alarm
{
    uint8_t TriggerTimes;               // 连续触发次数
    uint8_t PermitTimes;                // 允许连续触发的次数
    Alarm_Flag_e AlarmFlag;             // 报警标识号            短时间连续触发N次，不允许消警
    rt_tick_t   PermitTimeout;          // 允许的触发间隔
    rt_tick_t   TriggerTimestamp;       // 触发记录时间戳
    rt_tick_t   FirstTriggerTime;       // 记录第一次触发时间戳
}*Power_Board_Alarm_t;

typedef enum
{
    // 禁止充电
    ALARM_OVERCHARGING = 0x00,              // 充电过流
    ALARM_BMS_CHARGE_PROTECT,               // 充电保护
    ALARM_BMS_CHARGE_PROTECT_FAIL,          // 充电保护失效       务必保证此为最后一个

    // 禁止放电
    ALARM_LOW_CAPCITY,                      // 低电量状态
    ALARM_OVERDISCHARGING,                  // 放电过流
    ALARM_BMS_DISCHARGE_PROTECT,            // 放电保护
    ALARM_DEVICE_SLEEP_MODE,                // 设备休眠模式
    ALARM_BMS_DISCHARGE_PROTECT_FAIL,       // 放电保护失效       务必保证此为最后一个

    // 充放电都禁止
    ALRAM_BMS_OVERTEMP,                     // 电池过温
    ALARM_BMS_UNDERTEMP,                    // 电池欠温
    ALARM_BMS_TEMP_OPEN_CIRCUIT,            // 电池温度采集线开路
    ALARM_BMS_VOLTAGE_OPEN_CIRCUIT,         // 电池电压采集线开路
    ALARM_AC_SHORT_CIRCUIT,                 // 设备输出短路
    ALARM_BMS_COMMUNICATION,                // BMS通讯故障          务必保证此为最后一个

    ALARM_CHARGER_ERROR,                   // 充电器故障

    ALARM_ALL

}ALARM_e;

// 设备状态枚举名
typedef enum Device_Status
{
    DEVICE_STATUS_NORMAL = 0x00,        // 正常
    DEVICE_STATUS_CHARGING,             // 电池充电
    DEVICE_STATUS_DISCHARGING,          // 电池放电
    DEVICE_STATUS_MANTAINOUS_DISCHARGING, //维护放电
    DEVICE_STATUS_ABNORMAL,             // 设备异常
}Device_Status_e;

//功率板向数据中心同步数据
typedef struct Power_Board_Data
{

    uint8_t MaintainDischargeFlag : 1;// 维护放电标志

    Power_Board_e DeviceStatus;       // 设备状态
    uint16_t    CavityTemp;             // 腔体温度
    uint16_t    ChargeMOSTemp;          // 充电mos温度
    uint16_t    DischargeMOS1Temp;      // 放电MOS1温度
    uint16_t    DischargeMOS2Temp;      // 放电MOS2温度

    uint16_t    ChargingCurrent;        // 充电电流
    uint16_t    DischargingCurrent;     // 放电电流
    uint32_t    ControlFlag;            // 报警状态控制位

}Power_Board_Data_t;


#pragma pack(1)
typedef struct
{
    uint32_t ACVoltage;         // 交流电压，单位0.1mV
    uint32_t ACCurrent;         // 交流电流，单位0.1mA
    uint32_t ACPower;           // 有功功率，单位0.1mW
    uint32_t ACEnergy;          // 有功总电量，单位0.1WH
    uint32_t PowerFac;          // 功率因素，单位0.001
    uint32_t CO2Data;           // 二氧化碳排放量，单位0.1g
    uint32_t Temp;              // 温度，单位0.1℃
    uint32_t Frequncy;          // 交流电频率， 0.01Hz
}ACOutputData_t;


typedef struct
{
    uint8_t         ACSWState       : 1;                // 交直流切换开关状态       SET: 开关使能；RESET：开关禁止
    uint8_t         ACEnableControl : 1;                // 交流输入使能                   ENABLE：使能交流输入；DISABLE：禁止交流输入
    uint8_t         ChargerControl  : 1;                // 充电器控制                   ENABLE：使能充电器；DISABLE：禁止充电器
    uint8_t         ACState         : 1;                // 交流输入状态                   SET: 交流供电；RESET：直流供电
    uint8_t         ACOutputEnable  : 1;                // 交流输出使能                   ENABLE: 容许交流控制；DIABLE：强制关闭交流输出
	uint8_t         BoardConnect    : 1; 				// 板间通讯是否正常，       SET： 正常；    RESET: 不正常
	
    uint8_t         OutputControlFlag;                  // 8路对外输出控制标志
    uint8_t         OutputMaxChannelNums;               // 当前AC板外接交流路数

    ACOutputData_t  OutputChannel[AB_CHANNEL_NUMS];     // 8路对外输出
}AC_Board_Data_t;

typedef struct
{
    uint8_t ACEnableRequest : 1;    // 交流输入使能请求,    SET: 控制位有效，RESET: 控制位无效               
    uint8_t ACEnableControl : 7;    // 交流输入使能控制,    ENABLE：使能交流输入；DISABLE：禁止交流输入               

    uint8_t ChargerRequest  : 1;    // 充电器控制请求,      SET: 控制位有效，RESET: 控制位无效               
    uint8_t ChargerControl  : 7;    // 充电器控制,          ENABLE：使能充电器； DISABLE：禁止充电器
}AC_Board_Control_t;

#pragma pack()

typedef enum
{
    SLOT_STATUS_INIT = 0x00,        // 刚初始化
    SLOT_STATUS_NORMAL,             // 正常通讯
    SLOT_STATUS_CLOSE,              // 输出槽关闭
    SLOT_STATUS_ERROR,             // 通讯有误
}Slotstatus_e;

typedef struct
{
    uint16_t Voltage;
    uint16_t Current;
    Slotstatus_e Status;
}SingleSlotData_t;

// 输出槽采集的数据
typedef struct Output_Slot_Data
{
    uint8_t     SlotOutputEnable :1;    // 是否容许安全栅对外输出

    uint16_t    OutputChannelNums;      // 输出路数
    uint16_t    OutputControlFlag;      // 8路本安输出控制标志, 前8位有效
    uint16_t    HisControlFlag;         // 历史控制位
    SingleSlotData_t SingleData[MAX_OUTPUT_CHANNEL];    // 8路本安输出槽数据
}Output_Slot_Data_t;

typedef struct Inverter_Data
{
    uint16_t    BatteryVoltage;         // 逆变器输入电压
    uint8_t     Frequency;
    uint8_t     Temperature;            // 温度
    uint16_t     Power;                  // 功率
    uint32_t     OutputVoltage;          // 输出电压,单位mv
    uint32_t    OutputCurrent;          // 输出电流，mA
    uint8_t     PerserveData;           // 保护数据按位确定
}Inverter_Data_t;

#define INVERTER_OVER_VOLTAGE_PROTECTION        (0x01 << 0)
#define INVERTER_OVER_TEMP_PROTECTION           (0x01 << 1)
#define INVERTER_SHORT_CIRCUIT_PROTECTION       (0x01 << 2)
#define INVERTER_OVERLOAD_PROTECTION            (0x01 << 3)
#define INVERTER_LOW_VOLTAGE_PROTECTION         (0x01 << 4)
#define INVERTER_LOWING_VOLTAGE_PROTECTION      (0x01 << 5)
#define INVERTER_LEAKAGE_PROTECTION             (0x01 << 6)
#define INVERTER_DEVICE_STATUS                  (0x01 << 7)




#pragma pack(1)
typedef struct UpdateBatteryDataType
{
    uint16_t    bat_voltage_single;
    int16_t     bat_temp;
    uint8_t     bat_balance_status;
}UpdateBatteryDataType_t;

// BMS向数据中心同步数据
typedef struct BMS_Data
{
    uint16_t bat_voltage_total;    // 电池总电压(单位：0.1V)
    uint8_t bat_capiaity;    // 电池容量(0~100)
    uint8_t bat_health;      // 电池健康状况(0~100)
    uint16_t bat_charge_current;    //电池充电电流
    uint16_t bat_discharge_current; //电池放电电流
    uint16_t charge_time;    // 预计充电时间(单位：min)
    uint16_t discharge_time; // 预计放电时间(单位：min)
    uint16_t abnormal_alarm; // 异常报警
    uint16_t bat_line_open1;              // 电压采集线 1~16 开路标志
    uint16_t bat_line_open2;              // 电压采集线 17~32 开路标志
    uint16_t temp_line_open1;             // 温度采集线 1~16 开路标志
    uint16_t temp_line_open2;             // 温度采集线 17~32 开路标志
    uint16_t insulation_resistance_Rp;   // 正端绝缘电阻
    uint16_t insulation_resistance_Rn;   // 负端绝缘电阻
    uint8_t bat_num;         // 电池数量
    UpdateBatteryDataType_t bat_data[32];
}BMS_Data_t;
#pragma pack()

// 电流电压校准拟合参数
typedef struct Parameter_Fitting
{
    float a;                            // 比例系数
    float b;                            // 漂移系数
    uint16_t ZeroDrift;                 // 零点漂移 充电时，采样值低于漂移值; 放电时，采样值高于漂移值
}Parameter_Fitting_t;

//功率板设置参数
typedef struct Power_Board_Parameter
{
    uint16_t    OverChargingThreshold;      // 充电过流阈值
    uint16_t    OverDischargingThreshold;   // 放电过流阈值
    Parameter_Fitting_t ChargingFitting;    // 充电电流拟合参数
    Parameter_Fitting_t DisChargingFitting; // 放电电流参数拟合
}Power_Board_Parameter_t;

// 上位机设置参数
typedef struct Modbus_Register_Parameter
{
    uint16_t    MaintenanceDischargeThreshold;  // 维护放电截止电压
}Modbus_Register_Parameter_t;

// 设备运行参数

typedef struct Device_Running_Parameter
{
    uint16_t    BoardSoftwareVersion;       // 控制板软件版本
    uint16_t    BMSSoftware;                // BMS软件版本
    uint16_t    ACBoardSoftware;            // AC控制板软件版本
    uint16_t    HardwareVersion;            // 硬件版本

    uint16_t    CurrentSampleValue;         // 电流采样值
    uint8_t     FullCapFlag;                // 电池满电标志

    BMS_Status_e    BMSStatus;          // BMS 状态
    rt_tick_t   GatewayTick;     // 网关状态
}Device_Running_Parameter_t;

// 设备需要进行保存的参数
typedef struct Device_Saving_Parameter
{
    uint32_t                    DeviceNumber;           // 设备编号
    uint32_t                    GatewayBaudrate;        // 网关通讯波特率
    uint32_t                    DebugBaudrate;          // 调试口波特率
    uint16_t                    GatewayAddress;         // 网关Modbus地址
    uint16_t                    DeviceCatagory;         // 设备类型
    Power_Board_Parameter_t     PowerBoardSetting;      // 功率板参数设置
    Modbus_Register_Parameter_t ModbusSetting;          // 上位机参数设置

    uint16_t                    ParameterCRC;           // 参数校验位
}Device_Saving_Parameter_t;


/* WatchDog 事件*/
#define WATCHDOG_MAIN_CONTROL_EVENT         (0x0001 << 0)               // 主控程序运行正常
#define WATCHDOG_BMS_EVENT                  (0x0001 << 1)               // BMS程序运行正常
#define WATCHDOG_SCREEN_EVENT               (0x0001 << 2)               // 显示屏程序运行正常
#define WATCHDOG_MODBUS_EVENT               (0x0001 << 3)               // MODBUS程序运行正常
#define WATCHDOG_INTERPRETE_EVENT           (0x0001 << 4)               // 中断事件处理线程

#define WATCHDOG_ALL_EVENTS                 (WATCHDOG_MAIN_CONTROL_EVENT | WATCHDOG_BMS_EVENT | WATCHDOG_SCREEN_EVENT | WATCHDOG_INTERPRETE_EVENT)

/* 中断事件 */
#define INTERRUPT_IR_K1_EVENT                (0x0001 << 0)               // 红外遥控输入线检测       DEL
#define INTERRUPT_IR_K2_EVENT                (0x0001 << 1)               // ADD
#define INTERRUPT_IR_K3_EVENT                (0x0001 << 2)               // FUN
#define INTERRUPT_IR_K4_EVENT                (0x0001 << 3)               // S1
#define INTERRUPT_IR_K5_EVENT                (0x0001 << 4)               // S2
#define INTERRUPT_MC_ENABLE_EVENT            (0x0001 << 5)               // 开启维护放电
#define INTERRUPT_MC_DISABLE_EVENT           (0x0001 << 6)               // 关闭维护放电
#define INTERRUPT_WK2124_RECV_EVENT          (0x0001 << 7)               // WK2124收到数据


#define INTERRUPT_ALL_EVENT                  (INTERRUPT_IR_K1_EVENT | INTERRUPT_IR_K2_EVENT | INTERRUPT_IR_K3_EVENT | INTERRUPT_IR_K4_EVENT | INTERRUPT_IR_K5_EVENT |\
                                              INTERRUPT_MC_ENABLE_EVENT | INTERRUPT_MC_DISABLE_EVENT | INTERRUPT_WK2124_RECV_EVENT)

/* 按键中断重映射 */
#define REMOTE_KEY_DEL_EVENT                    (0x0001 << 0)
#define REMOTE_KEY_ADD_EVENT                    (0x0001 << 1)
#define REMOTE_KEY_FUNC_EVENT                   (0x0001 << 2)
#define REMOTE_KEY_S1_EVENT                     (0x0001 << 3)
#define REMOTE_KEY_S2_EVENT                     (0x0001 << 4)

#define REMOTE_KEY_ALL_EVENT                    (REMOTE_KEY_FUNC_EVENT | REMOTE_KEY_DEL_EVENT | REMOTE_KEY_ADD_EVENT | REMOTE_KEY_S1_EVENT | REMOTE_KEY_S2_EVENT)


/* 数据同步事件 */
#define SYNCH_MAIN_CONTROL_EVENT            (0x0001 << 0)               // 主控程序数据更新
#define SYNCH_BMS_EVENT                     (0x0001 << 1)               // BMS程序数据更新
#define SYNCH_SLOT_EVENT                    (0x0001 << 2)               // 本安输出槽数据同步完成
#define SYNCH_SLOT_CONTROL_EVENT            (0x0001 << 3)               // 本安输出控制脚
#define SYNCH_ACB_RECV_EVENT                (0x0001 << 4)               // 接收到AC板数据
#define SYNCH_ACB_AC_SW_ENABLE_EVENT        (0x0001 << 5)               // AC板交流控制开关打开
#define SYNCH_ACB_AC_SW_DISABLE_EVENT       (0x0001 << 6)               // AC板交流控制开关关闭
#define SYNCH_ACB_OUTPUT_CONTROL_EVENT      (0x0001 << 7)               // AC 交流输出控制
#define SYNCH_ACB_POLL_DATA_EVENT           (0x0001 << 8)               // AC定时轮询数据
#define SYNCH_ACB_COMMUNICATION_TIMEOUT_EVENT (0x0001 << 9)               // AC板通讯超时
#define SYNCH_ACB_CONTROL_RECV_EVENT        (0x0001 << 10)              // 接收到AC板控制状态的变化
#define SYNCH_INVERTER_EVENT                (0x0001 << 11)              // 逆变器数据更新
#define SYNCH_ACB_CHARGER_ENABLE_EVENT      (0x0001 << 12)              // 充电器控制使能
#define SYNCH_ACB_CHARGER_DISABLE_EVENT     (0x0001 << 13)              // 充电器控制禁止

#define SYNCH_ALL_EVENT                     (SYNCH_MAIN_CONTROL_EVENT | SYNCH_BMS_EVENT | SYNCH_SLOT_EVENT | SYNCH_ACB_RECV_EVENT | SYNCH_INVERTER_EVENT)

/* 设备状态事件 */
#define DEVICE_STATUS_NORMAL_EVENT          (0x0001 << 0)               // 设备正常状态
#define DEVICE_STATUS_CHARGING_EVENT        (0x0001 << 1)               // 设备充电状态
#define DEVICE_STATUS_DISCHARGING_EVENT     (0x0001 << 2)               // 设备放电状态
#define DEVICE_STATUS_MAINTAIN_EVENT        (0x0001 << 3)               // 设备维护放电状态
#define DEVICE_STATUS_AC_DISCONN_EVENT      (0x0001 << 4)               // 外部交流断开
#define DEVICE_STATUS_AC_CONN_EVENT         (0x0001 << 5)               // 外部交流接入


/* BMS状态事件 */
#define BMS_STATUS_NORMAL_EVENT             (0x0001 << 0)               // BMS 正常状态事件
#define BMS_STATUS_ABNORMAL_EVENT           (0x0001 << 1)               // BMS 异常状态事件

/* MODBUS控制事件 */
#define MODBUS_CONTROL_UPDATE_EVENT                 (0x0001 << 0)               // MODBUS 控制数据更新
#define MODBUS_CONTROL_MC_ENABLE_EVENT              (0x0001 << 1)               // MODBUS 开启维护放电
#define MODBUS_CONTROL_MC_DISABLE_EVENT             (0x0001 << 2)               // MODBUS 关闭维护放电
#define MODBUS_CONTROL_OUTPUT_ENABLE_EVENT          (0x0001 << 3)               // MODBUS 开启对外输出
#define MODBUS_CONTROL_OUTPUT_DISABLE_EVENT         (0x0001 << 4)               // MODBUS 关闭对外输出
#define MODBUS_CONTROL_MAIN_OTA_EVENT               (0x0001 << 5)               // 控制板远程升级
#define MODBUS_CONTROL_BMS_OTA_EVENT                (0x0001 << 6)               // BMS板进行远程升级
#define MODBUS_CONTROL_ADDRESS_EVENT                (0x0001 << 7)               // MODBUS 修改本地地址
#define MODBUS_CONTROL_DISCHARGING_THRESHOLD_EVENT  (0x0001 << 8)               // MODBUS 修改放电截止电压
#define MODBUS_CONTROL_BATTERY_CHARGE_ENABLE        (0x0001 << 9)               // MODBUS 使能电池充电
#define MODBUS_CONTROL_BATTERY_CHARGE_DISABLE       (0x0001 << 10)              // MODBUS 禁止电池充电
#define MODBUS_CONTROL_BATTERY_DISCHARGE_ENABLE     (0x0001 << 11)               // MODBUS 使能电池充电
#define MODBUS_CONTROL_BATTERY_DISCHARGE_DISABLE    (0x0001 << 12)              // MODBUS 禁止电池充电
#define MODBUS_CONTROL_AC_OUTPUT_CONTROL            (0x0001 << 13)               // MODBUS 修改放电截止电压
#define MODBUS_CONTROL_SLOT_CONTROL_EVENT           (0x0001 << 14)              // modbus 修改控制安全栅输出
#define MODBUS_CONTROL_BAUDRATE_EVENT               (0x0001 << 15)              // MODBUS 修改波特率

#define MODBUS_REGISTER_INVERTER_UPDATE             (0x0001 << 26)              // 更新逆变器数据到Modbus寄存器
#define MODBUS_REGISTER_SLOT_UPDATE                 (0x0001 << 27)              // 更新 modbus寄存器中的值 AC板
#define MODBUS_UPPER_POLL_DATA_EVENT                (0x0001 << 28)              // Modbus 收到上位机指令
#define MODBUS_REGISTER_BMS_UPDATE                  (0x0001 << 29)              // 更新 modbus寄存器中的值 BMS
#define MODBUS_REGISTER_PBI_UPDATE                  (0x0001 << 30)              // 更新 modbus寄存器中的值 PBI
#define MODBUS_REGISTER_ACB_UPDATE                  (0x0001 << 31)              // 更新 modbus寄存器中的值 AC板

#define MODBUS_REIGSTER_UPDATE_EVENT                (MODBUS_REGISTER_SLOT_UPDATE | MODBUS_UPPER_POLL_DATA_EVENT | MODBUS_REGISTER_BMS_UPDATE | MODBUS_REGISTER_PBI_UPDATE |\
                                                     MODBUS_REGISTER_ACB_UPDATE | MODBUS_REGISTER_INVERTER_UPDATE | MODBUS_CONTROL_MAIN_OTA_EVENT | MODBUS_CONTROL_BMS_OTA_EVENT |\
                                                     MODBUS_CONTROL_BAUDRATE_EVENT)

#define VIRTUAL_SERIAL0_RECIEVE_EVENT       (0X0001 << 0)               // 虚拟串口0接收空闲中断
#define VIRTUAL_SERIAL1_RECIEVE_EVENT       (0X0001 << 1)               // 虚拟串口1接收空闲中断
#define VIRTUAL_SERIAL2_RECIEVE_EVENT       (0X0001 << 2)               // 虚拟串口2接收空闲中断
#define VIRTUAL_SERIAL3_RECIEVE_EVENT       (0X0001 << 3)               // 虚拟串口3接收空闲中断
#define VIRTUAL_SERIAL4_RECIEVE_EVENT       (0X0001 << 4)               // 虚拟串口4接收空闲中断
#define VIRTUAL_SERIAL5_RECIEVE_EVENT       (0X0001 << 5)               // 虚拟串口5接收空闲中断
#define VIRTUAL_SERIAL6_RECIEVE_EVENT       (0X0001 << 6)               // 虚拟串口6接收空闲中断
#define VIRTUAL_SERIAL7_RECIEVE_EVENT       (0X0001 << 7)               // 虚拟串口7接收空闲中断
#define VIRTUAL_SERIAL_RECIEVE_EVENTS        (VIRTUAL_SERIAL0_RECIEVE_EVENT | VIRTUAL_SERIAL1_RECIEVE_EVENT | VIRTUAL_SERIAL2_RECIEVE_EVENT | VIRTUAL_SERIAL3_RECIEVE_EVENT |\
                                              VIRTUAL_SERIAL4_RECIEVE_EVENT | VIRTUAL_SERIAL5_RECIEVE_EVENT | VIRTUAL_SERIAL6_RECIEVE_EVENT | VIRTUAL_SERIAL7_RECIEVE_EVENT)


typedef struct Device_Event_Parameter
{
    struct rt_event WatchDogEvent;                      // 看门狗事件
    struct rt_event InterruptEvent;                     // 中断响应事件
    struct rt_event InterruptEventAntiShake;            // 中断事件防抖
    struct rt_event SynchDataEvent;                     // 数据同步事件
    struct rt_event DeviceStatusEvent;                  // 设备状态事件
    struct rt_event BMSStatusEvent;                     // BMS状态事件
    struct rt_event ModbusControlEvent;                 // Modbus控制事件
    struct rt_event VirtualSerialEvent;                 // 虚拟串口事件
}Device_Event_Parameter_t;

//整个工程的数据中心，全部的需要交互的数据都从这里面获取
typedef struct Data_Center
{
    Device_Running_Parameter_t  RunningParameter;       // 运行参数
    Device_Saving_Parameter_t   DeviceParameter;        // 设备保存的全部参数
    Power_Board_Data_t          PowerBoardData;         // 功率板采集数据
    Output_Slot_Data_t          OutputSlotData;         // 8路本安输出槽输出电压电流
    BMS_Data_t                  BMSData;                // BMS 数据
    AC_Board_Data_t             ACData;                 // 交流板数据
    AC_Board_Control_t          ACControlData;          // 交流板控制数据
    Inverter_Data_t             InverterData;           // 逆变器数据
    Device_Event_Parameter_t    DeviceEvent;            // 设备事件变量
}Data_Center_t;



/************************************通用算法处理数据结构******************************************************/
#define TEMP_NUM            10
#define EXCLUDE_RANGE       0
/* 用于处理周期采样数据中突变数据，保证数据的平滑性 */
typedef struct
{
    uint16_t DataBuff[TEMP_NUM];         // 测量数据
    uint16_t DataNum;                    // 有多少数据
    uint16_t Buffptr;                    // 数据存放指针
    uint16_t LastValidValue;             // 上一次有效的输出
    uint16_t ErrorCounts;                // 连续错误次数
}SampleBuff;



rt_event_t get_interrupt_event(void);
rt_event_t get_interrupt_anti_shake_event(void);
rt_event_t get_watchdog_event(void);
rt_event_t get_synch_data_event(void);
rt_event_t get_device_status_event(void);
rt_event_t get_bms_status_event(void);
rt_event_t get_modbus_control_event(void);
rt_event_t get_virtual_serial_event(void);
Power_Board_Parameter_t *get_power_baord_setting(void);
Data_Center_t *get_data_center_info(void);
Output_Slot_Data_t *get_slot_data(void);


rt_err_t set_alarm_state(Power_Board_Alarm_t Alarm);
rt_err_t reset_alarm_state(Power_Board_Alarm_t Alarm);
rt_err_t manaul_reset_alarm_state(Power_Board_Alarm_t Alarm);

void save_device_parameter(void);
void power_off(void);
/************************************数据处理算法调用***************************************************/
void gaussian_filter(uint16_t  *data, uint16_t data_len);
void bubble_sortArray(uint16_t *arr, int size);
uint16_t crc_cumulative_sum(const void *Data, uint16_t size);
void mem_printfx(const char* p_title, uint8_t* p_mem, unsigned int size);
uint16_t arry_abnormal_value(uint16_t value, SampleBuff* Buff);
void _init_sample_buff(SampleBuff *Buff);
#endif /* APPLICATIONS_GLOBAL_H_ */
