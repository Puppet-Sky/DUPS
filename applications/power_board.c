/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-20     18197       the first version
 */
#define DBG_TAG "PowB"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include <rtthread.h>
#include "stm32f1xx_hal.h"
#include "global.h"
#include "board.h"
#include "drv_pin.h"
#include "power_board.h"
#include "output_slot.h"

#pragma pack(1)
typedef struct Power_Baord_Info
{
    unsigned int ACInputStatus : 1;              // 交流输入状态
    unsigned int ACInputEnable : 1;              //交流输入控制状态

    unsigned int ChargeEnable   : 1;             // 充电开关使能
    unsigned int DischargEnable : 1;             // 安全栅输入使能

    unsigned int ChargeProetctStatus : 1;        // 充电硬件保护开关状态
    unsigned int ChargeProtectReset  : 1;        // 充电硬件保护复位

    unsigned int OverCharging : 1;               // 充电过流标志
    unsigned int OverDischarging : 1;            // 放电过流标志

    unsigned int DischargeProetctStatus : 1;        // 放电硬件保护开关状态
    unsigned int DischargeProtectReset  : 1;        // 放电硬件保护复位

    unsigned int MaintainDischargeFlag : 1;          // 维护放电标志

    unsigned int CurrentUpdateFlag : 1;              // 电流更新标志
    unsigned int DeviceStatusFlag : 1;               // 设备状态更新标志

    Power_Board_e DeviceStatus;             // 设备状态
    int BMSStatus;                          // BMS状态

    uint32_t ChargeControlFlag;             // 充电开关控制标志
    uint32_t DischargeControlFlag;          // 放电开关控制标志

    uint16_t SampleValue;                   // 电流采样值
    uint16_t ChargeCurrent;                 // 充电电流
    uint16_t DischargeCurrent;              // 放电电流

    struct Power_Board_Alarm AlarmStatus[ALARM_ALL];   //所有的报警状态
}Power_Baord_Info_t;
#pragma pack()

Power_Baord_Info_t PowerBaordInfo;

Power_Board_e get_power_board_status(void){return PowerBaordInfo.DeviceStatus;}
FlagStatus    get_maintain_discharge_flag(void)
{
    if(PowerBaordInfo.MaintainDischargeFlag == SET)
        return SET;
    else
        return RESET;
}

/**
 * 控制充电机开关
 * @param State
 */
void charger_control(FunctionalState State)
{

}

/**
 * 控制逆变器开关
 * @param State
 */
void inverter_control(FunctionalState State)
{

}

void __exter_pin_control(void)
{
    gpio_write_output(CHARGE_CONTROL, PowerBaordInfo.ChargeEnable);
    gpio_write_output(BAT_CONTROL, PowerBaordInfo.DischargEnable);

    charger_control(PowerBaordInfo.ChargeEnable);
    inverter_control(PowerBaordInfo.DischargEnable);
}

#define ALARAM_SETTING_MAPPING(x, y)    \
        {\
                .TriggerTimes = 0,\
                .PermitTimes = x,\
                .AlarmFlag = ALARM_UNSET,\
                .PermitTimeout = y,\
                .TriggerTimestamp = 0,\
                .FirstTriggerTime = 0\
        }

struct Power_Board_Alarm DEFAULT_SETTING[ALARM_ALL] = {
        ALARAM_SETTING_MAPPING(3, 60000),           // 充电过流
        ALARAM_SETTING_MAPPING(1, 60000),           // BMS充电保护
        ALARAM_SETTING_MAPPING(1, 60000),           // 充电保护失效
        ALARAM_SETTING_MAPPING(60, 60000),          // 低电量报警
        ALARAM_SETTING_MAPPING(3, 60000),           // 放电过流
        ALARAM_SETTING_MAPPING(1, 60000),           // BMS放电保护
        ALARAM_SETTING_MAPPING(1, 60000),           // 放电保护失效
        ALARAM_SETTING_MAPPING(3, 60000),           // 电池过温
        ALARAM_SETTING_MAPPING(3, 60000),           // 电池欠温
        ALARAM_SETTING_MAPPING(3, 60000),           // 温度采集线开路
        ALARAM_SETTING_MAPPING(3, 60000),           // 电压采集线开路
        ALARAM_SETTING_MAPPING(1, 60000),           // 输出短路
        ALARAM_SETTING_MAPPING(3, 60000)            // BMS通讯故障
};

