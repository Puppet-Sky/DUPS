/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-09     18197       the first version
 */
#include <rtthread.h>
#include <stdint.h>
#include "modbus_module.h"
#include "global.h"

#include "board.h"
#include "drv_serial.h"
#include "BMS.h"
#include "update_flag.h"

#define DBG_TAG "MODBUS"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>


struct ModBusDevice
{
    rt_device_t Device;                 //串口通讯设备
    char *ControlPin;                   // 控制收发脚
    uint8_t  rx_ind;                    //接收回调标志
};
typedef struct ModBusDevice ModBusDevice_t;
ModBusDevice_t ModBus;


static uint16_t __modbus_rec_one_frame_data(const void* data_buf,
                                                uint16_t data_len)
{
    char* buf_pos = (char*)data_buf;
    uint16_t rec_size = 0;
    rt_tick_t pause_time = rt_tick_get();
    int16_t ret = 0;

    RT_ASSERT((data_buf != RT_NULL) && (data_len != 0));

    while (1)
    {
        if (rec_size >= data_len)
        {
            LOG_E("modbus rec buffer is full\n");
            break;
        }

        ret = rt_device_read(ModBus.Device, 0, buf_pos, data_len - rec_size);
        if (ret <= 0)
        {
            /* 在10ms内没有接收到数据认为接收完一帧数据 */
            if (rt_tick_get() - pause_time > 200)
            {
                break;
            }
        }
        else
        {
            pause_time = rt_tick_get();
            buf_pos += ret;
            rec_size += ret;
        }
    }
    return rec_size;
}


/*
**用于串口中断时做的回调，通知应用程序有收到数据的标志
*/
static rt_err_t __modbus_rx_ind(rt_device_t dev, rt_size_t size)
{
    /* release semaphore to let bootsh thread rx data */
    rt_event_t SendEvent = get_modbus_control_event();
    rt_event_send(SendEvent, MODBUS_UPPER_POLL_DATA_EVENT);

    return RT_EOK;
}

/**
 * @brief 初始化modbus设备参数，通讯串口、地址、485控制引脚
 * @param DeviceName 串口名
 * @return
 */
rt_err_t __modbus_init(const char *DeviceName)
{
    rt_device_t dev = RT_NULL;
    RT_ASSERT(DeviceName != RT_NULL);

    dev = rt_device_find(DeviceName);

    if (dev != RT_NULL && rt_device_open(dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX) == RT_EOK)
    {
        ModBus.Device = dev;
        /* 设置接收回调函数 */
        rt_device_set_rx_indicate(ModBus.Device, __modbus_rx_ind);
    }
    else
    {
        if (ModBus.Device != RT_NULL)
        {
            rt_device_close(ModBus.Device);
        }
        LOG_E("modbus can not find device: %s\n", DeviceName);
        return RT_ERROR;
    }

    // 将串口波特率设置为115200
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
    config.baud_rate = get_data_center_info()->DeviceParameter.GatewayBaudrate;
//    config.baud_rate = 9600;
    rt_device_control(ModBus.Device, RT_DEVICE_CTRL_CONFIG, &config);

    ModBus.ControlPin = RS485_RTC;
    get_data_center_info()->RunningParameter.GatewayTick = rt_tick_get();
    DISABLE_DE_RE();

    return RT_EOK;
}


/**
 * @brief modbus发送数据，需要控制RS485收发控制脚
 * @param data
 * @param data_len
 * @return
 */
uint16_t __modbus_send_data(void *data, uint16_t data_len)
{
    char* buf_pos = (char*)data;
    uint16_t left_size = data_len;

    if((data == RT_NULL) ||(data_len == 0))
        return 0;

    ENABLE_DE_RE();
    while (left_size > 0)
    {
        int16_t ret = rt_device_write(ModBus.Device, 0, buf_pos, left_size);
        if (ret < 0)
        {
            break;
        }
        buf_pos += ret;
        left_size -= ret;
    }
    rt_thread_delay(2);

    DISABLE_DE_RE();

    return (!left_size) ? RT_TRUE : RT_FALSE;
}

