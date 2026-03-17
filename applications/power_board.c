/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-20     18197       the first version
 */
#include "stm32f1xx.h"
#include <stdint.h>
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
#include <math.h>

#pragma pack(1)
typedef struct Power_Baord_Info
{
    unsigned int ACInputStatus :1;              // 交流输入状态
    unsigned int ACInputEnable :1;              // 交流输入控制状态
    unsigned int HisACInputEnbale :1;           // 历史交流输入控制状态

    unsigned int ChargerErrorFlag :1;           // 充电器故障标志, 当充电器故障时，设置为1，当充电器故障解除时，设置为0
    unsigned int ChargerControl :1;             // 充电器控制状态
    unsigned int HisChargerControl :1;          // 历史充电器控制状态

    unsigned int ChargeEnable :1;               // 充电开关使能
    unsigned int DischargEnable :1;             // 放电开关使能

    unsigned int HisChargeEnable :1;            // 历史充电开关使能，当两个状态不一致才执行动作
    unsigned int HisDischargEnable :1;          // 历史放电开关使能，当两个状态不一致才执行动作

    unsigned int ModbusChargeControl :1;        // 上位机控制充电
    unsigned int ModbusDischargeControl :1;     // 上位机控制放电

    unsigned int InsulationFaultIn :1;            // 输入绝缘故障标志
    unsigned int InsulationFaultOut :1;           // 输出绝缘故障标志

    unsigned int OverCharging :1;               // 充电过流标志
    unsigned int OverDischarging :1;            // 放电过流标志

    unsigned int MaintainDischargeFlag :1;          // 维护放电标志
    unsigned int ACSwitchStatus :1;                 // 外部开关状态

    unsigned int TempUpdateFlag :1;              // 温度更新标志
    unsigned int DeviceStatusFlag :1;               // 设备状态更新标志
    unsigned int PoweronDelayFlag : 1;              // 设备上电延时初始化标志

    Power_Board_e DeviceStatus;             // 设备状态
    int BMSStatus;                          // BMS状态

    rt_tick_t FloatChargeTick;              // 浮充状态计时器
    rt_tick_t ChargerErrorTick;             // 充电器故障计时器
    uint16_t ChargerErrorCount;             // 充电器连续故障计数

    uint32_t ChargeControlFlag;             // 充电开关控制标志
    uint32_t DischargeControlFlag;          // 放电开关控制标志

    uint16_t TempSampleValue[4];            // 温度AD采样值
    uint16_t TempratureValue[4];            // 主板温度
    uint16_t ChargeCurrent;                 // 充电电流
    uint16_t DischargeCurrent;              // 放电电流

    struct Power_Board_Alarm AlarmStatus[ALARM_ALL];   //所有的报警状态
} Power_Baord_Info_t;
#pragma pack()

#define IS_MAINTAIN_DISCHARGE_SET()             (PowerBaordInfo.MaintainDischargeFlag == SET)       // 是否设置维护放电
#define IS_CHARGE_CONTROL_ENABLE()              (PowerBaordInfo.ChargeControlFlag == 0)             // 是否允许打开充电开关
#define IS_DISCHARGE_CONTROL_ENABLE()           (PowerBaordInfo.DischargeControlFlag == 0)          // 是否允许打开放电开关
#define IS_AC_INPUT_ENABLE()                    (PowerBaordInfo.ACInputStatus == SET)               // 是否有外部交流输入
#define IS_BATTERY_FULL_SET()                   (get_data_center_info()->RunningParameter.FullCapFlag == SET) // 电池是否满电


Power_Baord_Info_t PowerBaordInfo;
struct rt_timer TempSampleTimer;
SampleBuff TempData[ADC1_CHANNEL_CNT];

void temprature_sample_func(void *parameter);

Power_Board_e get_power_board_status(void)
{
    return PowerBaordInfo.DeviceStatus;
}
FlagStatus get_maintain_discharge_flag(void)
{
    if (PowerBaordInfo.MaintainDischargeFlag == SET)
        return SET;
    else
        return RESET;
}

void update_acb_acstatus(uint8_t Flag1, uint8_t Flag2)
{
    PowerBaordInfo.ACInputStatus = Flag1;
    PowerBaordInfo.ACInputEnable = Flag2;
}

/**
 * 控制充电机开关
 * @param State
 */
struct rt_timer ChargeControlTimer;
void charge_control_timeout_func(void *parameter)
{
    if(PowerBaordInfo.ChargeEnable == ENABLE)
        ENABLE_BATTERY_CHARGING();
    else
        DISABLE_CHAGRE_PRE_CONTROL();
}

void charger_control(FunctionalState State)
{
    rt_tick_t TimeoutTick;
    if(State == PowerBaordInfo.HisChargeEnable)
        return;

    if(PowerBaordInfo.ChargeEnable == ENABLE && PowerBaordInfo.ChargeControlFlag == 0 && PowerBaordInfo.ModbusChargeControl == ENABLE && !IS_BATTERY_FULL_SET())
    {
        TimeoutTick = 5000;
        ENABLE_CHARGE_PRE_CONTROL();
    }
    else
    {
        TimeoutTick = 5000;
        DISABLE_BATTERY_CHARGING();
    }

    rt_timer_stop(&ChargeControlTimer);
    rt_timer_control(&ChargeControlTimer, RT_TIMER_CTRL_SET_TIME, &TimeoutTick);

    if(rt_timer_control(&ChargeControlTimer, RT_TIMER_CTRL_GET_STATE, &TimeoutTick) == RT_EOK)
    {
        if(TimeoutTick == RT_TIMER_FLAG_DEACTIVATED)
            rt_timer_start(&ChargeControlTimer);
    }

    PowerBaordInfo.HisChargeEnable = State;
}

/**
 * 控制逆变器开关, 电池输出控制
 * @param State
 */
struct rt_timer BatteryControlTimer;

// 电池开关延迟控制
void battery_timeout_func(void *parameter)
{
    if(PowerBaordInfo.DischargEnable == ENABLE)
    {
        ENABLE_BATTERY_OUTPUT();

        // 需要延迟打开
        ENABLE_INVERTER_OUTPUT();
    }
    else
    {

        DISABLE_PRECHARGE_CONTROL();
        DISABLE_INVERTER_OUTPUT();
    }

}