// 初始化功率板结构体
void __init_power_board(void)
{
    PowerBaordInfo.ACInputEnable    = ENABLE;
    PowerBaordInfo.ChargeEnable     = ENABLE;
    PowerBaordInfo.DischargEnable   = ENABLE;
    PowerBaordInfo.ChargeProtectReset = DISABLE;
    PowerBaordInfo.DischargeProtectReset = DISABLE;
    PowerBaordInfo.ChargeControlFlag = 0;
    PowerBaordInfo.DischargeControlFlag = 0;            // 将控制标志位置位后，执行对应的引脚控制
    // 初始化本安输出槽
    slot_init();

    rt_memset(PowerBaordInfo.AlarmStatus, 0, sizeof(PowerBaordInfo.AlarmStatus));

    __exter_pin_control();

    for (int i  = 0; i < ALARM_ALL; i++ )
    {
        PowerBaordInfo.AlarmStatus[i] = DEFAULT_SETTING[i];
    }

}

// 初始化adc采集功能
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;
uint16_t ADCSampleBuff[ADC_SAMPLE_COUNT] = {0};
uint8_t dma_compelte_flag = 0;      // DMA 传输完成标志位

void __init_adc_dma(void)
{}

void __init_adc_sample(void)
{}

void DMA1_Channel1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_adc1);
}


/***************************************************************************************/
/**
 * @brief 将采集到的AD数据转换成实际电流值
 * @param value AD采样数据
 */
void adc_value_convert_to_VC(uint16_t value)
{
    // 获取参数
    Power_Board_Parameter_t *Setting = &get_data_center_info()->DeviceParameter.PowerBoardSetting;

    if(value > Setting->DisChargingFitting.ZeroDrift) //放电
    {
        float a = Setting->DisChargingFitting.a;
        float b  = Setting->DisChargingFitting.b;
        PowerBaordInfo.DischargeCurrent = (uint16_t)(a * (value - Setting->DisChargingFitting.ZeroDrift));
        PowerBaordInfo.ChargeCurrent = 0;
        UNUSED(b);
    }
    else if(value < Setting->ChargingFitting.ZeroDrift)// 充电
    {
        float a = Setting->ChargingFitting.a;
        float b  = Setting->ChargingFitting.b;
        PowerBaordInfo.DischargeCurrent = 0;
        PowerBaordInfo.ChargeCurrent = (uint16_t)(a * (value - Setting->ChargingFitting.ZeroDrift));
        UNUSED(b);
    }
    else
    {
        PowerBaordInfo.DischargeCurrent = 0;
        PowerBaordInfo.ChargeCurrent = 0;
    }

    PowerBaordInfo.SampleValue = value;
    PowerBaordInfo.CurrentUpdateFlag = SET;
}

void adc_handle(void)              // 处理adc采样数据
{}

rt_err_t power_board_alarm_state_update(ALARM_e AlarmID, Alarm_Flag_e Flag)
{
    rt_err_t Result;
    switch(Flag)
    {
        case ALARM_UNSET:
            Result = reset_alarm_state(&PowerBaordInfo.AlarmStatus[AlarmID]);
            break;
        case ALARM_SET:
            Result = set_alarm_state(&PowerBaordInfo.AlarmStatus[AlarmID]);
            break;
        case ALARM_SET_LOCK:
            return RT_EOK;

        // 强制消警
        case ALARM_CLEAR_FORCE:
            Result = manaul_reset_alarm_state(&PowerBaordInfo.AlarmStatus[AlarmID]);
            break;
    }

    if(Result != RT_EOK)
        return RT_ERROR;

    // 设置标志位
    if(AlarmID <= ALARM_BMS_CHARGE_PROTECT_FAIL)
       (Flag == ALARM_SET) ? SET_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID))
                           : CLEAR_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID));

    else if(AlarmID <= ALARM_BMS_DISCHARGE_PROTECT_FAIL)
        (Flag == ALARM_SET) ? SET_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID))
                            : CLEAR_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID));

    else
    {
        if(Flag == ALARM_SET)
        {
            SET_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID));
            SET_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID));
        }
        else if(Flag == ALARM_UNSET || Flag == ALARM_CLEAR_FORCE)
        {
            CLEAR_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID));
            CLEAR_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID));
        }
    }

    return RT_EOK;
}

