/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-15     18197       the first version
 */
#include "stm32f1xx.h"
#define DBG_TAG "Global"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include "global.h"
#include "stm32f1xx_hal.h"

#include "drv_pin.h"
#include "board.h"
#include "drv_flash.h"
#include "update_flag.h"

/* --------------------数据中心----------------------- */
Data_Center_t DataCenter;
struct rt_timer power_off_timer;

rt_event_t get_interrupt_event(void){return &DataCenter.DeviceEvent.InterruptEvent;}
rt_event_t get_interrupt_anti_shake_event(void){return &DataCenter.DeviceEvent.InterruptEventAntiShake;}
rt_event_t get_watchdog_event(void){return &DataCenter.DeviceEvent.WatchDogEvent;}
rt_event_t get_synch_data_event(void){return &DataCenter.DeviceEvent.SynchDataEvent;}
rt_event_t get_device_status_event(void){return &DataCenter.DeviceEvent.DeviceStatusEvent;}
rt_event_t get_bms_status_event(void){return &DataCenter.DeviceEvent.BMSStatusEvent;}
rt_event_t get_modbus_control_event(void){return &DataCenter.DeviceEvent.ModbusControlEvent;}
rt_event_t get_virtual_serial_event(void){return &DataCenter.DeviceEvent.VirtualSerialEvent;}
Power_Board_Parameter_t *get_power_baord_setting(void){return &DataCenter.DeviceParameter.PowerBoardSetting;}
Data_Center_t *get_data_center_info(void){return &DataCenter;}

Output_Slot_Data_t *get_slot_data(void){return &DataCenter.OutputSlotData;}

/* --------------------引脚控制---------------------- */

/* 引脚设置 */
struct GPIO_config
{
    char *Name;             //引脚名
    uint32_t Mode;          //模式配置
};

