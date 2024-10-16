/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-03-12     18197       the first version
 */
#include "global.h"
#include "rtthread.h"
#include "modbus_module.h"
#include "stm32f1xx_hal.h"

int modbus_address_callback(m_uint16_t RegisterData)
{
    get_data_center_info()->DeviceParameter.GatewayAddress = RegisterData;
    save_device_parameter();

    return 0;
}

int modbus_main_OTA_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_modbus_control_event();
    rt_event_send(ReEvent, MODBUS_CONTROL_MAIN_OTA_EVENT);

    return 0;
}

int modbus_bms_ota_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_modbus_control_event();
    rt_event_send(ReEvent, MODBUS_CONTROL_BMS_OTA_EVENT);

    return 0;
}

int modbus_discharge_threshold_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_modbus_control_event();

    get_data_center_info()->DeviceParameter.ModbusSetting.MaintenanceDischargeThreshold = RegisterData;
    save_device_parameter();

    rt_event_send(ReEvent, MODBUS_CONTROL_DISCHARGING_THRESHOLD_EVENT);

    return 0;
}

int modbus_MC_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_modbus_control_event();

    if(RegisterData == 0)
        rt_event_send(ReEvent, MODBUS_CONTROL_MC_DISABLE_EVENT);
    else
        rt_event_send(ReEvent, MODBUS_CONTROL_MC_ENABLE_EVENT);

    return 0;
}

int modbus_output_control_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_synch_data_event();
    AC_Board_Data_t *ACData = &get_data_center_info()->ACData;
    Output_Slot_Data_t *SlotData = &get_data_center_info()->OutputSlotData;

    // 检验数据
    if(!IS_FUNCTIONAL_STATE(RegisterData) || RegisterData == ACData->ACOutputEnable)
        return 0;

    if(RegisterData == DISABLE)
    {
        ACData->ACOutputEnable = DISABLE;
        SlotData->SlotOutputEnable = DISABLE;
    }
    else
    {
        ACData->ACOutputEnable = ENABLE;
        SlotData->SlotOutputEnable = ENABLE;
    }


    rt_event_send(ReEvent, SYNCH_ACB_OUTPUT_CONTROL_EVENT);

    ReEvent  = get_modbus_control_event();
    rt_event_send(ReEvent, MODBUS_CONTROL_SLOT_CONTROL_EVENT);
    return 0;
}

int modbus_battery_charge_control_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_modbus_control_event();

    if(RegisterData == 0)
        rt_event_send(ReEvent, MODBUS_CONTROL_BATTERY_CHARGE_DISABLE);
    else
        rt_event_send(ReEvent, MODBUS_CONTROL_BATTERY_CHARGE_ENABLE);

    return 0;
}

int modbus_battery_discharge_control_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_modbus_control_event();

    if(RegisterData == 0)
        rt_event_send(ReEvent, MODBUS_CONTROL_BATTERY_DISCHARGE_DISABLE);
    else
        rt_event_send(ReEvent, MODBUS_CONTROL_BATTERY_DISCHARGE_ENABLE);

    return 0;
}

int modbus_ac_outout_control_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent = get_synch_data_event();

    // 控制标志相同时不执行操作
    if((m_uint8_t)RegisterData == get_data_center_info()->ACData.OutputControlFlag)
        return 0;

    // 同步数据并通知事件发生
    get_data_center_info()->ACData.OutputControlFlag = (m_uint8_t)RegisterData;
    rt_event_send(ReEvent, SYNCH_ACB_OUTPUT_CONTROL_EVENT);

    return 0;
}

int modbus_slot_control_callback(m_uint16_t RegisterData)
{
    rt_event_t ReEvent  = get_modbus_control_event();
    // 控制标志相同时不执行操作
    if((m_uint8_t)RegisterData == get_data_center_info()->OutputSlotData.OutputControlFlag)
        return 0;
	get_data_center_info()->OutputSlotData.OutputControlFlag = RegisterData;
    rt_event_send(ReEvent, MODBUS_CONTROL_SLOT_CONTROL_EVENT);

    return 0;
}
int modbus_capacity_self_test(m_uint16_t RegisterData)
{
    extern ModbusRegisterMapping ModBusData;
    ModBusData.Reserved4[0] = 0;
    return 0;
}

/******************************************************************************/
ModbusCallback CallbackAccess[10] = {
        {1,     modbus_address_callback},                       // 修改地址
        {27,    modbus_main_OTA_callback},                      // 控制板远程升级
        {28,    modbus_bms_ota_callback},                       // BMS板远程升级
        {29,    modbus_discharge_threshold_callback},           // 设置维护放电截止电量
        {30,    modbus_MC_callback},                            // 设置维护放电
        {31,    modbus_output_control_callback},                // 设置对外输出功能
        {35,    modbus_battery_charge_control_callback},        // 设置充电控制功能
        {36,    modbus_battery_discharge_control_callback},     // 设置放电控制功能
        {38,    modbus_ac_outout_control_callback},                // 设置交流对外输出控制功能
        {80,    modbus_slot_control_callback},                  // 设置安全栅输出控制功能
};