uint8_t ModbusProcessBuff[MODBUS_PROCESS_BUFF_SIZE] = {0};
uint8_t ModbusTxBuff[MODBUS_TX_BUFF_SZIE] = {0};
void _modbus_poll_data(void)
{
    uint16_t Packsize = 0;
    err_t Results;
    rt_memset(ModbusProcessBuff, 0, sizeof(ModbusProcessBuff));
    rt_thread_delay(30);
    uint16_t RecieveSize = __modbus_rec_one_frame_data(ModbusProcessBuff, MODBUS_PROCESS_BUFF_SIZE);
    mem_printfx("modbus receive:", ModbusProcessBuff, RecieveSize);

    Results = analyse_modbus_command(ModbusProcessBuff, RecieveSize, ModbusTxBuff, &Packsize, sizeof(ModbusTxBuff));

    __modbus_send_data(ModbusTxBuff, Packsize);

    UNUSED(Results);
}

/**
 * 从BMS数据中更新MODBUS寄存器
 */
void _update_register_from_bms(void)
{
   extern ModbusRegisterMapping ModBusData;
   BMS_Data_t *Temp = &get_data_center_info()->BMSData;

   ModBusData.BatteryTotalVoltage = Temp->bat_voltage_total;
   ModBusData.BatteryCapacity = Temp->bat_capiaity;
   ModBusData.BatteryChargeCurrent = Temp->bat_charge_current;
   ModBusData.EstimatedChargeTime = Temp->charge_time;
//   ModBusData.EstimatedDischargeTime = Temp->discharge_time;
   /*
    *   6000*60*0.8：电池电量3KWH，预留了20%电量
    *   +25： 设备静态功耗
    */
   uint32_t ACLoadPower = 0;
   typedef struct {
       m_uint16_t OutputChannelVoltage;
       m_uint16_t OutputChannelCurrent;
       m_uint16_t OutputChannelPower;
       m_uint16_t OutputChannelFrequency;
       m_uint16_t OutputChannelFactor;
   } ACPower;

   ACPower *ptr = (ACPower *)&ModBusData.OutputChannelVoltage1;
   for(int i = 0; i < ModBusData.ACOutputChannelNums; i++)
       ACLoadPower += (ptr[i].OutputChannelPower / 10);

   ModBusData.EstimatedDischargeTime = (6000 * 60 * 0.8 * ModBusData.BatteryCapacity / 100) / (ACLoadPower + 100);

   ModBusData.BatteryHealth = Temp->bat_health;
   ModBusData.ChargeAlarm = IS_BAT_CHARGE_ALARM_SET(Temp->abnormal_alarm);
   ModBusData.OpenCircuitAlarm = IS_BAT_OPEN_CIRCUIT_ALARM_SET(Temp->abnormal_alarm);
   ModBusData.OverchargeProtectionAlarm = IS_BAT_OVERCHARGE_ALARM_SET(Temp->abnormal_alarm);
   ModBusData.OverdischargeProtectionAlarm = IS_BAT_OVERDISCHARGE_ALARM_SET(Temp->abnormal_alarm);
   ModBusData.OvertemperatureAlarm = IS_BAT_OVERTEMP_ALARM_SET(Temp->abnormal_alarm);
   ModBusData.BatteryCount = Temp->bat_num;
   ModBusData.OverchargeProtectionFailure = IS_BAT_OVERCHARGE_FAIL_SET(Temp->abnormal_alarm);
   ModBusData.OverdischargeProtectionFailure = IS_BAT_OVERDISCHARGE_FAIL_SET(Temp->abnormal_alarm);
   ModBusData.BMSVersion = get_data_center_info()->RunningParameter.BMSSoftware;

   ModBusData.TempVoltage = Temp->bat_voltage_total;
   ModBusData.TempCHGCurrent = Temp->bat_charge_current;
   ModBusData.TempDSGCurrent =Temp->bat_discharge_current;
   ModBusData.TempSOC = Temp->bat_capiaity;
   ModBusData.Resistance_P = Temp->insulation_resistance_Rp;
   ModBusData.Resistance_N = Temp->insulation_resistance_Rn;

   struct SingleBattery
   {
       uint16_t Voltage;                // 单体电池的电压
       uint16_t BalanceStatus;          // 单体电池的均衡状态
       int16_t  Temperature;             // 单体电池的温度（有符号）
   };

   struct SingleBattery *StartAddress = (struct SingleBattery  *)&(ModBusData.SingleBatteryVoltage1);
   uint16_t MaxV, MinV, MaxT, MinT;
   MaxV = MaxT =0;
   MinV = MinT = 0xFFFF;

   for(int i = 0; i < Temp->bat_num; i++)
   {
       StartAddress[i].Voltage = Temp->bat_data[i].bat_voltage_single;
       StartAddress[i].Temperature = Temp->bat_data[i].bat_temp/10;          //modbus上协议上只要整数位
       StartAddress[i].BalanceStatus = Temp->bat_data[i].bat_balance_status;

       MaxV = (StartAddress[i].Voltage > MaxV) ? StartAddress[i].Voltage : MaxV;
       MinV = (StartAddress[i].Voltage <= MinV) ? StartAddress[i].Voltage : MinV;
       MaxT = (StartAddress[i].Temperature > MaxT) ? StartAddress[i].Temperature : MaxT;
       MinT = (StartAddress[i].Temperature <= MinT) ? StartAddress[i].Temperature : MinT;
   }

   ModBusData.MaxTemp = MaxT;
   ModBusData.MaxVoltage = MaxV;
   ModBusData.MiniTemp = MinT;
   ModBusData.MiniVoltage = MinV;
}