void event_interrupt_handle(void)
{

}

// 状态机为 NORMAL时的状态切换函数
#define IS_MAINTAIN_DISCHARGE_SET()             (PowerBaordInfo.MaintainDischargeFlag == SET)       // 是否设置维护放电
#define IS_CHARGE_CONTROL_ENABLE()              (PowerBaordInfo.ChargeControlFlag == 0)             // 是否允许打开充电开关
#define IS_DISCHARGE_CONTROL_ENABLE()           (PowerBaordInfo.DischargeControlFlag == 0)          // 是否允许打开放电开关
#define IS_AC_INPUT_ENABLE()                    (PowerBaordInfo.ACInputStatus == SET)               // 是否有外部交流输入


void power_baord_state_normal_transform(void)
{
    Power_Board_e OldStatus = PowerBaordInfo.DeviceStatus;

    // 充放电开关都禁止打开
    if(!IS_DISCHARGE_CONTROL_ENABLE() && !IS_CHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_BATTERY_ERROR;
        PowerBaordInfo.ACInputEnable = SET;
        PowerBaordInfo.ChargeEnable = RESET;
        PowerBaordInfo.DischargEnable = RESET;
        return;
    }

    // 维护放电状态， 不用再判断是否是充电异常状态
    if(IS_MAINTAIN_DISCHARGE_SET() && IS_DISCHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_MAINTAIN_DISCHARGE;
        PowerBaordInfo.ACInputEnable = RESET;
        PowerBaordInfo.ChargeEnable = RESET;
        PowerBaordInfo.DischargEnable = SET;
        return;
    }

    // 无外部交流，允许电池输出
    else if(!IS_AC_INPUT_ENABLE() && IS_DISCHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_DISCHARG;
        PowerBaordInfo.ACInputEnable = SET;
        PowerBaordInfo.ChargeEnable = SET;
        PowerBaordInfo.DischargEnable = SET;
    }
    // 有充电电流
    else if(PowerBaordInfo.ChargeCurrent > 100)
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGE;
        PowerBaordInfo.ACInputEnable = SET;
        PowerBaordInfo.ChargeEnable = SET;
        PowerBaordInfo.DischargEnable = SET;
    }
    else
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_NORMAL;
        PowerBaordInfo.ACInputEnable = SET;
        PowerBaordInfo.ChargeEnable = SET;
        PowerBaordInfo.DischargEnable = SET;
    }


    if(!IS_CHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGING_ALARM;
        PowerBaordInfo.ChargeEnable = RESET;
    }

    if(!IS_DISCHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_DISCHARGING_ALARM;
        PowerBaordInfo.DischargEnable = RESET;
    }

    __exter_pin_control();

    if(OldStatus != PowerBaordInfo.DeviceStatus)
        PowerBaordInfo.DeviceStatusFlag = SET;
}

void update_device_status_handle(void)
{
    power_baord_state_normal_transform();
}

void pintf_board_info(void)
{
    rt_kprintf("\n\n==========================================================>\r\n");
    LOG_D("Device Status: %d", PowerBaordInfo.DeviceStatus);
    LOG_D("ACInputStatus: %s", IS_AC_INPUT_ENABLE()?"SET":"RESET");
//    LOG_D("ACInputStatus: %u", PowerBaordInfo.ACInputStatus);
    LOG_D("ChargeEnable:  %s", (PowerBaordInfo.ChargeEnable == SET)?"SET":"RESET");
    LOG_D("DischargEnable:%s", (PowerBaordInfo.DischargEnable == SET)?"SET":"RESET");
    LOG_D("ChargeControlFlag : 0x%04X,      DischargeControlFlag: 0x%04X", PowerBaordInfo.ChargeControlFlag, PowerBaordInfo.DischargeControlFlag);
    LOG_D("ChargeCurrent: %d, DischargeCurrent: %d", PowerBaordInfo.ChargeCurrent, PowerBaordInfo.DischargeCurrent);
}