void inverter_control(FunctionalState State)
{
    rt_tick_t   TimeoutTick;
    if(State == PowerBaordInfo.HisDischargEnable)
        return;

    if(PowerBaordInfo.DischargEnable == ENABLE && PowerBaordInfo.ChargeControlFlag == 0 && PowerBaordInfo.ModbusDischargeControl == ENABLE)
    {
        TimeoutTick = 5000;

        ENABLE_PRECHARGE_CONTROL();

        rt_timer_stop(&BatteryControlTimer);
        rt_timer_control(&BatteryControlTimer, RT_TIMER_CTRL_SET_TIME, &TimeoutTick);

        if(rt_timer_control(&BatteryControlTimer, RT_TIMER_CTRL_GET_STATE, &TimeoutTick) == RT_EOK)
        {
            if(TimeoutTick == RT_TIMER_FLAG_DEACTIVATED)
                rt_timer_start(&BatteryControlTimer);
        }
    }
    else
    {
        TimeoutTick = 2500;
        DISABLE_BATTERY_OUTPUT();

        // 停止前一阶段
        rt_timer_stop(&BatteryControlTimer);

        rt_timer_control(&BatteryControlTimer, RT_TIMER_CTRL_SET_TIME, &TimeoutTick);

        if(rt_timer_control(&BatteryControlTimer, RT_TIMER_CTRL_GET_STATE, &TimeoutTick) == RT_EOK)
        {
            if(TimeoutTick == RT_TIMER_FLAG_DEACTIVATED)
                rt_timer_start(&BatteryControlTimer);
        }
    }

    PowerBaordInfo.HisDischargEnable = State;
}

void __exter_pin_control(void)
{
    rt_event_t SendEvent = get_synch_data_event();
    charger_control(PowerBaordInfo.ChargeEnable);
    inverter_control(PowerBaordInfo.DischargEnable);

    // 发送交流输入控制
    if(PowerBaordInfo.HisACInputEnbale != PowerBaordInfo.ACInputEnable)
    {
        // 交流切换控制
        AC_Board_Control_t *AC_Data = &get_data_center_info()->ACControlData;
        if(PowerBaordInfo.ACInputEnable == ENABLE)
        {
            AC_Data->ACEnableRequest = SET;
            AC_Data->ACEnableControl = ENABLE;
            rt_event_send(SendEvent, SYNCH_ACB_AC_SW_ENABLE_EVENT);
        }
        else
        {
            AC_Data->ACEnableRequest = SET;
            AC_Data->ACEnableControl = DISABLE;
            rt_event_send(SendEvent, SYNCH_ACB_AC_SW_DISABLE_EVENT);
        }

        PowerBaordInfo.HisACInputEnbale = PowerBaordInfo.ACInputEnable;
    }

    // 发送充电器控制事件
    if(PowerBaordInfo.HisChargerControl != PowerBaordInfo.ChargerControl)
    {
        // 充电器控制
        AC_Board_Control_t *AC_Data = &get_data_center_info()->ACControlData;
        if(PowerBaordInfo.ChargerControl == ENABLE)
        {
            AC_Data->ChargerRequest = SET;
            AC_Data->ChargerControl = ENABLE;
            rt_event_send(SendEvent, SYNCH_ACB_CHARGER_ENABLE_EVENT);
        }
        else
        {
            AC_Data->ChargerRequest = SET;
            AC_Data->ChargerControl = DISABLE;
            rt_event_send(SendEvent, SYNCH_ACB_CHARGER_DISABLE_EVENT);
        }


        PowerBaordInfo.HisChargerControl = PowerBaordInfo.ChargerControl;
    }
}

/**
 * #breif 控制维护放电
 * @param State     ENABLE：使能维护放电；DISABLE：关闭
 * @return
 */
rt_err_t maintainous_discharge_control(FunctionalState State)
{
    if(!IS_FUNCTIONAL_STATE(State))
    {
        LOG_E("maintainous discharge control parameter error");
        return RT_EINVAL;
    }

    // 开启维护放电
    if(ENABLE == State)
    {
        PowerBaordInfo.MaintainDischargeFlag = SET;                          // 打开维护放电
        PowerBaordInfo.ACSwitchStatus = SET;
    }

    // 关闭维护放电
    else
    {
        PowerBaordInfo.MaintainDischargeFlag = RESET;                          // 打开维护放电
        PowerBaordInfo.ACSwitchStatus = RESET;
    }

    return RT_EOK;
}

/**
 * 用于上位机控制维护放电，不会引起外部开关状态切换
 * @param State
 * @return
 */
rt_err_t modbus_maintainous_discharge_control(FunctionalState State)
{
    if(!IS_FUNCTIONAL_STATE(State))
    {
        LOG_E("maintainous discharge control parameter error");
        return RT_EINVAL;
    }

    // 开启维护放电
    if(ENABLE == State)
    {
        PowerBaordInfo.MaintainDischargeFlag = SET;                          // 打开维护放电
    }

    // 关闭维护放电
    else
    {
        PowerBaordInfo.MaintainDischargeFlag = RESET;                          // 打开维护放电
    }

    return RT_EOK;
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
ALARAM_SETTING_MAPPING(10, 60000),           // BMS充电保护
ALARAM_SETTING_MAPPING(10, 60000),           // 充电保护失效
ALARAM_SETTING_MAPPING(60, 60000),          // 低电量报警
ALARAM_SETTING_MAPPING(3, 60000),           // 放电过流
ALARAM_SETTING_MAPPING(10, 60000),           // BMS放电保护
ALARAM_SETTING_MAPPING(10, 60000),          // 设备休眠
ALARAM_SETTING_MAPPING(10, 60000),           // 放电保护失效
ALARAM_SETTING_MAPPING(3, 60000),           // 电池过温
ALARAM_SETTING_MAPPING(3, 60000),           // 电池欠温
ALARAM_SETTING_MAPPING(3, 60000),           // 温度采集线开路
ALARAM_SETTING_MAPPING(3, 60000),           // 电压采集线开路
ALARAM_SETTING_MAPPING(3, 60000),           // 输出短路
ALARAM_SETTING_MAPPING(10, 60000),          // BMS通讯故障
ALARAM_SETTING_MAPPING(10, 60000),          // 充电器故障
ALARAM_SETTING_MAPPING(20, 60000),          // 输入绝缘漏电故障 (增加采样确认)
ALARAM_SETTING_MAPPING(20, 60000)           // 输出绝缘漏电故障 (增加采样确认)
};