void _update_register_from_PB(void)
{
    extern ModbusRegisterMapping ModBusData;
    Power_Board_Data_t *Temp = &get_data_center_info()->PowerBoardData;

    ModBusData.MaintenanceDischarge = Temp->MaintainDischargeFlag;

    if(Temp->ControlFlag & (0x0001 << ALARM_AC_SHORT_CIRCUIT))
        SET_BIT(ModBusData.AdditionAlarm, (0x0001 << AC_SHORT_CIRCRIUT_BIT));
    else
        CLEAR_BIT(ModBusData.AdditionAlarm, (0x0001 << AC_SHORT_CIRCRIUT_BIT));

    if(Temp->DeviceStatus == POWER_BOARD_CHARGER_ERROR)
        SET_BIT(ModBusData.AdditionAlarm, (0x0001 << CHARGER_ERROR_BIT));
    else
        CLEAR_BIT(ModBusData.AdditionAlarm, (0x0001 << CHARGER_ERROR_BIT));

    if(get_data_center_info()->RunningParameter.BMSStatus == BMS_NORMAL)
        CLEAR_BIT(ModBusData.AdditionAlarm, (0x0001 << BMS_COMM_ERROR_BIT));
    else
        SET_BIT(ModBusData.AdditionAlarm, (0x0001 << BMS_COMM_ERROR_BIT));

    UNUSED(Temp);
}

void _update_register_from_ACB(void)
{
    extern ModbusRegisterMapping ModBusData;
    AC_Board_Data_t *Temp = &get_data_center_info()->ACData;

    /* 当交流有输入时，需要判断ACSW开关方向 */
    ModBusData.OutputMode = (Temp->ACState == SET) ? (Temp->ACSWState == SET ? 0 : 1) : 1;

    ModBusData.ACOutputChannelNums = Temp->OutputMaxChannelNums;
    ModBusData.ACOutputControlFlag = Temp->OutputControlFlag;

    struct SingleACOutput
    {
        uint16_t ACVoltage;         // 交流电压，单位0.1V
        uint16_t ACCurrent;         // 交流电流，单位mA
        uint16_t ACPower;           // 有功功率，单位W
        uint16_t Frequncy;          // 交流电频率， 0.01Hz
        uint16_t PowerFac;          // 功率因素，单位0.001
    };

    struct SingleACOutput *StartAddress = (struct SingleACOutput  *)&(ModBusData.OutputChannelVoltage1);
    for(int i = 0; i < Temp->OutputMaxChannelNums; i++)
    {
        StartAddress[i].ACVoltage = (uint16_t)(Temp->OutputChannel[i].ACVoltage / 1000);
        StartAddress[i].ACCurrent = (uint16_t)(Temp->OutputChannel[i].ACCurrent / 10);
        StartAddress[i].ACPower   = (uint16_t)(Temp->OutputChannel[i].ACPower / 1000);
        StartAddress[i].Frequncy  = (uint16_t)(Temp->OutputChannel[i].Frequncy / 100);
        StartAddress[i].PowerFac  = (uint16_t)(Temp->OutputChannel[i].PowerFac);
    }
}

void _update_register_from_slot(void)
{
    extern ModbusRegisterMapping ModBusData;
    Output_Slot_Data_t *Temp = &get_data_center_info()->OutputSlotData;

    ModBusData.SlotControlFlag = Temp->OutputControlFlag;
    ModBusData.SlotChannelNums = Temp->OutputChannelNums;

    struct SingleSlotOutput
    {
        uint16_t SlotVoltage;         // 交流电压，单位mV
        uint16_t SlotCurrent;         // 交流电流，单位mA
    };

    struct SingleSlotOutput *StartAddress = (struct SingleSlotOutput  *)&(ModBusData.SlotChannelVoltage1);
    for(int i = 0; i < Temp->OutputChannelNums; i++)
    {
        StartAddress[i].SlotVoltage = Temp->SingleData[i].Voltage;
        StartAddress[i].SlotCurrent = Temp->SingleData[i].Current;
    }

}