void synch_power_board_to_data_center(void)
{
    // 数据进行同步到DataCenter
    if(PowerBaordInfo.CurrentUpdateFlag == SET || PowerBaordInfo.DeviceStatusFlag == SET)
    {
        rt_event_t Event = get_synch_data_event();

        Power_Board_Data_t *Data = &get_data_center_info()->PowerBoardData;
        Device_Running_Parameter_t *RunningData = &get_data_center_info()->RunningParameter;

        Data->ChargingCurrent = PowerBaordInfo.ChargeCurrent;
        Data->DischargingCurrent = PowerBaordInfo.DischargeCurrent;
        Data->DeviceStatus = PowerBaordInfo.DeviceStatus;
        Data->OverChargeFlag = PowerBaordInfo.OverCharging;
        Data->OverDisachargeFlag = PowerBaordInfo.OverDischarging;
        Data->ControlFlag = (PowerBaordInfo.DischargeControlFlag | PowerBaordInfo.ChargeControlFlag);

        RunningData->CurrentSampleValue = PowerBaordInfo.SampleValue;

        // 送同步事件
        rt_event_send(Event, SYNCH_MAIN_CONTROL_EVENT);

        PowerBaordInfo.CurrentUpdateFlag = RESET;
        PowerBaordInfo.DeviceStatusFlag  = RESET;
    }
}

/**
 * @brief 处理ADC采集数据
 */
void _adc_task(void)
{
    static rt_tick_t PBAdcTick = 0;        // 记录ADC线程时间戳

    // 100ms 处理一次ADC 采集
    if(rt_tick_get() - PBAdcTick > 100)
    {
        // 处理充电放电电流数据
        adc_handle();
        PBAdcTick = rt_tick_get();
    }
}

/**
 * 处理中断以及实时状态更新
 */
void _update_task(void)
{
    // 更新状态标志位
    event_interrupt_handle();

    // 更新数据到数据中心
    synch_power_board_to_data_center();

    // 切换设备状态
    update_device_status_handle();
}

/**
 * 处理8路安全栅输出槽
 */
void _slot_task(void)
{
    static rt_tick_t PBUpdateTick = 0;     // 记录设备信息更新时间戳
    if(rt_tick_get() - PBUpdateTick > 500)
    {
        // 500 ms 读取一次输出槽信息
        slot_read();

        PBUpdateTick = rt_tick_get();
    }
}

/**
 * @brief 打印日志信息
 */
void _pirnt_log(void)
{
    static rt_tick_t PrintTick = 0;        // 打印信息时间戳

    //  打印状态信息
    if(rt_tick_get() - PrintTick > 1000)
    {
        pintf_board_info();
        PrintTick = rt_tick_get();
    }
}

void PB_thread_entry(void *parameter)
{
    rt_event_t SendEvent = get_watchdog_event();

    __init_power_board();
    __init_adc_sample();

    while(1)
    {
        // 100ms 处理一次
        _adc_task();

        // 实时处理
        _update_task();

        // 500ms 处理一次安全栅输出
        _slot_task();

        // 1000ms 打印日志
        _pirnt_log();

        rt_event_send(SendEvent, WATCHDOG_MAIN_CONTROL_EVENT);
        rt_thread_delay(10);
    }
}


uint8_t PBThreadStack[PB_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread pb_thread;
static int pb_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&pb_thread, "PB", PB_thread_entry, RT_NULL, PBThreadStack,
    PB_THREAD_STACK_SIZE, PB_THREAD_PRIORITY, PB_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", pb_thread.name);
        rt_thread_startup(&pb_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(pb_thread_init);