// 初始化功率板结构体
void __init_power_board(void)
{
    rt_timer_init(&BatteryControlTimer, "DSGT", battery_timeout_func, RT_NULL, 2000, RT_TIMER_FLAG_ONE_SHOT | RT_TIMER_FLAG_SOFT_TIMER);
    rt_timer_init(&ChargeControlTimer, "DSGT", charge_control_timeout_func, RT_NULL, 2000, RT_TIMER_FLAG_ONE_SHOT | RT_TIMER_FLAG_SOFT_TIMER);

    PowerBaordInfo.ACInputEnable = ENABLE;
    PowerBaordInfo.HisACInputEnbale = ENABLE;
    PowerBaordInfo.ChargerControl = ENABLE;
    PowerBaordInfo.HisChargerControl = ENABLE;
    PowerBaordInfo.ChargeEnable = ENABLE;
    PowerBaordInfo.DischargEnable = ENABLE;
    PowerBaordInfo.HisChargeEnable = DISABLE;
    PowerBaordInfo.HisDischargEnable = DISABLE;
    PowerBaordInfo.ModbusChargeControl = ENABLE;
    PowerBaordInfo.ModbusDischargeControl = ENABLE;
    PowerBaordInfo.PoweronDelayFlag = RESET;
    PowerBaordInfo.ChargeControlFlag = 0;
    PowerBaordInfo.DischargeControlFlag = 0;            // 将控制标志位置位后，执行对应的引脚控制
    PowerBaordInfo.FloatChargeTick = rt_tick_get();
    PowerBaordInfo.ChargerErrorTick = 0;
    // 初始化本安输出槽
//    slot_init();

    rt_memset(PowerBaordInfo.AlarmStatus, 0, sizeof(PowerBaordInfo.AlarmStatus));

    if(gpio_read_input(AC_SW_IN) == GPIO_PIN_SET)
        maintainous_discharge_control(ENABLE);

    __exter_pin_control();

    for (int i = 0; i < ALARM_ALL; i++)
    {
        PowerBaordInfo.AlarmStatus[i] = DEFAULT_SETTING[i];
    }

}

// 初始化adc采集功能
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;
uint16_t ADCConvrtBuff[ADC1_CHANNEL_CNT] = { 0 };                     // ADC DMA传输数据暂存处
uint16_t ADCSampleBuff[ADC1_CHANNEL_CNT][ADC_SAMPLE_COUNT] = { 0 };
uint8_t DMASampleCounts = 0;      // DMA 传输完成计数计数
uint8_t dma_compelte_flag = 0;      // DMA 传输完成标志位

void __init_adc_dma(void)
{
    /* Peripheral clock enable */
    __HAL_RCC_ADC1_CLK_ENABLE()
    ;
    __HAL_RCC_DMA1_CLK_ENABLE()
    ;

    HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);

    /* ADC1 DMA Init */
    /* ADC1 Init */
    hdma_adc1.Instance = DMA1_Channel1;
    hdma_adc1.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_adc1.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma_adc1.Init.Mode = DMA_NORMAL;
    hdma_adc1.Init.Priority = DMA_PRIORITY_MEDIUM;
    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK)
    {
        RT_ASSERT(RT_FALSE);
    }

    __HAL_LINKDMA(&hadc1, DMA_Handle, hdma_adc1);
}

void __init_adc_sample(void)
{
    ADC_ChannelConfTypeDef sConfig = { 0 };

    __HAL_RCC_ADC1_CLK_ENABLE()
    ;

    hadc1.Instance = ADC1;
    hadc1.Init.ScanConvMode = ADC_SCAN_ENABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = ADC1_CHANNEL_CNT;
    if (HAL_ADC_Init(&hadc1) != HAL_OK)
    {
        Error_Handler();
    }

    /** Configure Regular Channel
     */
    sConfig.Channel = ADC_CHANNEL_10;
    sConfig.Rank = ADC_REGULAR_RANK_1;
    sConfig.SamplingTime = ADC_SAMPLETIME_13CYCLES_5;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
    {
        Error_Handler();
    }

    sConfig.Channel = ADC_CHANNEL_11;
    sConfig.Rank = ADC_REGULAR_RANK_2;
    sConfig.SamplingTime = ADC_SAMPLETIME_13CYCLES_5;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
    {
        Error_Handler();
    }

    sConfig.Channel = ADC_CHANNEL_12;
    sConfig.Rank = ADC_REGULAR_RANK_3;
    sConfig.SamplingTime = ADC_SAMPLETIME_13CYCLES_5;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
    {
        Error_Handler();
    }

    sConfig.Channel = ADC_CHANNEL_13;
    sConfig.Rank = ADC_REGULAR_RANK_4;
    sConfig.SamplingTime = ADC_SAMPLETIME_13CYCLES_5;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
    {
        Error_Handler();
    }
    __init_adc_dma();

    if (HAL_OK != HAL_ADCEx_Calibration_Start(&hadc1))
        LOG_E("ADC calibration error\n");

    // 定时采集温度ADC数据
    rt_timer_init(&TempSampleTimer, "CURT", temprature_sample_func, RT_NULL, 10,
            RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
    rt_timer_start(&TempSampleTimer);
}

void DMA1_Channel1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_adc1);
}