void _update_register_from_inverter(void)
{
    extern ModbusRegisterMapping ModBusData;
    Inverter_Data_t *Temp = &get_data_center_info()->InverterData;

    ModBusData.InverterOutputVoltage[0] = (uint16_t)((Temp->OutputVoltage) >> 16);
    ModBusData.InverterOutputVoltage[1] = (uint16_t)((Temp->OutputVoltage));
    ModBusData.InventerOutputFrequency = Temp->Frequency;
    ModBusData.TotalLoadPower = Temp->Power;
    // ModBusData.TotalLoadCurrent = (uint16_t)(Temp->Power * 1000.0 / Temp->OutputVoltage);
    ModBusData.TotalLoadCurrent = (uint16_t)(Temp->OutputCurrent);
}

void _main_control_ota(void)
{
    save_upgrade_flag_to_flash(IAP_APP_NEED_UPGRADE);

    rt_thread_delay(10);

    JumpToApp(UPDATE_IAP_ADDRESS);
//    rt_hw_cpu_reset();
}

void _bms_ota(void)
{
    save_upgrade_flag_to_flash(IAP_BMS_NEED_UPGRADE);

    rt_thread_delay(10);

    JumpToApp(UPDATE_IAP_ADDRESS);
}


void _modbus_address_update(void)
{
    extern ModbusRegisterMapping ModBusData;

    ModBusData.Address = get_data_center_info()->DeviceParameter.GatewayAddress;
}

void _modbus_baudrate_update(void)
{
    // 将串口波特率设置为115200
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
    config.baud_rate = get_data_center_info()->DeviceParameter.GatewayBaudrate;

    if(ModBus.Device != RT_NULL)
        rt_device_control(ModBus.Device, RT_DEVICE_CTRL_CONFIG, &config);
}

void modbus_thread_entry(void *parameter)
{
    LOG_D("Modbus thread running...");
    __modbus_init(MODBUS_DEVICE_NAME);

    modbus_register_init(get_data_center_info()->DeviceParameter.GatewayAddress,
                         get_data_center_info()->DeviceParameter.ModbusSetting.MaintenanceDischargeThreshold);
    while(1)
    {
        /* 接收到数据，开始处理上位机命令*/
        rt_event_t ReEvent = get_modbus_control_event();
        rt_uint32_t Recieves;
        if(rt_event_recv(ReEvent, MODBUS_REIGSTER_UPDATE_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_FOREVER, &Recieves) == RT_EOK)
        {
            if(Recieves & MODBUS_UPPER_POLL_DATA_EVENT)
            {
                _modbus_poll_data();
                // 防止串口数据二次唤醒事件
                rt_event_recv(ReEvent, MODBUS_UPPER_POLL_DATA_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_NO, RT_NULL);
                get_data_center_info()->RunningParameter.GatewayTick = rt_tick_get();
            }

            if(Recieves & MODBUS_REGISTER_BMS_UPDATE)
                _update_register_from_bms();

            if(Recieves & MODBUS_REGISTER_PBI_UPDATE)
                _update_register_from_PB();

            if(Recieves & MODBUS_REGISTER_ACB_UPDATE)
                _update_register_from_ACB();

            if(Recieves & MODBUS_REGISTER_SLOT_UPDATE)
                _update_register_from_slot();

            if(Recieves & MODBUS_REGISTER_INVERTER_UPDATE)
                _update_register_from_inverter();

            if(Recieves & MODBUS_CONTROL_MAIN_OTA_EVENT)
                _main_control_ota();

            if(Recieves & MODBUS_CONTROL_BMS_OTA_EVENT)
                _bms_ota();

            if(Recieves & MODBUS_CONTROL_ADDRESS_EVENT)
                _modbus_address_update();

            if(Recieves & MODBUS_CONTROL_BAUDRATE_EVENT)
                _modbus_baudrate_update();
        }

        rt_thread_delay(50);
    }
}

static uint8_t ModbusThreadStack[MODBUS_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread modbus_thread;
static int MODBUS_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&modbus_thread, "MODBUS", modbus_thread_entry, RT_NULL, ModbusThreadStack,
    MODBUS_THREAD_STACK_SIZE, MODBUS_THREAD_PRIORITY, MODBUS_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", modbus_thread.name);
        rt_thread_startup(&modbus_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(MODBUS_thread_init);