#define IICX_SETTING(x)     \
        { CTRL##x, GPIO_MODE_OUTPUT_PP },\
        { SCL##x, GPIO_MODE_OUTPUT_PP },\
        { SDA##x, GPIO_MODE_OUTPUT_OD }

#define IIC_SETTING \
        IICX_SETTING(1),\
        IICX_SETTING(2),\
        IICX_SETTING(3),\
        IICX_SETTING(4)

const struct GPIO_config GPIOConfig[] =
{
        IIC_SETTING,
        { INVERT_RC,    GPIO_MODE_OUTPUT_PP },
        { WK2124_SCS,   GPIO_MODE_OUTPUT_PP },

        { WK2124_RST,   GPIO_MODE_OUTPUT_PP },
        { WK2124_IRQ,   GPIO_MODE_IT_FALLING },
        { HOLD_ON_BACKUP,    GPIO_MODE_OUTPUT_PP},
        { FLASH_CSS,    GPIO_MODE_OUTPUT_PP},

        { TEMP1, GPIO_MODE_ANALOG },
        { TEMP2, GPIO_MODE_ANALOG },
        { TEMP3, GPIO_MODE_ANALOG },
        { TEMP4, GPIO_MODE_ANALOG },
        { AC_SW_IN,             GPIO_MODE_IT_RISING_FALLING },
        { PRECHARGE_CONTROL,    GPIO_MODE_OUTPUT_PP },
        { BAT_CONTROL,          GPIO_MODE_OUTPUT_PP },
        { CHARGE_CONTROL,       GPIO_MODE_OUTPUT_PP },
        { CHARGE_PRE_CONTROL,   GPIO_MODE_OUTPUT_PP },
        { ACBOARD_24VCONTROL,   GPIO_MODE_OUTPUT_PP },

        { ALARM_SIGN_OUTPUT, GPIO_MODE_OUTPUT_PP },
        { RS485_RTC, GPIO_MODE_OUTPUT_PP },
        { BOARD_24V_CONTROL, GPIO_MODE_OUTPUT_PP },
        { ACBOARD_24VCONTROL, GPIO_MODE_OUTPUT_PP },

        { WDG,      GPIO_MODE_OUTPUT_PP },
        { HOLD_ON,  GPIO_MODE_OUTPUT_PP},
        { BAORD_5V_CONTROL,  GPIO_MODE_OUTPUT_PP},

        { INS_FAULT_IN, GPIO_MODE_INPUT},
        { INS_FAULT_OUT, GPIO_MODE_INPUT},
};


/***************************************************************************************/
void __init_control_board_gpio(void);
int __init_event_paramter(void);
void __init_data_center_info(void);

void power_off_timeout(void *parameter)
{
    gpio_write_output(HOLD_ON, GPIO_PIN_RESET);
    gpio_write_output(HOLD_ON_BACKUP, GPIO_PIN_RESET);
}


int __data_center_init(void)
{
    /* 这一步 GPIOC配置不成功 需要重新配置 */
    __init_data_center_info();
    __init_control_board_gpio();
    __init_event_paramter();

    rt_timer_init(&power_off_timer, "powerT", power_off_timeout, RT_NULL, 10000, RT_TIMER_FLAG_SOFT_TIMER | RT_TIMER_FLAG_ONE_SHOT);

    return 0;
}INIT_BOARD_EXPORT(__data_center_init);

void power_off(void)
{
    DISABLE_INVERTER_OUTPUT();
    DISABLE_BATTERY_OUTPUT();
    DISABLE_PRECHARGE_CONTROL();

    DISABLE_BATTERY_CHARGING();

    rt_thread_delay(100);
    get_data_center_info()->OutputSlotData.OutputControlFlag = 0;
    rt_event_send(get_modbus_control_event(), MODBUS_CONTROL_SLOT_CONTROL_EVENT);
    DISABLE_ACB_24();
    DISABLE_SYSTEM_24();
    DISABLE_SYSTEM_5V();

    rt_thread_delay(100);

    rt_tick_t State;
    rt_timer_control(&power_off_timer, RT_TIMER_CTRL_GET_STATE, &State);

    if(State != RT_TIMER_FLAG_ACTIVATED)
        rt_timer_start(&power_off_timer);
}

/**
 * @brief 初始化事件变量
 */
int __init_event_paramter(void)
{
    /* 初始化事件对象 */
    rt_err_t result;

    /* BMS 设备状态事件 */
    result = rt_event_init(&DataCenter.DeviceEvent.BMSStatusEvent, "BMSE", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init BMSStatusEvent failed.\n");
        return -1;
    }

    /* 设备状态事件 */
    result = rt_event_init(&DataCenter.DeviceEvent.DeviceStatusEvent, "DeviceE", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init DeviceStatusEvent failed.\n");
        return -2;
    }

    /* 中断事件状态 */
    result = rt_event_init(&DataCenter.DeviceEvent.InterruptEvent, "InteE", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init IntepretEvent failed.\n");
        return -3;
    }

    /* 中断事件防抖处理状态 */
    result = rt_event_init(&DataCenter.DeviceEvent.InterruptEventAntiShake, "InteEA", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init InterruptEventAntiShake failed.\n");
        return -3;
    }

    /* 数据中心同步事件 */
    result = rt_event_init(&DataCenter.DeviceEvent.SynchDataEvent, "SynchE", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init SynchDataEvent failed.\n");
        return -4;
    }

    /* 看门狗喂狗事件 */
    result = rt_event_init(&DataCenter.DeviceEvent.WatchDogEvent, "WatchDog", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init WatchDogEvent failed.\n");
        return -5;
    }

    /* 看门狗喂狗事件 */
    result = rt_event_init(&DataCenter.DeviceEvent.ModbusControlEvent, "ModbusE", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init Modbus event failed.\n");
        return -6;
    }

    result = rt_event_init(&DataCenter.DeviceEvent.VirtualSerialEvent, "VirSer", RT_IPC_FLAG_FIFO);
    if (result != RT_EOK)
    {
        LOG_E("init WatchDogEvent failed.\n");
        return -7;
    }

    return 0;
}


/**
 * @brief 初始化引脚外设
 */
void __init_control_board_gpio(void)
{
    uint8_t ItemNum = sizeof(GPIOConfig) / sizeof(GPIOConfig[0]);
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_AFIO_REMAP_SWJ_NOJTAG();

    // 初始化对应输出引脚状态
    char *TempSetIIC[] = {SCL1, SDA1, SCL2, SDA2, SCL3, SDA3, SCL4, SDA4, CTRL1, CTRL2, CTRL3, CTRL4};

    for(int i = 0; i < sizeof(TempSetIIC)/sizeof(TempSetIIC[0]); i++)
    {
        gpio_write_output(TempSetIIC[i], GPIO_PIN_SET);
    }

    for (int i = 0; i < ItemNum; i++)
    {
        switch (GPIOConfig[i].Mode)
        {
            case GPIO_MODE_OUTPUT_PP:
                gpio_init_output(GPIOConfig[i].Name);
                break;
            case GPIO_MODE_OUTPUT_OD:
                gpio_init_output_od(GPIOConfig[i].Name);
                break;
            case GPIO_MODE_IT_RISING_FALLING:
            case GPIO_MODE_IT_FALLING:
            case GPIO_MODE_IT_RISING:
                gpio_init_exti(GPIOConfig[i].Name, GPIOConfig[i].Mode);
                break;
            case GPIO_MODE_ANALOG:
                gpio_init_analog(GPIOConfig[i].Name);
                break;
            case GPIO_MODE_AF_INPUT:
                gpio_init_af_in(GPIOConfig[i].Name);
                break;
        }
    }


    // 初始化对应输出引脚状态
    char *TempSet[] = {INVERT_RC, WK2124_SCS, WK2124_RST, FLASH_CSS, RS485_RTC, WDG, HOLD_ON, HOLD_ON_BACKUP,
                       ACBOARD_24VCONTROL, BOARD_24V_CONTROL, BAORD_5V_CONTROL,
                       CTRL1, CTRL2, CTRL3, CTRL4};

    for(int i = 0; i < sizeof(TempSet)/sizeof(TempSet[0]); i++)
    {
        gpio_write_output(TempSet[i], GPIO_PIN_SET);
    }

    HAL_Delay(50);

    char *TempReset[] = {PRECHARGE_CONTROL, BAT_CONTROL, CHARGE_CONTROL, WDG, CHARGE_PRE_CONTROL, ALARM_SIGN_OUTPUT};
    for(int i = 0; i < sizeof(TempReset)/sizeof(TempReset[0]); i++)
    {
        gpio_write_output(TempReset[i], GPIO_PIN_RESET);
    }

}

/**
 * @brief 初始化数据中心数据，特别是保存在flash中的数据
 */

Device_Saving_Parameter_t DEFAULT_PARAMETER_SETTING =
{
        .DeviceNumber = 1000,
        .GatewayBaudrate = 9600,
        .DebugBaudrate = 406800,
        .GatewayAddress = 251,
        .DeviceCatagory = 0x586,
        .PowerBoardSetting = {
                .OverChargingThreshold = 4000,
                .OverDischargingThreshold = 15000,
                .ChargingFitting = {-10.74, 22000, 2062},
                .DisChargingFitting = {10.74, -22000, 2062}
        },
        .ModbusSetting = {
                .MaintenanceDischargeThreshold = 10
        },
        .ParameterCRC = 0,
};

void __init_data_center_info(void)
{
    Device_Saving_Parameter_t Temp;
    uint16_t ParaCRC = 0;
    FLASH_If_Init();

    /* 读取FLASH中保存的参数 */
    STMFlash_read_page(PARAMETER_SETTING_ADDR, &Temp, sizeof(Device_Saving_Parameter_t));
    /* 计算校验参数 */
    ParaCRC = crc_cumulative_sum(&Temp, (uint16_t)((uint8_t *)&DataCenter.DeviceParameter.ParameterCRC - (uint8_t *)&DataCenter.DeviceParameter.DeviceNumber));
    LOG_D("Calculate CRC: 0x%04X, save CRC: 0x%04X", ParaCRC, Temp.ParameterCRC);


    if(Temp.DeviceNumber == 0xFFFFFFFF || (ParaCRC != Temp.ParameterCRC))
    {
        DataCenter.DeviceParameter = DEFAULT_PARAMETER_SETTING;
        DataCenter.DeviceParameter.ParameterCRC = crc_cumulative_sum(&DataCenter.DeviceParameter,
                                                                        (uint16_t)((uint8_t *)&DataCenter.DeviceParameter.ParameterCRC - (uint8_t *)&DataCenter.DeviceParameter.DeviceNumber));

        STMFlash_write_page(PARAMETER_SETTING_ADDR, &DataCenter.DeviceParameter, sizeof(Device_Saving_Parameter_t));
    }
    else
        DataCenter.DeviceParameter = Temp;

    DataCenter.RunningParameter.BoardSoftwareVersion = POWER_BOARD_SOFTWARE_VERSION;
    DataCenter.RunningParameter.HardwareVersion = HARDWARE_VERSION;

    // 初始化交流板控制数据
    DataCenter.ACControlData.ACEnableRequest = RESET;
    DataCenter.ACControlData.ACEnableControl = ENABLE;
    DataCenter.ACControlData.ChargerRequest = RESET;
    DataCenter.ACControlData.ChargerControl = ENABLE;

    return;

}

void save_device_parameter(void)
{
    DataCenter.DeviceParameter.ParameterCRC = crc_cumulative_sum(&DataCenter.DeviceParameter,
                                                                           (uint16_t)((uint8_t *)&DataCenter.DeviceParameter.ParameterCRC - (uint8_t *)&DataCenter.DeviceParameter.DeviceNumber));

    STMFlash_write_page(PARAMETER_SETTING_ADDR, &DataCenter.DeviceParameter, sizeof(Device_Saving_Parameter_t));
}

/**
 * @brief 设置报警状态
 * @param Alarm
 * @return 报警时，状态总会设置成功
 */
rt_err_t set_alarm_state(Power_Board_Alarm_t Alarm)
{
    if(Alarm->AlarmFlag == ALARM_SET_LOCK || Alarm->AlarmFlag == ALARM_SET)
        return RT_EOK;

    // 报警次数+1
    if(Alarm->TriggerTimes++ == 0)
        Alarm->FirstTriggerTime = rt_tick_get();

    // 记录当前报警时间
    Alarm->TriggerTimestamp = rt_tick_get();
    Alarm->AlarmFlag = ALARM_SET;

    // 当15秒内，连续规定次数违反次数，此报警状态不能消除
    if(rt_tick_get() - Alarm->FirstTriggerTime < 15000 && Alarm->TriggerTimes >= Alarm->PermitTimes)
    {
        Alarm->AlarmFlag = ALARM_SET_LOCK;
    }

    return RT_EOK;
}


/**
 * @brief 消警
 * @param Alarm
 * @return RT_EOK   消警成功
 *         RT_ERROR 未达到消警条件
 */
rt_err_t reset_alarm_state(Power_Board_Alarm_t Alarm)
{
    // 报警死锁，不能消警
    if(Alarm->AlarmFlag == ALARM_SET_LOCK)
        return RT_ERROR;

    // 报警10秒内，不能消警
    if(rt_tick_get() - Alarm->TriggerTimestamp < 10000)
        return RT_ERROR;

    if(rt_tick_get() - Alarm->FirstTriggerTime > 20000)
        Alarm->TriggerTimes = 0;

    Alarm->AlarmFlag = ALARM_UNSET;
    return RT_EOK;
}

/**
 * @brief 手动强制消警
 * @param Alarm
 * @return RT_EOK   消警成功
 *         RT_ERROR 未达到消警条件
 */
rt_err_t manaul_reset_alarm_state(Power_Board_Alarm_t Alarm)
{
    Alarm->AlarmFlag = ALARM_UNSET;
    Alarm->TriggerTimes = 0;
    Alarm->FirstTriggerTime = 0;
    return RT_EOK;
}


// 定义卷积核大小和权值
#define KERNEL_SIZE 7
#define KERNEL_WEIGHTS {4, 9, 12, 15, 12, 9, 4}
#define TEMP_LENGHT     100

// 高斯滤波，目前数据长度不得超过50
void gaussian_filter(uint16_t  *data, uint16_t data_len)
{
    if(data == RT_NULL)
        return;

    uint16_t temp[TEMP_LENGHT] = {0};
    // 创建一个卷积核数组，用于存储权值
    uint16_t kernel[KERNEL_SIZE] = KERNEL_WEIGHTS;

    // 计算卷积核中所有元素之和
    uint16_t kernel_sum = 0;
    for (int i = 0; i < KERNEL_SIZE; i++)
    {
        kernel_sum += kernel[i];
    }

    // 对数据数组中每个元素进行滤波
    for (int i = 0; i < data_len; i++)
    {
        // 初始化滤波结果为0
        uint32_t result = 0;

        // 对卷积核中每个元素进行加权求和
        for (int j = 0; j < KERNEL_SIZE; j++)
        {
            // 计算数据数组中对应的索引
            int index = i + j - (KERNEL_SIZE - 1) / 2;

            // 如果索引超出数据数组的范围，则使用边界值
            if (index < 0)
            {
                index = 0;
            }
            else if (index >= data_len)
            {
                index = data_len - 1;
            }

            // 将数据数组中的元素乘以卷积核中的权值，并累加到滤波结果中
            result += data[index] * kernel[j];
        }

        // 将滤波结果除以卷积核之和，得到归一化的结果
        result /= kernel_sum;

        // 将滤波结果存储到临时数组中
        temp[i] = result;
    }

    // 将临时数组中的数据复制回原数组
    for (int i = 0; i < data_len; i++)
    {
        data[i] = temp[i];
    }
}


//冒泡排序
void bubble_sortArray(uint16_t *arr, int size)
{
    for (int i = 0; i < size - 1; i++)
    {
        for (int j = 0; j < size - i - 1; j++)
        {
            if (arr[j] > arr[j + 1])
            {
                int temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
            }
        }
    }
}

/**
 * 循环队列取平均
 * @param value
 * @param Buff
 * @return
 */
uint16_t arry_abnormal_value(uint16_t value, SampleBuff* Buff)
{
    uint32_t TotalSum = 0;
    // 将数据填入Buff中
    Buff->DataBuff[Buff->Buffptr] = value;

    // BUFF里面最多存有TEMP_NUM个数据
    if (++Buff->DataNum >= TEMP_NUM)
        Buff->DataNum = TEMP_NUM;

    // 下一个数据存放的位置 循环存放
    Buff->Buffptr = (Buff->Buffptr + 1) % TEMP_NUM;

    for (int i = EXCLUDE_RANGE; i < Buff->DataNum - EXCLUDE_RANGE; i++)
        TotalSum += Buff->DataBuff[i];

    // 不使用平均，直接使用前一个数据作为输出
    Buff->LastValidValue = (uint16_t)(TotalSum / (Buff->DataNum));

    return Buff->LastValidValue;
}

void _init_sample_buff(SampleBuff *Buff)
{
    Buff->Buffptr = 0;
    Buff->DataNum = 0;
    Buff->ErrorCounts = 0;
    Buff->LastValidValue = 0;
}


/**
  * @brief: 计算指定长度数据的累加和
  * @param[in] {u8} *pData 数据首地址指针
  * @param[in] {uint16_t} size  计算校验和的数据长度
  * @note:
  * @return {u6} 累加和
  */
uint16_t crc_cumulative_sum(const void *Data, uint16_t size)
{
    uint16_t sum = 0;
    uint8_t *pData = (uint8_t *)Data;

    for (uint16_t i = 0; i < size; i++)
    {
        sum += pData[i];
    }
    return sum;
}

void mem_printfx(const char* p_title, uint8_t* p_mem, unsigned int size)
{
    int i = 0;

    if (!size)
        return;

    if ((int) p_mem < 0x20000000)
        return;

    if (rt_strlen(p_title))
        rt_kprintf("%s\n", p_title);

    for (; i < size; i++)
    {
        if (p_mem[i] > 0xF)
            rt_kprintf("%02X ", p_mem[i]);
        else
            rt_kprintf("%02X ", p_mem[i]);
    }

    rt_kprintf("\n", p_title);
}

// 每个中断事件对应的引脚
char *InterruptMap[] = {AC_SW_IN, AC_SW_IN, WK2124_IRQ};
GPIO_PinState InterruptState[] = {GPIO_PIN_SET, GPIO_PIN_RESET, GPIO_PIN_SET };
rt_tick_t TriggerTimestamp[32] = {0};
rt_tick_t TriggerTimeout[32] = { 10, 10, 10};
#define INTERVAL_TRIGGER_TIME       200
void interrupt_anti_shake(void)
{
    rt_uint32_t ReceiveEvent = 0;
    if(rt_event_recv(&DataCenter.DeviceEvent.InterruptEvent, INTERRUPT_ALL_EVENT,
            RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_NO, &ReceiveEvent) == RT_EOK)
    {
        int i = 0;

        // 按位轮询事件
        while(INTERRUPT_ALL_EVENT >> i)
        {
            // 该位事件没有触发
            if((ReceiveEvent & (0x0001 << i)) != 0 && TriggerTimestamp[i] == 0)
                TriggerTimestamp[i] = rt_tick_get();

            i++;
        }
    }

    int i = 0;
    // 按位检测事件是否可以防抖发送了
    while(INTERRUPT_ALL_EVENT >> i)
    {
        if(TriggerTimestamp[i] != 0 && rt_tick_get() - TriggerTimestamp[i] > TriggerTimeout[i])
        {
            // 读取触发电平
            if(gpio_read_input(InterruptMap[i]) == InterruptState[i])
            {
                rt_event_send(&DataCenter.DeviceEvent.InterruptEventAntiShake, (0x0001 << i));
            }

            TriggerTimestamp[i] = 0;
        }

        i++;
    }

}

void event_forwarding(void)
{
    rt_event_t ReEvent, SendEvent;
    rt_uint32_t Recieves;

    ReEvent = get_synch_data_event();
    SendEvent = get_modbus_control_event();

    if(rt_event_recv(ReEvent, SYNCH_ALL_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR ,
            RT_WAITING_NO, &Recieves) == RT_EOK)
    {
        if(Recieves & SYNCH_BMS_EVENT)
            rt_event_send(SendEvent, MODBUS_REGISTER_BMS_UPDATE);

        if(Recieves & SYNCH_MAIN_CONTROL_EVENT)
            rt_event_send(SendEvent, MODBUS_REGISTER_PBI_UPDATE);

        if(Recieves & SYNCH_ACB_RECV_EVENT)
            rt_event_send(SendEvent, MODBUS_REGISTER_ACB_UPDATE);

        if(Recieves & SYNCH_SLOT_EVENT)
            rt_event_send(SendEvent, MODBUS_REGISTER_SLOT_UPDATE);

        if(Recieves & SYNCH_INVERTER_EVENT)
            rt_event_send(SendEvent, MODBUS_REGISTER_INVERTER_UPDATE);
    }
}

void Global_thread_entry(void *parameter)
{
    rt_event_t SendEvents = get_watchdog_event();

#ifdef USING_IAP_BOOTLOADER
    update_flag_init();
#endif

    while(1)
    {
        // 处理中断防抖
        interrupt_anti_shake();

        // 事件转发
        event_forwarding();

        rt_event_send(SendEvents, WATCHDOG_INTERPRETE_EVENT);
        rt_thread_delay(5);
    }
}


uint8_t GlobalThreadStack[Global_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread Global_thread;
static int Global_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&Global_thread, "Global", Global_thread_entry, RT_NULL, GlobalThreadStack,
    Global_THREAD_STACK_SIZE, Global_THREAD_PRIORITY, Global_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", Global_thread.name);
        rt_thread_startup(&Global_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(Global_thread_init);