/**
 * DMA 传输完成中断回调函数
 * @param hadc
 */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc)
{
    // 将DMA传输的数据传递到采集数据BUFF中
    for (int i = 0; i < ADC1_CHANNEL_CNT; i++)
    {
        ADCSampleBuff[i][DMASampleCounts] = ADCConvrtBuff[i];
    }

    DMASampleCounts++;

    // 当采集数量达到数量后停止采集
    if (DMASampleCounts >= ADC_SAMPLE_COUNT)
        rt_timer_stop(&TempSampleTimer);
}

void temprature_sample_func(void *parameter)
{
    HAL_ADC_Start_DMA(&hadc1, (uint32_t*) &ADCConvrtBuff, (ADC1_CHANNEL_CNT));
}

void _init_temprature_data_buff(void)
{
    for (int i = 0; i < ADC1_CHANNEL_CNT; i++)
    {
        _init_sample_buff(&TempData[i]);
    }
}

/***************************************************************************************/
/**
 * @brief 将采集到的AD数据转换成实际电流值
 * @param value AD采样数据
 */
uint16_t TempMapping[] = { 0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 110,
        115, 120, 125 };
uint16_t RegMapping[] = { 27219, 22021, 17926, 14674, 12081, 10000, 8315, 6948, 5834, 4917, 4161, 3535, 3014, 2586, 2228, 1925, 1669, 1452,
        1268, 1110, 974, 858, 758, 671, 596, 531};

uint16_t adc_value_convert_to_temprature(uint16_t value)
{
    // 获取参数
    uint16_t TempData = 0;

    // 先计算成对应电阻, 采样电压不应超过3.3V
    if(value >= 4096)
        return  0xFFFF;

    uint16_t Res = (uint16_t)(10000 * value / (4096 - value));

    // 根据折半查找法,查找区间后，再进行插值计算
    uint8_t MAP_NUMS = sizeof(RegMapping) / sizeof(RegMapping[0]);
    int i = 0;
    for(; i < MAP_NUMS; i++)
    {
        // 当从大到小遍历，当第一次大于等于时，取该值
        if(RegMapping[i] <= Res)
            break;
    }

    // 利用插值法计算温度
    if(i == 0)
        TempData = 0; // 温度为0℃
    else
    {
        float R0, R1, T0, T1;
        R0 = RegMapping[i]; R1 = RegMapping[i - 1];
        T0 = TempMapping[i]; T1 = TempMapping[i - 1];

        // 根据插值法一一对应
        TempData = ((R1 - Res) / (R1 - R0) * (T0 - T1) + T1)*10;
    }

    return TempData;
}

/**
 * @brief 处理采集的数据，进行高斯滤波后，取平均
 * @param Data
 * @param count
 * @return
 */
uint16_t process_sample_data(uint16_t *Data, uint16_t count)
{
    uint32_t TempSum = 0;
    uint16_t Average = 0;

//    gaussian_filter(Data, count);       // 高斯滤波
    bubble_sortArray(Data, count);

    for (int i = 3; i < count - 3; i++)
        TempSum += Data[i];

    Average = (uint16_t) (TempSum / (count - 6));

    return Average;
}

void adc_handle(void)              // 处理adc采样数据
{
    uint16_t TempADCValue[ADC1_CHANNEL_CNT] = { 0 };  // AD采样数据处理结果

    // 处理采样数据
    for (int i = 0; i < ADC1_CHANNEL_CNT; i++)
    {
        TempADCValue[i] = process_sample_data(ADCSampleBuff[i], ADC_SAMPLE_COUNT);
        TempADCValue[i] = arry_abnormal_value(TempADCValue[i], &TempData[i]);
        PowerBaordInfo.TempSampleValue[i] = TempADCValue[i];
        PowerBaordInfo.TempratureValue[i] = adc_value_convert_to_temprature(PowerBaordInfo.TempSampleValue[i]);
    }

    PowerBaordInfo.TempUpdateFlag = SET;
    rt_timer_start(&TempSampleTimer);
}

typedef struct
{
    uint8_t FaultCounter;
    uint8_t IdleCounter;
} Insulation_Detector_t;

static void __insulation_logic_execute(const char *Pin, ALARM_e AlarmID, Insulation_Detector_t *Detector)
{
    #define CONFIRM_THRESHOLD           5  // 连续采样 5 次确认 (约 100ms)
    #define INSULATION_FAULT_STATE      GPIO_PIN_SET

    if (gpio_read_input(Pin) == INSULATION_FAULT_STATE)
    {
        Detector->IdleCounter = 0;
        if (Detector->FaultCounter < CONFIRM_THRESHOLD)
        {
            if (++Detector->FaultCounter >= CONFIRM_THRESHOLD)
                power_board_alarm_state_update(AlarmID, ALARM_SET);
        }
    }
    else
    {
        Detector->FaultCounter = 0;
        if (Detector->IdleCounter < CONFIRM_THRESHOLD)
        {
            if (++Detector->IdleCounter >= CONFIRM_THRESHOLD)
                power_board_alarm_state_update(AlarmID, ALARM_UNSET);
        }
    }
}

void insulation_fault_handle(void)
{
    static Insulation_Detector_t InsIn = {0};
    static Insulation_Detector_t InsOut = {0};

    __insulation_logic_execute(INS_FAULT_IN, ALARM_INSULATION_FAULT_IN, &InsIn);
    __insulation_logic_execute(INS_FAULT_OUT, ALARM_INSULATION_FAULT_OUT, &InsOut);
}

rt_err_t power_board_alarm_state_update(ALARM_e AlarmID, Alarm_Flag_e Flag)
{
    rt_err_t Result = RT_ERROR;
    switch (Flag)
    {
    case ALARM_UNSET:
        Result = reset_alarm_state(&PowerBaordInfo.AlarmStatus[AlarmID]);
        break;
    case ALARM_SET:
        LOG_D("Alarm state has setted, ALarm ID: %d", AlarmID);
        Result = set_alarm_state(&PowerBaordInfo.AlarmStatus[AlarmID]);
        break;
    case ALARM_SET_LOCK:
        return RT_EOK;

        // 强制消警
    case ALARM_CLEAR_FORCE:
        Result = manaul_reset_alarm_state(&PowerBaordInfo.AlarmStatus[AlarmID]);
        break;
    }

    if (Result != RT_EOK)
        return RT_ERROR;

    // 设置标志位
    if (AlarmID <= ALARM_BMS_CHARGE_PROTECT_FAIL)
        (Flag == ALARM_SET) ?
                SET_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID)) :
                CLEAR_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID));

    else if (AlarmID <= ALARM_BMS_DISCHARGE_PROTECT_FAIL)
        (Flag == ALARM_SET) ?
                SET_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID)) :
                CLEAR_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID));

    else if(AlarmID <= ALARM_BMS_COMMUNICATION)
    {
        if (Flag == ALARM_SET)
        {
            SET_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID));
            SET_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID));
        }
        else if (Flag == ALARM_UNSET || Flag == ALARM_CLEAR_FORCE)
        {
            CLEAR_BIT(PowerBaordInfo.ChargeControlFlag, (0x0001 << AlarmID));
            CLEAR_BIT(PowerBaordInfo.DischargeControlFlag, (0x0001 << AlarmID));
        }
    }
    else if(AlarmID == ALARM_CHARGER_ERROR)
    {
        if(Flag == ALARM_SET)
            PowerBaordInfo.ChargerErrorFlag = SET;
        else
            PowerBaordInfo.ChargerErrorFlag = RESET;
    }
    else if(AlarmID == ALARM_INSULATION_FAULT_IN)
    {
        if(Flag == ALARM_SET)
            PowerBaordInfo.InsulationFaultIn = SET;
        else
            PowerBaordInfo.InsulationFaultIn = RESET;
    }
    else if(AlarmID == ALARM_INSULATION_FAULT_OUT)
    {
        if(Flag == ALARM_SET)
            PowerBaordInfo.InsulationFaultOut = SET;
        else
            PowerBaordInfo.InsulationFaultOut = RESET;
    }


    return RT_EOK;
}

void slot_control_update(void)
{
    // 只控制前四路
    Output_Slot_Data_t *Data = &get_data_center_info()->OutputSlotData;
    uint8_t ControlFlag;
    if(Data->SlotOutputEnable == ENABLE)
        ControlFlag = (Data->OutputControlFlag  & 0x0F);
    else
        ControlFlag = 0x00;

    for(int i = 0; i < MAX_SLOT_NUM; i++)
    {
        if(ControlFlag & (0x0001 << i))
            set_slot_control(i);
        else
            reset_slot_control(i);
    }
}

#define MODBUS_PBI_UPDATE_EVENT     (MODBUS_CONTROL_MC_ENABLE_EVENT | MODBUS_CONTROL_MC_DISABLE_EVENT | MODBUS_CONTROL_BATTERY_CHARGE_ENABLE |\
                                     MODBUS_CONTROL_BATTERY_CHARGE_DISABLE | MODBUS_CONTROL_BATTERY_DISCHARGE_ENABLE | MODBUS_CONTROL_BATTERY_DISCHARGE_DISABLE | MODBUS_CONTROL_SLOT_CONTROL_EVENT)
void event_interrupt_handle(void)
{
    rt_event_t RecvEvent = get_modbus_control_event();
    rt_uint32_t Recieves = 0;

    if(rt_event_recv(RecvEvent, MODBUS_PBI_UPDATE_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_NO, &Recieves) == RT_EOK)
    {
        if(Recieves & MODBUS_CONTROL_MC_ENABLE_EVENT)
            modbus_maintainous_discharge_control(ENABLE);

        if(Recieves & MODBUS_CONTROL_MC_DISABLE_EVENT)
            modbus_maintainous_discharge_control(DISABLE);

        if(Recieves & MODBUS_CONTROL_BATTERY_CHARGE_ENABLE)
            PowerBaordInfo.ModbusChargeControl = ENABLE;

        if(Recieves & MODBUS_CONTROL_BATTERY_CHARGE_DISABLE)
            PowerBaordInfo.ModbusChargeControl = DISABLE;

        if(Recieves & MODBUS_CONTROL_BATTERY_DISCHARGE_DISABLE)
            PowerBaordInfo.ModbusDischargeControl = DISABLE;

        if(Recieves & MODBUS_CONTROL_BATTERY_DISCHARGE_ENABLE)
            PowerBaordInfo.ModbusDischargeControl = ENABLE;

        if(Recieves & MODBUS_CONTROL_SLOT_CONTROL_EVENT)
            slot_control_update();
    }


    RecvEvent = get_interrupt_anti_shake_event();
    if(rt_event_recv(RecvEvent, INTERRUPT_MC_DISABLE_EVENT | INTERRUPT_MC_ENABLE_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_NO, &Recieves) == RT_EOK)
    {
        if(Recieves & INTERRUPT_MC_DISABLE_EVENT)
            maintainous_discharge_control(DISABLE);

        if(Recieves & INTERRUPT_MC_ENABLE_EVENT)
            maintainous_discharge_control(ENABLE);
    }

    RecvEvent = get_device_status_event();
    if(rt_event_recv(RecvEvent, DEVICE_STATUS_AC_CONN_EVENT | DEVICE_STATUS_AC_DISCONN_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_NO, &Recieves) == RT_EOK)
    {
        if(Recieves & DEVICE_STATUS_AC_CONN_EVENT)
            PowerBaordInfo.ACInputStatus = SET;

        if(Recieves & DEVICE_STATUS_AC_DISCONN_EVENT)
            PowerBaordInfo.ACInputStatus = RESET;
    }
}

// 状态机为 NORMAL时的状态切换函数

#if 0
void power_baord_state_normal_transform(void)
{
    Power_Board_e OldStatus = PowerBaordInfo.DeviceStatus;

    // 充放电开关都禁止打开
    if (!IS_DISCHARGE_CONTROL_ENABLE() && !IS_CHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_BATTERY_ERROR;
        PowerBaordInfo.ACInputEnable = SET;
        PowerBaordInfo.ChargeEnable = RESET;
        PowerBaordInfo.DischargEnable = RESET;
        return;
    }

    // 维护放电状态， 不用再判断是否是充电异常状态
    if (IS_MAINTAIN_DISCHARGE_SET() && IS_DISCHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_MAINTAIN_DISCHARGE;
        PowerBaordInfo.ACInputEnable = RESET;
        PowerBaordInfo.ChargeEnable = RESET;
        PowerBaordInfo.DischargEnable = SET;
        return;
    }

    // 无外部交流，允许电池输出
    else if (!IS_AC_INPUT_ENABLE() && IS_DISCHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_DISCHARG;
        PowerBaordInfo.ACInputEnable = SET;
        PowerBaordInfo.ChargeEnable = SET;
        PowerBaordInfo.DischargEnable = SET;
    }
    // 有充电电流
    else if (PowerBaordInfo.ChargeCurrent > 100)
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

    if (!IS_CHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGING_ALARM;
        PowerBaordInfo.ChargeEnable = RESET;
    }

    if (!IS_DISCHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_DISCHARGING_ALARM;
        PowerBaordInfo.DischargEnable = RESET;
    }

    __exter_pin_control();

    if (OldStatus != PowerBaordInfo.DeviceStatus)
        PowerBaordInfo.DeviceStatusFlag = SET;
}

#else
void __state_transform(void)
{
    switch(PowerBaordInfo.DeviceStatus)
    {
        case POWER_BOARD_BATTERY_ERROR:
        case POWER_BOARD_CONTROLED_CHARGE_DISCHARGE:
            PowerBaordInfo.ACInputEnable = ENABLE;
            PowerBaordInfo.ChargeEnable = DISABLE;
//            PowerBaordInfo.ChargerControl = DISABLE;
            PowerBaordInfo.DischargEnable = DISABLE;
            break;

        case POWER_BOARD_MAINTAIN_DISCHARGE:
            /* 交流继电器不控制关闭*/
            PowerBaordInfo.ACInputEnable = DISABLE;
            PowerBaordInfo.ChargeEnable = DISABLE;
//            PowerBaordInfo.DischargEnable = ENABLE;
            PowerBaordInfo.ChargerControl = DISABLE;
            break;

        case POWER_BOARD_CHARGING_ALARM:
        case POWER_BOARD_NORMAL:
        case POWER_BAORD_CONTROLED_CHARGE:
            PowerBaordInfo.ChargeEnable = DISABLE;
            PowerBaordInfo.ChargerControl = DISABLE;
//            PowerBaordInfo.ACInputEnable = ENABLE;
            PowerBaordInfo.DischargEnable = ENABLE;
            break;

        case POWER_BOARD_LOW_POWER:
        case POWER_BOARD_DISCHARGING_ALARM:
        case POWER_BOARD_CONTROLED_DISCHARGE:
            PowerBaordInfo.ACInputEnable = ENABLE;
            PowerBaordInfo.ChargeEnable = ENABLE;
//            PowerBaordInfo.ChargerControl = ENABLE;
            PowerBaordInfo.DischargEnable = DISABLE;
            break;

        case POWER_BOARD_CHARGE:
        case POWER_BOARD_DISCHARG:
            PowerBaordInfo.ACInputEnable = ENABLE;
            PowerBaordInfo.ChargeEnable = ENABLE;   
//            PowerBaordInfo.ChargerControl = ENABLE;
            PowerBaordInfo.DischargEnable = ENABLE;
            break;

        case POWER_BOARD_CHARGER_ERROR:
            PowerBaordInfo.ACInputEnable = ENABLE;
            PowerBaordInfo.ChargeEnable = ENABLE;   
//            PowerBaordInfo.ChargerControl = DISABLE;
            PowerBaordInfo.DischargEnable = ENABLE;
        default:
            break;
    }
}

/**
 * 当应该执行充电时，没有充电电流超过10s钟则进入充电器故障状态，30s后自动退出
 * @param State
 */
void power_board_charge_fault_detect(Power_Board_e State)
{
    static Power_Board_e LastState = POWER_BOARD_NORMAL;

    // 当该进行充电的时候检测是否充电有电流
    if((State == POWER_BOARD_CHARGE || State == POWER_BOARD_LOW_POWER || State == POWER_BOARD_DISCHARGING_ALARM) &&
            IS_AC_INPUT_ENABLE() && PowerBaordInfo.ChargeControlFlag == 0 && IS_BATTERY_FULL_SET() == RESET)
    {
        if(LastState != POWER_BOARD_CHARGER_ERROR && State != LastState)
        {
            PowerBaordInfo.DeviceStatus = State;
            PowerBaordInfo.ChargerErrorTick = 0;
        }

        // 当上一次判断的状态不为充电故障时，检测充电电流
        if(LastState != POWER_BOARD_CHARGER_ERROR)
        {
            /* 当处于充电状态时，但无检测到充电电流，开始计时，超过10s, 进入充电器孤战状态，尝试重启充电机*/
            if(get_data_center_info()->BMSData.bat_charge_current < 500)
            {
                // 首次检测到时，进行记录
                if(PowerBaordInfo.ChargerErrorTick == 0)
                    PowerBaordInfo.ChargerErrorTick = rt_tick_get();

                // 满足计时，状态切换为充电器故障状态
                if(rt_tick_get() - PowerBaordInfo.ChargerErrorTick > 30000)
                {
                    PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGER_ERROR;
                    PowerBaordInfo.ChargerErrorTick = rt_tick_get();
                }
            }
        }

        else if(LastState == POWER_BOARD_CHARGER_ERROR)
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGER_ERROR;

            // 退回充电状态，打开充电机输入
            if((rt_tick_get() - PowerBaordInfo.ChargerErrorTick > 40000) ||
                get_data_center_info()->BMSData.bat_charge_current > 500)
            {
                PowerBaordInfo.DeviceStatus = State;
                PowerBaordInfo.ChargerErrorTick = 0;
            }

        }
    }

    // 记录上一次的状态
    LastState = PowerBaordInfo.DeviceStatus;
}


void __charger_control(FunctionalState State)
{
    rt_event_t SendEvent = get_synch_data_event();
    AC_Board_Control_t *AC_Data = &get_data_center_info()->ACControlData;
    if(State == ENABLE)
    {
        PowerBaordInfo.ChargerControl = ENABLE;
        AC_Data->ChargerRequest = SET;
        AC_Data->ChargerControl = ENABLE;
        rt_event_send(SendEvent, SYNCH_ACB_CHARGER_ENABLE_EVENT);
    }
    else
    {
        PowerBaordInfo.ChargerControl = DISABLE;
        AC_Data->ChargerRequest = SET;
        AC_Data->ChargerControl = DISABLE;
        rt_event_send(SendEvent, SYNCH_ACB_CHARGER_DISABLE_EVENT);
    }
}


void __charger_error_handle(void)
{
    // 正常状态，且充电器故障标志为0，且没有维护放电，且有交流输入，且电池没有满电，且充电器故障标志为0，判断是否存在充电电流
    if(PowerBaordInfo.ChargeControlFlag == 0x00 && PowerBaordInfo.MaintainDischargeFlag == RESET && 
       IS_AC_INPUT_ENABLE() && IS_BATTERY_FULL_SET() == RESET && PowerBaordInfo.ChargerControl == ENABLE)
    {
        // 充电时无充电电流，开始计时
        if(get_data_center_info()->BMSData.bat_charge_current < 300)
        {
            // 首次检测到时，进行记录
            if(PowerBaordInfo.ChargerErrorTick == 0)
                PowerBaordInfo.ChargerErrorTick = rt_tick_get();

            if(rt_tick_get() - PowerBaordInfo.ChargerErrorTick > 30000)
            {
                __charger_control(DISABLE);
                PowerBaordInfo.ChargerErrorCount++;
                // 记录当前时间，用于后续判断是否需要退出充电器故障状态
                PowerBaordInfo.ChargerErrorTick = rt_tick_get();  

                if(PowerBaordInfo.ChargerErrorCount >= 3)
                {
                    power_board_alarm_state_update(ALARM_CHARGER_ERROR, ALARM_SET);
                }
            }
        }
        // 充电时存在充电电流，清零计数，充电器恢复正常
        else
        {
            PowerBaordInfo.ChargerErrorCount = 0;
            PowerBaordInfo.ChargerErrorTick = 0;
            power_board_alarm_state_update(ALARM_CHARGER_ERROR, ALARM_CLEAR_FORCE);
        }
    }

    if(PowerBaordInfo.ChargerControl == DISABLE)
    {
        // 充电器断电时间到达，重启充电器
        if((rt_tick_get() - PowerBaordInfo.ChargerErrorTick > 40000))
        {
            __charger_control(ENABLE);
            PowerBaordInfo.ChargerErrorTick = 0;
        }
    }
}

void power_baord_state_normal_transform(void)
{
    Power_Board_e OldStatus = PowerBaordInfo.DeviceStatus;

    // 充放电开关都禁止打开
    if (!IS_DISCHARGE_CONTROL_ENABLE() && !IS_CHARGE_CONTROL_ENABLE())
    {
        PowerBaordInfo.DeviceStatus = POWER_BOARD_BATTERY_ERROR;
        goto UPDATE;
    }
    // 充电禁止
    else if(!IS_CHARGE_CONTROL_ENABLE())
    {

        if(IS_MAINTAIN_DISCHARGE_SET())
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_MAINTAIN_DISCHARGE;
        }
        else
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGING_ALARM;
        }
    }

    // 放电禁止
    else if(!IS_DISCHARGE_CONTROL_ENABLE())
    {
        if(PowerBaordInfo.DischargeControlFlag & (0x0001 << ALARM_LOW_CAPCITY))
        {
            if(PowerBaordInfo.ChargerErrorFlag == SET)
                PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGER_ERROR;
            else
            PowerBaordInfo.DeviceStatus = POWER_BOARD_LOW_POWER;
        }
        else
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_DISCHARGING_ALARM;
        }
    }

    // 正常状态切换
    else
    {
        if(IS_MAINTAIN_DISCHARGE_SET())
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_MAINTAIN_DISCHARGE;
        }

        // 当电池充满后且检测到交流输入时，设置为外部供电状态
        else if(IS_BATTERY_FULL_SET() && IS_AC_INPUT_ENABLE())
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_NORMAL;
        }
        else if(IS_AC_INPUT_ENABLE())
        {
            if(PowerBaordInfo.ChargerErrorFlag == SET)
                PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGER_ERROR;
            else
            PowerBaordInfo.DeviceStatus = POWER_BOARD_CHARGE;
        }
        else
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_DISCHARG;
        }
    }

    // 检测是否被上位机控制
    if(PowerBaordInfo.DeviceStatus == POWER_BOARD_NORMAL || PowerBaordInfo.DeviceStatus == POWER_BOARD_CHARGE || PowerBaordInfo.DeviceStatus == POWER_BOARD_DISCHARG ||
            PowerBaordInfo.DeviceStatus == POWER_BOARD_MAINTAIN_DISCHARGE)
    {
        if(PowerBaordInfo.ModbusDischargeControl == DISABLE && PowerBaordInfo.ModbusChargeControl == DISABLE)
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_CONTROLED_CHARGE_DISCHARGE;
        }
        else if(PowerBaordInfo.ModbusDischargeControl == DISABLE)
        {
            PowerBaordInfo.DeviceStatus = POWER_BOARD_CONTROLED_DISCHARGE;
        }
        else if(PowerBaordInfo.ModbusChargeControl == DISABLE)
        {
            PowerBaordInfo.DeviceStatus = POWER_BAORD_CONTROLED_CHARGE;
        }
    }

    // power_board_charge_fault_detect(PowerBaordInfo.DeviceStatus);
    __charger_error_handle();

// 当处于充电器故障时需要进行控制更新
UPDATE: if (OldStatus != PowerBaordInfo.DeviceStatus)
            {
                PowerBaordInfo.DeviceStatusFlag = SET;
                __state_transform();
                __exter_pin_control();
            }
}
#endif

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
    LOG_D("Modbus Charge Enable: %s, Modbus Discharge Enable: %s", (PowerBaordInfo.ModbusChargeControl == SET)?"SET":"RESET", (PowerBaordInfo.ModbusDischargeControl == SET)?"SET":"RESET");
    LOG_D("ChargeControlFlag : 0x%04X,      DischargeControlFlag: 0x%04X", PowerBaordInfo.ChargeControlFlag, PowerBaordInfo.DischargeControlFlag);
    LOG_D("ChargeCurrent: %d, DischargeCurrent: %d", PowerBaordInfo.ChargeCurrent, PowerBaordInfo.DischargeCurrent);
    for(int i = 0; i < 4; i++)
        LOG_D("Temp%d: %d C", i, PowerBaordInfo.TempratureValue[i]);


}

void synch_power_board_to_data_center(void)
{
    // 数据进行同步到DataCenter
    if (PowerBaordInfo.TempUpdateFlag == SET || PowerBaordInfo.DeviceStatusFlag == SET)
    {
        rt_event_t Event = get_synch_data_event();

        Power_Board_Data_t *Data = &get_data_center_info()->PowerBoardData;

        Data->CavityTemp = PowerBaordInfo.TempratureValue[0];
        Data->DischargeMOS1Temp = PowerBaordInfo.TempratureValue[1];
        Data->ChargeMOSTemp = PowerBaordInfo.TempratureValue[2];
        Data->DischargeMOS2Temp = PowerBaordInfo.TempratureValue[3];

        Data->DeviceStatus = PowerBaordInfo.DeviceStatus;
        Data->ControlFlag = (PowerBaordInfo.DischargeControlFlag | PowerBaordInfo.ChargeControlFlag);

        // 送同步事件
        rt_event_send(Event, SYNCH_MAIN_CONTROL_EVENT);

        PowerBaordInfo.TempUpdateFlag = RESET;
        PowerBaordInfo.DeviceStatusFlag = RESET;
    }
}

/**
 * @brief 处理ADC采集数据
 */
void _adc_task(void)
{
    static rt_tick_t PBAdcTick = 0;        // 记录ADC线程时间戳
    static rt_tick_t InsulationTick = 0;   // 记录绝缘检测时间戳

    // 100ms 处理一次ADC 采集
    if (rt_tick_get() - PBAdcTick > 1000 && DMASampleCounts == ADC_SAMPLE_COUNT)
    {
        // 计数清零
        DMASampleCounts = 0;

        // 处理温度采集数据数据
        adc_handle();
        PBAdcTick = rt_tick_get();
    }

    if(rt_tick_get() - InsulationTick > 20)
    {
        insulation_fault_handle();
        InsulationTick = rt_tick_get();
    }
}

void __battery_float_charging(void)
{
    static uint32_t RecordFlag = RESET;
    static rt_tick_t ChargeCloseTick = 0;

    if(PowerBaordInfo.DeviceStatus == POWER_BOARD_NORMAL || PowerBaordInfo.DeviceStatus == POWER_BOARD_MAINTAIN_DISCHARGE)
    {
        /* 当处于满电状态或者维护放电状态时，记录关闭充电开关的时间 */
        if(IS_AC_INPUT_ENABLE() && PowerBaordInfo.ChargeEnable == DISABLE && RecordFlag == RESET)
        {
            ChargeCloseTick = rt_tick_get();
            RecordFlag = SET;
        }
        else if(IS_AC_INPUT_ENABLE() && PowerBaordInfo.ChargeEnable == ENABLE)
        {
            RecordFlag = RESET;
        }

        if(PowerBaordInfo.DeviceStatus == POWER_BOARD_NORMAL)
        {
            if(PowerBaordInfo.ChargeEnable == ENABLE)
            {
                if(rt_tick_get() - ChargeCloseTick > 30000)
                {
                    PowerBaordInfo.ChargeEnable = DISABLE;
                    __exter_pin_control();

                    ChargeCloseTick = rt_tick_get();
                }
            }
            else
            {
                if((rt_tick_get() - ChargeCloseTick) > 3*60*60*1000)
                {
                    PowerBaordInfo.ChargeEnable = ENABLE;
                    __exter_pin_control();

                    ChargeCloseTick = rt_tick_get();
                }
            }
        }
        else if(PowerBaordInfo.DeviceStatus == POWER_BOARD_MAINTAIN_DISCHARGE && IS_AC_INPUT_ENABLE())
        {
            if(PowerBaordInfo.ChargeEnable == ENABLE)
            {
                if(rt_tick_get() - ChargeCloseTick > 30000)
                {
                    PowerBaordInfo.ACInputEnable = DISABLE;
                    PowerBaordInfo.ChargeEnable = DISABLE;
                    __exter_pin_control();

                    ChargeCloseTick = rt_tick_get();
                }
            }
            else
            {
                if((rt_tick_get() - ChargeCloseTick) > 3*60*60*1000)
                {
                    PowerBaordInfo.ACInputEnable = ENABLE;
                    PowerBaordInfo.ChargeEnable = ENABLE;
                    __exter_pin_control();

                    ChargeCloseTick = rt_tick_get();
                }
            }
        }

    }
    else
        ChargeCloseTick = rt_tick_get();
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

    // 防止充电机在满电状态停止工作
//    __battery_float_charging();
}

/**
 * 处理8路安全栅输出槽
 */
void _slot_task(void)
{
    static rt_tick_t PBUpdateTick = 0;     // 记录设备信息更新时间戳

    if(rt_tick_get() - PBUpdateTick > 2000)
    {
        slot_init();
        PowerBaordInfo.PoweronDelayFlag = SET;
    }

    if (rt_tick_get() - PBUpdateTick > 1000 && PowerBaordInfo.PoweronDelayFlag == SET)
    {
        // 1000 ms 读取一次输出槽信息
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
    if (rt_tick_get() - PrintTick > 5000)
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
    _init_temprature_data_buff();

    while (1)
    {
        // 1000ms 处理一次
        _adc_task();

        // 实时处理
        _update_task();

        // 1000ms 处理一次安全栅输出
        _slot_task();

        // 1000ms 打印日志
        _pirnt_log();

        rt_event_send(SendEvent, WATCHDOG_MAIN_CONTROL_EVENT);
        rt_thread_delay(20);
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

