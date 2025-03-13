/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-17     18197       the first version
 */
#define DBG_TAG "LCD"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>
#include <stdlib.h>

#include "global.h"
#include "board.h"
#include "BMS.h"
#include "output_slot.h"
#include "power_board.h"

#define LCD_PAGE_UPDATE_TICK_INTERVAL       1000

typedef enum
{
    LCD_BATTERY_INFO_PAGE = 0x00,
    LCD_MENU_PAGE,
    LCD_BATTERY_SINGLE_INFO_PAGE,
    LCD_ALARM_INFO_PAGE1,
    LCD_ALARM_INFO_PAGE2,
    LCD_ALARM_INFO_PAGE3,
    LCD_ALARM_INFO_PAGE4,
    LCD_SLOT_DATA_PAGE,
    LCD_SLOT_CONTROL_PAGE,
    LCD_AC_OUTPUT_DATA_PAGE,
    LCD_AC_OUTPUT_CONTROL_PAGE,
    LCD_DEVICE_INFO_PAGE,
    LCD_DEVICE_INFO_PAGE2,
    LCD_DEVICE_SETTING_PAGE,

    LCD_ALL_PAGE
}LCDPage_e;

typedef struct
{
    rt_device_t Device;
    uint16_t LCDUpdateInteval;
    uint8_t rx_ind;         //接收标志

    void (* show_background)(void *parameter);
    void (* update_page)(void *parameter);
    void (* function_key)(void *parameter);
    void (* add_key)(void *parameter);
    void (* del_key)(void *parameter);
    void (* s1_key)(void *parameter);
    void (* s2_key)(void *parameter);
    void (* timeout)(void *parameter);

    uint8_t LCDCurrentPage;        //LCD 当前页面
    uint8_t LCDPageSwitchFlag;     //是否进行切换操作

    uint32_t AbnormalFlag;          // 上一次报警标志位
    uint32_t LCDPageFlag;           //LCD中用于保存页面的一些标志位，用位表示，由各页面指定

    rt_tick_t   UpdateTick;         // 用于更新的Tick
    rt_tick_t   TimeoutTick;        // 超时时间，每次进入页面或者页面有操作时，更新此时间戳
    uint32_t LCDGloablFlag;         // LCD全局标志

    uint8_t BatteryNum;             // 当前显示中电池节数

}LCD_Device_t;

#define COLOR_WHITE                 0xFFFF
#define COLOR_GREEN                 0x87E0
#define COLOR_BLACK                 0x0000

#define LCD_BURST_EVENT_DISABLE_FLAG     (0x0001 << 0)

#define IS_ENABLE_BURST_EVENT(x)       ((x & LCD_BURST_EVENT_DISABLE_FLAG) ? DISABLE : ENABLE)

LCD_Device_t LCDDevice;

void __init_lcd_key_function(void);
void lcd_page_switch(LCDPage_e Page);
void __lcd_nop_page(void *parameter);
void __jump_menu_page(void *parameter);
void __jump_battery_info_page(void *parameter);
void __init_lcd_key_function(void);

//lcd 接收回调函数
static rt_err_t __lcd_rx_ind(rt_device_t dev, rt_size_t size)
{
    /* release semaphore to let bootsh thread rx data */
    LCDDevice.rx_ind = RT_TRUE;
    return RT_EOK;
}

/**
 * @brief 初始化显示屏设备
 * @param DeviceName    设备使用的串口名
 * @return
 */
rt_err_t __lcd_screen_init(const char *DeviceName)
{
    rt_device_t dev = RT_NULL;
    RT_ASSERT(DeviceName != RT_NULL);

    dev = rt_device_find(DeviceName);

    if (dev != RT_NULL && rt_device_open(dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX) == RT_EOK)
    {
        LCDDevice.Device = dev;
        /* 设置接收回调函数 */
        rt_device_set_rx_indicate(LCDDevice.Device, __lcd_rx_ind);
    }
    else
    {
        if (LCDDevice.Device!= RT_NULL)
        {
            rt_device_close(LCDDevice.Device);
        }
        LOG_E("modbus can not find device: %s\n", DeviceName);
        return RT_ERROR;
    }

    LCDDevice.LCDPageFlag = 0;
    LCDDevice.AbnormalFlag = 0;
    // 设置一个非法值
    LCDDevice.LCDCurrentPage = LCD_ALL_PAGE;
    LCDDevice.LCDUpdateInteval = LCD_PAGE_UPDATE_TICK_INTERVAL;

    return RT_EOK;
}

/**
 * @brief 将串口发送函数封装，数据末尾加上结束符
 * @param buff
 * @param length
 * @return
 */
rt_err_t lcd_send_buff(void *buff, uint16_t length)
{
    uint16_t send_length = 0;
    uint8_t *pbuff = (uint8_t *)buff;
    if(LCDDevice.Device == RT_NULL)
    {
        LOG_E("LCD device not exist\n");
        return RT_ERROR;
    }

   pbuff[length++] = 0xFF;
   pbuff[length++] = 0xFF;
   pbuff[length++] = 0xFF;

   send_length = rt_device_write(LCDDevice.Device, 0, pbuff, length);

   if(send_length == length)
       return RT_EOK;
   else
    return RT_ERROR;

}

/**************************************新LCD绘制界面********************************************************/
#define BATTERY_INFO_PAGE_I         "page0"
#define MENU_PAGE_I                 "page1"
#define BATTERY_SINGLE_INFO_PAGE_I  "page2"
#define ALARM_INFO_PAGE1_I          "page3"
#define ALARM_INFO_PAGE2_I          "page4"
#define ALARM_INFO_PAGE3_I          "page5"
#define ALARM_INFO_PAGE4_I          "page6"
#define SLOT_CONTROL_PAGE_I         "page7"
#define AC_OUTPUT_CONTROL_PAGE_I    "page8"
#define DEVICE_INFO_PAGE_I          "page9"
#define DEVICE_INFO_PAGE2_I         "page10"
#define DEVICE_SETTING_PAGE_I       "page11"


//页面类型枚举 用于切换页面时，对按键功能重定向



void lcd_page_switch(LCDPage_e Page);
/************************电池信息界面*****************************/
#define INFO_PAGE_UPDATE_FORMATE    "%s.x%d.val=%d"

void _battery_info_page_show_background(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", BATTERY_INFO_PAGE_I);

    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
}

void _battery_info_page_func_key(void *parameter)
{
    lcd_page_switch(LCD_MENU_PAGE);
}


char *DeviceStatusMap[] = {"外部供电状态", "充电状态", "放电状态", "维护放电状态", "低电量状态", "电池充电受控", "电池放电受控", "电池充放电受控",
        "电池充电报警", "电池放电报警", "电池故障", "浮充状态"};
void __battery_info_page_update_devcie_status(void)
{
    char SendBuff[40] = {0};
    int MapLen = sizeof(DeviceStatusMap) / sizeof(DeviceStatusMap[0]);
    Power_Board_e Status = get_data_center_info()->PowerBoardData.DeviceStatus;

    if(Status >= MapLen)
        rt_sprintf(SendBuff, "%s.x%d.txt=\"%s\"", BATTERY_INFO_PAGE_I, 0, "未知状态");
    else
    {
        rt_sprintf(SendBuff, "%s.x%d.txt=\"%s\"", BATTERY_INFO_PAGE_I, 0, DeviceStatusMap[Status]);
    }

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    return;
}

void _battery_info_page_update_data(void *parameter)
{
    char SendBuff[30] = {0};
    uint16_t UpdateData[10] = {0};
    BMS_Data_t  BMSData = get_data_center_info()->BMSData;
    Inverter_Data_t InveterData = get_data_center_info()->InverterData;
    Power_Board_Data_t BoardData = get_data_center_info()->PowerBoardData;

//    UpdateData[0] = PowerData.DeviceStatus;
    UpdateData[1] = BMSData.bat_capiaity;
    UpdateData[2] = BMSData.bat_voltage_total;
    UpdateData[3] = BMSData.bat_charge_current;
    UpdateData[4] = BMSData.bat_discharge_current;
    UpdateData[5] = BMSData.insulation_resistance_Rp;
    UpdateData[6] = BMSData.insulation_resistance_Rn;

    // 当逆变器处于被关闭的状态时，数据清0
    if(BoardData.ControlFlag & 0xFFFFFFF8)
    {
        UpdateData[7] = 0;
        UpdateData[8] = 0;
        UpdateData[9] = 0;
    }
    else
    {
        UpdateData[7] = InveterData.OutputVoltage*10;
        UpdateData[8] = (uint16_t)(InveterData.Power * 1000.0 / InveterData.OutputVoltage);
        UpdateData[9] = InveterData.Power;
    }

    __battery_info_page_update_devcie_status();

    for(int i = 1; i < 10; i++)
    {
        rt_sprintf(SendBuff, INFO_PAGE_UPDATE_FORMATE, BATTERY_INFO_PAGE_I, i, UpdateData[i]);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

void __enter_sleep_mode(void)
{
    char SendBuff[30] = {0};
    rt_event_t SendEvent = get_modbus_control_event();

    // 关闭逆变器输出
    power_board_alarm_state_update(ALARM_DEVICE_SLEEP_MODE, ALARM_SET);

    get_data_center_info()->OutputSlotData.OutputControlFlag = 0x00;

    // 发送状态切换事件
    rt_event_send(SendEvent, MODBUS_CONTROL_SLOT_CONTROL_EVENT);

    // 关闭交流输出
    get_data_center_info()->ACData.ACOutputEnable = DISABLE;
    SendEvent = get_synch_data_event();
    rt_event_send(SendEvent, SYNCH_ACB_OUTPUT_CONTROL_EVENT);

    // 显示屏屏幕熄灭
    rt_sprintf(SendBuff, "dim=0");
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void __exit_sleep_mode(void)
{
    char SendBuff[30] = {0};
    rt_event_t SendEvent = get_modbus_control_event();

    // 关闭逆变器输出
    power_board_alarm_state_update(ALARM_DEVICE_SLEEP_MODE, ALARM_UNSET);

    get_data_center_info()->OutputSlotData.OutputControlFlag = 0x0F;

    // 发送状态切换事件
    rt_event_send(SendEvent, MODBUS_CONTROL_SLOT_CONTROL_EVENT);

    // 开启交流输出
    get_data_center_info()->ACData.ACOutputEnable = ENABLE;
    SendEvent = get_synch_data_event();
    rt_event_send(SendEvent, SYNCH_ACB_OUTPUT_CONTROL_EVENT);

    // 显示屏屏幕熄灭
    rt_sprintf(SendBuff, "dim=100");
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

// 短路保护
void __enter_output_short_circuit(void)
{
    // 报警
    power_board_alarm_state_update(ALARM_AC_SHORT_CIRCUIT, ALARM_SET);

    // 关闭安全栅输出
    rt_event_t SendEvent = get_modbus_control_event();

    get_data_center_info()->OutputSlotData.OutputControlFlag = 0x00;

    // 发送状态切换事件
    rt_event_send(SendEvent, MODBUS_CONTROL_SLOT_CONTROL_EVENT);
}

uint8_t SleepMode = 0;   //0: 正常运行；1：低功耗模式
void _battery_info_page_s1_key(void *parameter)
{
    switch(SleepMode)
    {
        case 0:
            // 切换到低功耗模式
            __enter_sleep_mode();
            SleepMode = 1;
            break;
        case 1:
            // 切换到正常运行模式
            __exit_sleep_mode();
            SleepMode = 0;
            break;
    }
}

void _battery_info_page_s2_key(void *parameter)
{
    __enter_output_short_circuit();
}

/**********************MENU 界面********************************************/
#define MENU_PAGE_BUTTON_SWITCH     "click bt%d,1"          //切换按键状态

#define MAX_MENU_BUTTON_NUM      6                               //当前菜单界面一共五个选项
uint8_t MenuButtonID = 0;

void _menu_page_show_backgroud(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", MENU_PAGE_I);

    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));

    //切换到menu界面从按键0开始表示
    MenuButtonID = 0;
    rt_sprintf(SendBuff, MENU_PAGE_BUTTON_SWITCH, MenuButtonID);
    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
}

void _menu_page_add_key(void *parameter)
{
    char SendBuff[20] = {0};

    //add 键按下，将当前按键切换一下状态，再对下一个按键进行一次切换
    rt_sprintf(SendBuff, MENU_PAGE_BUTTON_SWITCH, MenuButtonID);
    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));

    MenuButtonID = (MenuButtonID + 1)%MAX_MENU_BUTTON_NUM;

    rt_sprintf(SendBuff, MENU_PAGE_BUTTON_SWITCH, MenuButtonID);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _menu_page_del_key(void *parameter)
{
    char SendBuff[20] = {0};

    //add 键按下，将当前按键切换一下状态，再对上一个按键进行一次切换
    rt_sprintf(SendBuff, MENU_PAGE_BUTTON_SWITCH, MenuButtonID);
    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));

    MenuButtonID = (MenuButtonID - 1 + MAX_MENU_BUTTON_NUM)%MAX_MENU_BUTTON_NUM;

    rt_sprintf(SendBuff, MENU_PAGE_BUTTON_SWITCH, MenuButtonID);
    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
}

void _menu_page_s1_key(void *parametr)
{
    LCDPage_e MenuItem[MAX_MENU_BUTTON_NUM] = {LCD_BATTERY_INFO_PAGE, LCD_BATTERY_SINGLE_INFO_PAGE,\
                                          LCD_ALARM_INFO_PAGE1, LCD_SLOT_CONTROL_PAGE, LCD_AC_OUTPUT_CONTROL_PAGE, LCD_DEVICE_INFO_PAGE};

    lcd_page_switch(MenuItem[MenuButtonID]);
}

void _menu_page_s2_key(void *paramter)
{
    lcd_page_switch(LCD_BATTERY_INFO_PAGE);
}


/************************单体电池数据界面**************************/
#define BATTERY_SINGLE_INFO_INSERT      "data0.insert(\"%d^%d.%dV^%d^%d.%d\")"    //往表格中插入单体电池数据
#define BATTERY_SINGLE_INFO_UPDATE      "data0.up(\"%d^%d.%03dV^%s^%d.%01d\",%d)"    //往表格中更新单体电池数据
#define BATTERY_SINGLE_INFO_UPDATE_     "data0.up(\"%d^%d.%03dV^%s^-%d.%01d\",%d)"    //往表格中更新带负数的温度

//清空单体数据表格
void __init_battery_single_info_datasheet(void)
{
    char SendBuff[80] = {0};
    uint8_t BatteryNum = get_data_center_info()->BMSData.bat_num;

    rt_sprintf(SendBuff, "data0.clear()");
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    for(int i = 0; i < BatteryNum; i++)
    {
        rt_memset(SendBuff, 0, sizeof(SendBuff));

        rt_sprintf(SendBuff, BATTERY_SINGLE_INFO_INSERT, i, 0, 0, 0, 0, 0);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

int8_t BatterySingleRowCount = 0;      //当前单体信息页面所在行数
void _battery_single_info_page_show_backgroud(void *parameter)
{
    char SendBuff[20] = {0};
    uint8_t BatteryNum = get_data_center_info()->BMSData.bat_num;

    rt_sprintf(SendBuff, "page %s", BATTERY_SINGLE_INFO_PAGE_I);

    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));

    //电池节数更新后，需要清空数据表，根据现有的数据重新填充
    if(BatteryNum != LCDDevice.BatteryNum)
    {
        __init_battery_single_info_datasheet();
        LCDDevice.BatteryNum = BatteryNum;
    }
}

void _battery_single_info_page_update_date(void *parameter)
{
    char SendBuff[80] = {0};
    char BalanceStatus[8] = {0};
    uint8_t BatteryNum = get_data_center_info()->BMSData.bat_num;
    UpdateBatteryDataType_t *BatteryData = get_data_center_info()->BMSData.bat_data;

    for(int i = 0; i < BatteryNum; i++)
    {
        uint16_t Voltage_int, Voltage_f;
        int16_t Temp_int, Temp_f;


        rt_memset(SendBuff, 0, sizeof(SendBuff));
        Voltage_int = (uint16_t)(BatteryData[i].bat_voltage_single/1000);
        Voltage_f = (uint16_t)(BatteryData[i].bat_voltage_single%1000);
        Temp_int = (int16_t)(BatteryData[i].bat_temp/10);
        Temp_f = (int16_t)(BatteryData[i].bat_temp%10);

        //LOG_I("Battery[%02d] status: 0x%02X\n", i-1, BatteryData[i - 1].bat_balance_status);
        if(BatteryData[i].bat_balance_status > 0)
        {
            rt_sprintf(BalanceStatus, "%s", "OPEN");
        }
        else
        {
            rt_sprintf(BalanceStatus, "%s", "CLOSE");
        }

        if(BatteryData[i].bat_temp < 0)
            rt_sprintf(SendBuff, BATTERY_SINGLE_INFO_UPDATE_, i + 1, Voltage_int, Voltage_f, BalanceStatus,
                                        abs(Temp_int), abs(Temp_f), i);
        else
            rt_sprintf(SendBuff, BATTERY_SINGLE_INFO_UPDATE, i + 1, Voltage_int, Voltage_f, BalanceStatus,
                                Temp_int, Temp_f, i);

        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

//将page1指定到某一行
void page1_roll(uint8_t culunm)
{
    uint8_t SendBuff[30] = {0};
    rt_sprintf((char *)SendBuff, "data0.val_y=data0.hig*%d", culunm);
    lcd_send_buff(SendBuff, rt_strlen((char *)SendBuff));
}

void _battery_single_info_page_add_key(void *parameter)
{
    BatterySingleRowCount -= 3;
    if(BatterySingleRowCount < 0)
        BatterySingleRowCount = 0;

    page1_roll(BatterySingleRowCount);
}

void _battery_single_info_page_del_key(void *parameter)
{
    uint8_t BatteryNum = get_data_center_info()->BMSData.bat_num;
    BatterySingleRowCount += 3;

    if(BatterySingleRowCount > BatteryNum)
        BatterySingleRowCount = BatteryNum;

    page1_roll(BatterySingleRowCount);
}

/*********************报警信息界面********************************/       //报警界面有两个， 区分报警界面1和报警界面2
#define ALRAM_INFO_PAGE_SET_COLOR  "page2.t%d.bco=%s"                    // 填充报警色
#define ALARM_INFO_PAGE1_UPDATE    "bt%d.val=%d"                         // 切换双态按钮
#define ALARM_INFO_PAGE2_V_SWITCH   "vt%d.val=%d"                        //电压线开路按钮切换
uint8_t AlarmPage = 0;                                                   // 记录报警界面当前界面，切换报警时

void _alarm_info_page1_show_background(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", ALARM_INFO_PAGE1_I);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _alarm_info_page2_show_background(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", ALARM_INFO_PAGE2_I);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _alarm_info_page3_show_background(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", ALARM_INFO_PAGE3_I);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _alarm_info_page4_show_background(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", ALARM_INFO_PAGE4_I);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

#define IS_BIT_SET(x, flag)     ((x & (0x0001 << flag)) ? SET : RESET)
void _alarm_info_page1_update_data(void *paramter)
{
    char SendBuff[40] = {0};

    uint32_t AlarmFlag = LCDDevice.AbnormalFlag;

    //报警标志赋值
    uint8_t flag[8] = {0};
    flag[0] = IS_BIT_SET(AlarmFlag, ALARM_OVERCHARGING);
    flag[1] = IS_BIT_SET(AlarmFlag, ALARM_OVERDISCHARGING);
    flag[2] = IS_BIT_SET(AlarmFlag, ALARM_BMS_CHARGE_PROTECT);
    flag[3] = IS_BIT_SET(AlarmFlag, ALARM_BMS_DISCHARGE_PROTECT);
    flag[4] = IS_BIT_SET(AlarmFlag, ALRAM_BMS_OVERTEMP);
    flag[5] = IS_BIT_SET(AlarmFlag, ALARM_BMS_UNDERTEMP);
    flag[6] = IS_BIT_SET(AlarmFlag, ALARM_BMS_CHARGE_PROTECT_FAIL);
    flag[7] = IS_BIT_SET(AlarmFlag, ALARM_BMS_DISCHARGE_PROTECT_FAIL);

    //更新各个标志位
    for(int i = 0; i < 8; i++)
    {
        rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, i, flag[i]);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }

}

void _alarm_info_page2_update_data(void *paramter)
{
    char SendBuff[40] = {0};
    uint32_t AlarmFlag = LCDDevice.AbnormalFlag;

    if(IS_BIT_SET(AlarmFlag, ALARM_AC_SHORT_CIRCUIT) == SET)
    {
        rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, 1, 1);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
    else {
        rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, 1, 0);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }

    if(IS_BIT_SET(AlarmFlag, ALARM_SEVER_DISCHARGE) == SET)
    {
        rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, 0, 1);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
    else {
        rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, 0, 0);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }


    if(IS_BIT_SET(AlarmFlag, ALARM_AC_SHORT_CIRCUIT) == SET || IS_BIT_SET(AlarmFlag, ALARM_SEVER_DISCHARGE) == SET)
        LCDDevice.timeout = RT_NULL;
    else
        LCDDevice.timeout = __jump_battery_info_page;
}

void _alarm_info_page3_update_data(void *paramter)
{
    char SendBuff[40] = {0};
    uint8_t BatteryNum = get_data_center_info()->BMSData.bat_num;
    uint16_t TempLine = get_data_center_info()->BMSData.temp_line_open1;
    uint16_t TempLine2 = get_data_center_info()->BMSData.temp_line_open2;

    //电压开路报警  温度开路报警
    for(int i = 0; i < BatteryNum; i++)
    {
        if(TempLine & (0x01 << i))
            rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, i, 1);
        else
            rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, i, 0);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        if(TempLine2 & (1 << i))
            rt_sprintf(SendBuff, ALARM_INFO_PAGE2_V_SWITCH, i, 1);
        else
            rt_sprintf(SendBuff, ALARM_INFO_PAGE2_V_SWITCH, i, 0);

        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

void _alarm_info_page4_update_data(void *paramter)
{
    char SendBuff[40] = {0};
    uint8_t BatteryNum = get_data_center_info()->BMSData.bat_num;
    uint16_t VoltageLine = get_data_center_info()->BMSData.bat_line_open1;
    uint16_t VoltageLine2 = get_data_center_info()->BMSData.bat_line_open2;

    //电压开路报警  温度开路报警
    for(int i = 0; i < BatteryNum; i++)
    {
        if(VoltageLine & (0x01 << i))
            rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, i, 1);
        else
            rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, i, 0);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));


        if(VoltageLine2 & (1 << i))
            rt_sprintf(SendBuff, ALARM_INFO_PAGE2_V_SWITCH, i, 1);
        else
            rt_sprintf(SendBuff, ALARM_INFO_PAGE2_V_SWITCH, i, 0);

        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

void _alarm_info_page1_del_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE4);
}

void _alarm_info_page1_add_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE2);
}

void _alarm_info_page2_del_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE1);
}

void _alarm_info_page2_add_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE3);
}

void _alarm_info_page3_del_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE2);
}

void _alarm_info_page3_add_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE4);
}

void _alarm_info_page4_del_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE3);
}

void _alarm_info_page4_add_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE1);
}


/*********************安全栅输出显示界面***************************/
#define SLOT_INFO_PAGE_STATE_UPDATE           "sw%d.val=%d"
#define SLOT_INFO_PAGE_VOLTAGE_UPDATE         "tv%d.val=%d"
#define SLOT_INFO_PAGE_CURRENT_UPDATE         "tc%d.val=%d"
#define SLOT_INFO_PAGE_SET_TXT_COLOR          "t%d.pco=%d"

#define TXT_GREEN       0x07E0
#define TXT_WHITE       0xFFFF
#define TXT_BLACK       0x0000

uint8_t SelectChannel = 0;


void _slot_control_info_page_show_backgroud(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", SLOT_CONTROL_PAGE_I);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    SelectChannel = 5;
}

void _slot_control_info_page_update_data(void *parameter)
{
    char SendBuff1[30] = {0};
    SingleSlotData_t *DisplayData = get_data_center_info()->OutputSlotData.SingleData;
    uint8_t ControlFlag = (uint8_t)get_data_center_info()->OutputSlotData.OutputControlFlag;
    uint8_t OutputChannels = get_data_center_info()->OutputSlotData.OutputChannelNums;

    for(int i = 0; i < OutputChannels; i++)
    {
        // 更新控制显示
        if(ControlFlag & (0x0001 << i))
            rt_sprintf(SendBuff1, SLOT_INFO_PAGE_STATE_UPDATE, i, 1);
        else
            rt_sprintf(SendBuff1, SLOT_INFO_PAGE_STATE_UPDATE, i, 0);

        lcd_send_buff(SendBuff1, rt_strlen(SendBuff1));

        // 显示电压
        rt_sprintf(SendBuff1, SLOT_INFO_PAGE_VOLTAGE_UPDATE, i, DisplayData[i].Voltage);
        lcd_send_buff(SendBuff1, rt_strlen(SendBuff1));

        // 显示电流
        rt_sprintf(SendBuff1, SLOT_INFO_PAGE_CURRENT_UPDATE, i, DisplayData[i].Current);
        lcd_send_buff(SendBuff1, rt_strlen(SendBuff1));
    }

}

void _slot_control_info_page_add_key(void *parameter)
{
    char SendBuff[30];

    if(SelectChannel <= 3)
    {
        rt_sprintf(SendBuff, SLOT_INFO_PAGE_SET_TXT_COLOR, SelectChannel, TXT_BLACK);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }

    SelectChannel = (SelectChannel >= 3) ? 0 : SelectChannel + 1;
    rt_sprintf(SendBuff, SLOT_INFO_PAGE_SET_TXT_COLOR, SelectChannel, TXT_GREEN);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _slot_control_info_page_del_key(void *parameter)
{
    char SendBuff[30];

    if(SelectChannel <= 3)
    {
        rt_sprintf(SendBuff, SLOT_INFO_PAGE_SET_TXT_COLOR, SelectChannel, TXT_BLACK);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }

    SelectChannel = (SelectChannel == 0) ? 3 : SelectChannel - 1;
    rt_sprintf(SendBuff, SLOT_INFO_PAGE_SET_TXT_COLOR, SelectChannel, TXT_GREEN);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _slot_control_info_page_s1_key(void *parameter)
{
    uint16_t ControlFlag = get_data_center_info()->OutputSlotData.OutputControlFlag;
    rt_event_t SendEvent = get_modbus_control_event();

    // 状态切换
    ControlFlag ^= (0x0001 << SelectChannel);

    get_data_center_info()->OutputSlotData.OutputControlFlag = ControlFlag;

    // 发送状态切换事件
    rt_event_send(SendEvent, MODBUS_CONTROL_SLOT_CONTROL_EVENT);

}

/*****************************************************************/
#define AC_CHANNEL_NUM_NUM              "t%d.txt=\"%d\""
#define AC_CHANNEL_NUM_CHAR             "t%d.txt=\"未启用\""
#define AC_CHANNEL_SWITCH               "sw%d.val=%d"
#define AC_CHANNEL_VOLTAGE              "tv%d.val=%d"
#define AC_CHANNEL_CURRENT              "tc%d.val=%d"
#define AC_CHANNEL_TEMP                 "tt%d.val=%d"
#define AC_CHANNEL_SET_TXT_COLOR        "t%d.pco=%d"

uint8_t ACChannelNums = 0;

void _ac_output_info_page_show_backgroud(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", AC_OUTPUT_CONTROL_PAGE_I);

    // 初始化
    ACChannelNums = 0;

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _show_ac_output_page1(void)
{
    char SendBuff[30] = {0};
    AC_Board_Data_t *ACData = &get_data_center_info()->ACData;
    uint8_t ChannelNums = 0;
    uint8_t ControlFlag = ACData->OutputControlFlag;

    // 超过4路，一页只显示4路
    if(ACData->OutputMaxChannelNums >= 4)
    {
        ChannelNums = 4;
    }
    else
        ChannelNums = ACData->OutputMaxChannelNums;

    for(int i = 0; i < ChannelNums; i++)
    {
        // 填充序号
        rt_sprintf(SendBuff, AC_CHANNEL_NUM_NUM, i, i+1);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新开关状态
        if(ControlFlag & (0x0001 << i))
            rt_sprintf(SendBuff, AC_CHANNEL_SWITCH, i, 1);
        else
            rt_sprintf(SendBuff, AC_CHANNEL_SWITCH, i, 0);

        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新电压信息
        rt_sprintf(SendBuff, AC_CHANNEL_VOLTAGE, i, ACData->OutputChannel[i].ACVoltage/1000);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新电流信息
        rt_sprintf(SendBuff, AC_CHANNEL_CURRENT, i, ACData->OutputChannel[i].ACCurrent/10);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新温度信息
        rt_sprintf(SendBuff, AC_CHANNEL_TEMP, i, ACData->OutputChannel[i].Temp);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }

    // 数量小于
    if(ChannelNums < 4)
    {
        for(int i = ChannelNums; i < 8; i++)
        {
            rt_sprintf(SendBuff, AC_CHANNEL_NUM_CHAR);
            lcd_send_buff(SendBuff, rt_strlen(SendBuff));
        }
    }
}

void _show_ac_output_page2(void)
{
    char SendBuff[20] = {0};
    AC_Board_Data_t *ACData = &get_data_center_info()->ACData;
    uint8_t ChannelNums = ACData->OutputMaxChannelNums;
    uint8_t ControlFlag = ACData->OutputControlFlag;

    for(int i = 4; i < ChannelNums; i++)
    {
        // 填充序号
        rt_sprintf(SendBuff, AC_CHANNEL_NUM_NUM, (i%4), i+1);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新开关状态
        if(ControlFlag & (0x0001 << i))
            rt_sprintf(SendBuff, AC_CHANNEL_SWITCH, (i%4), 1);
        else
            rt_sprintf(SendBuff, AC_CHANNEL_SWITCH, (i%4), 0);

        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新电压信息
        rt_sprintf(SendBuff, AC_CHANNEL_VOLTAGE, (i%4), ACData->OutputChannel[i].ACVoltage/1000);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新电流信息
        rt_sprintf(SendBuff, AC_CHANNEL_CURRENT, (i%4), ACData->OutputChannel[i].ACCurrent/10);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        // 更新温度信息
        rt_sprintf(SendBuff, AC_CHANNEL_TEMP, (i%4), ACData->OutputChannel[i].Temp);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

void _ac_output_info_page_update_data(void *parameter)
{
    switch(ACChannelNums)
    {
        case 0:
        case 1:
        case 2:
        case 3:
            _show_ac_output_page1();
            break;

        case 4:
        case 5:
        case 6:
        case 7:
            _show_ac_output_page2();
            break;
    }
}

void _ac_output_info_page_add_key(void *parameter)
{
    char SendBuff[30];

    rt_sprintf(SendBuff, AC_CHANNEL_SET_TXT_COLOR, (ACChannelNums%4), TXT_BLACK);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    ACChannelNums = (ACChannelNums + 1) % 8;
    rt_sprintf(SendBuff, AC_CHANNEL_SET_TXT_COLOR, (ACChannelNums%4), TXT_GREEN);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _ac_output_info_page_del_key(void *parameter)
{
    char SendBuff[30];


    rt_sprintf(SendBuff, AC_CHANNEL_SET_TXT_COLOR, (ACChannelNums%4), TXT_BLACK);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    ACChannelNums = (ACChannelNums + 7)%8;
    rt_sprintf(SendBuff, AC_CHANNEL_SET_TXT_COLOR, (ACChannelNums%4), TXT_GREEN);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _ac_output_info_page_s1_key(void *parameter)
{
    uint16_t ControlFlag = get_data_center_info()->ACData.OutputControlFlag;
    rt_event_t SendEvent = get_modbus_control_event();
    rt_event_t RecEvent = get_synch_data_event();

    // 状态切换
    ControlFlag ^= (0x0001 << ACChannelNums);

    get_data_center_info()->ACData.OutputControlFlag = ControlFlag;

    // 发送状态切换事件
    rt_event_send(SendEvent, MODBUS_CONTROL_AC_OUTPUT_CONTROL);
    rt_event_send(RecEvent, SYNCH_ACB_OUTPUT_CONTROL_EVENT);

}

/*****************************************************************/

#define DEVICE_INFO_SHOW        "x%d.txt=\"%d\""
#define DEVICE_VERSION_SHOW     "x%d.txt=\"%d.%02d\""
void _device_info_page_show_backgroud(void *parameter)
{
    int i = 0;
    char SendBuff[30] = { 0 };
    uint32_t TempArray[6] = {0};
    Device_Saving_Parameter_t Temp = get_data_center_info()->DeviceParameter;

    LCDDevice.LCDUpdateInteval = 100;

    TempArray[0] = Temp.DeviceNumber;
    TempArray[1] = Temp.GatewayAddress;
    TempArray[2] = Temp.GatewayBaudrate;
    TempArray[4] = get_data_center_info()->RunningParameter.BoardSoftwareVersion;
    TempArray[5] = get_data_center_info()->RunningParameter.BMSSoftware;

    rt_sprintf(SendBuff, "page %s", DEVICE_INFO_PAGE_I);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    for(i = 0; i < 3; i++)
    {
        rt_sprintf(SendBuff, DEVICE_INFO_SHOW, i, TempArray[i]);
        lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
    }

    for(i = 4; i < 6; i++)
    {
        rt_sprintf(SendBuff, DEVICE_VERSION_SHOW, i, TempArray[i]/100, TempArray[i]%100);
        lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
    }

    // 防止测试过程中，突发报警将显示屏切换过去
    SET_BIT(LCDDevice.LCDGloablFlag, LCD_BURST_EVENT_DISABLE_FLAG);
}

#define GPIO_LEVEL_MARK     "LM%d.val=%d"
#define GPIO_CONTROL_MARK   "LM%d.txt=\"0x%02X\""
void _device_info_page_update_data(void *parameter)
{
    uint8_t LevelMark[16] = { 0 };
    char SendBuff[20];
    char *GPIOOutMapping[] = {HOLD_ON, INVERT_RC, PRECHARGE_CONTROL, BAT_CONTROL, CHARGE_CONTROL, RS485_RTC, WK2124_SCS, WDG};
    char *GPIOInputMapping[] = {AC_SW_IN};
    AC_Board_Data_t *ACData = &get_data_center_info()->ACData;

    // 读取输出寄存器
    for(int i = 0; i < sizeof(GPIOOutMapping)/sizeof(GPIOOutMapping[0]); i++)
        LevelMark[i] = gpio_read_output(GPIOOutMapping[i]);

    // 显示AC板状态
    LevelMark[8] = ACData->ACSWState;
    LevelMark[9] = ACData->ACState;

    // 读取输入寄存器
    for(int i = 0; i < sizeof(GPIOInputMapping)/sizeof(GPIOInputMapping[0]); i++)
        LevelMark[i + 10] = gpio_read_input(GPIOInputMapping[i]);

    // 显示控制状态
    LevelMark[14] = (uint8_t)(get_data_center_info()->OutputSlotData.OutputControlFlag);
    LevelMark[15] = ACData->OutputControlFlag;

    for(int i = 0; i < 11; i++)
    {
        rt_sprintf(SendBuff, GPIO_LEVEL_MARK, i, LevelMark[i]);
        lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
    }

    for(int i = 14; i < 16; i++)
    {
        rt_sprintf(SendBuff, GPIO_CONTROL_MARK, i, LevelMark[i]);
        lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
    }

}

void _device_info_page_add_key(void *parameter)
{
    lcd_page_switch(LCD_DEVICE_INFO_PAGE2);
}

void _device_info_page_del_key(void *parameter)
{
    lcd_page_switch(LCD_DEVICE_SETTING_PAGE);
}



void _device_info_page2_show_backgroud(void *parameter)
{
    char SendBuff[20];

    rt_sprintf(SendBuff, "page %s", DEVICE_INFO_PAGE2_I);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

#define DEVICE_INFO_PAGE2_TEMP_UPDATE    "x%d.txt=\"%d.%d℃\""
#define DEVICE_INFO_PAGE2_UPDATA         "x%d.txt=\"%d\""
#define DEVICE_INFO_PAGE2_AC_STATE      "x5.txt=\"%s\""
void _device_info_page2_update_data(void *parameter)
{
    char SendBuff[20];
    uint16_t TxtMark[6] = {0};
    Power_Board_Data_t *PBIData = &get_data_center_info()->PowerBoardData;

    TxtMark[0] = PBIData->CavityTemp;
    TxtMark[1] = PBIData->ChargeMOSTemp;
    TxtMark[3] = PBIData->DischargeMOS1Temp;
    TxtMark[4] = PBIData->DischargeMOS2Temp;
    TxtMark[2] = get_data_center_info()->ACData.OutputMaxChannelNums;
    TxtMark[5] = get_data_center_info()->ACData.BoardConnect;

    for(int i = 0; i < sizeof(TxtMark)/sizeof(TxtMark[0]); i++)
    {
        if(i == 2)
            rt_sprintf(SendBuff, DEVICE_INFO_PAGE2_UPDATA, i, TxtMark[i]);
        else if(i == 5)
            rt_sprintf(SendBuff, DEVICE_INFO_PAGE2_AC_STATE, TxtMark[i] == SET ? "CONNC" : "DISC");
        else
            rt_sprintf(SendBuff, DEVICE_INFO_PAGE2_TEMP_UPDATE, i, TxtMark[i]/10, TxtMark[i]%10);

        lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
    }

    _device_info_page_update_data(RT_NULL);
}

void _device_info_page2_add_key(void *parameter)
{
    lcd_page_switch(LCD_DEVICE_SETTING_PAGE);
}

void _device_info_page2_del_key(void *parameter)
{
    lcd_page_switch(LCD_DEVICE_INFO_PAGE);
}


/*****************************************************************/
void __lcd_nop_page(void *parameter)
{
    return;
}

void __jump_menu_page(void *parameter)
{
    lcd_page_switch(LCD_MENU_PAGE);
}
void __jump_battery_info_page(void *parameter)
{
    lcd_page_switch(LCD_BATTERY_INFO_PAGE);
}

/*****************************对外输出控制界面************************************/

int8_t PowerSwitch = 0;            // 选中的开关编号
#define POWER_24_SWITCH             "sw%d.val=%d"                    //控制24V对外输出
#define PWOER_SWITCH_COLOR          "t%d.pco=%d"

void _output_control_page_show_background(void *parameter)
{
    char SendBuff[20] = {0};
    PowerSwitch = 0;

    rt_sprintf(SendBuff, "page %s", SLOT_CONTROL_PAGE_I);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, "sw0.pco=%d", COLOR_WHITE);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, PWOER_SWITCH_COLOR, PowerSwitch, COLOR_GREEN);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _output_control_page_update_data(void *paramter)
{
    char SendBuff[20] = {0};
    uint16_t ControlFlag = get_data_center_info()->OutputSlotData.OutputControlFlag;

    for(int i = 0; i < MAX_OUTPUT_CHANNEL; i++)
    {
        if(ControlFlag & (0x0001 << i))
            rt_sprintf(SendBuff, POWER_24_SWITCH, i, SET);
        else
            rt_sprintf(SendBuff, POWER_24_SWITCH, i, RESET);

        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

void _output_control_page_add_key(void *parameter)
{
    uint8_t NextPowerSwitch = (PowerSwitch + 1) % 8;

    char SendBuff[20] = {0};


    rt_sprintf(SendBuff, PWOER_SWITCH_COLOR, PowerSwitch, COLOR_BLACK);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, PWOER_SWITCH_COLOR, NextPowerSwitch, COLOR_GREEN);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    PowerSwitch = NextPowerSwitch;
}

void _output_control_page_del_key(void *parameter)
{
    uint8_t NextPowerSwitch = (PowerSwitch - 1 + 8) % 8;

    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, PWOER_SWITCH_COLOR, PowerSwitch, COLOR_BLACK);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, PWOER_SWITCH_COLOR, NextPowerSwitch, COLOR_GREEN);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    PowerSwitch = NextPowerSwitch;
}


void _output_control_page_s1_key(void *parameter)
{
    char SendBuff[20] = {0};
    uint16_t ControlFlag = get_data_center_info()->OutputSlotData.OutputControlFlag;

    // 某一位发生跳变
    ControlFlag = ControlFlag ^ (0x0001 << PowerSwitch);

    // 刷新这一位显示
    if(ControlFlag & (0x0001 << PowerSwitch))
    {
        rt_sprintf(SendBuff, POWER_24_SWITCH, PowerSwitch, SET);
        set_slot_control(PowerSwitch);
    }
    else
    {
        rt_sprintf(SendBuff, POWER_24_SWITCH, PowerSwitch, RESET);
        reset_slot_control(PowerSwitch);
    }

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    get_data_center_info()->OutputSlotData.OutputControlFlag = ControlFlag;

}

/********************************************************************************************/
#define SUBWIDGET_MAX_NUM           6                   // 控件下的子控件数量最多设为6个
#define SELECT_TITLE_WIDGET         "t%d.borderc=%d"    // 设置选中的边框颜色
#define SELECT_PARAMETER_WIDGET     "va0.val=%d"        // 设置字符控件闪烁
uint16_t ModbusAddress;
uint32_t ModbusBaudrate, DebugBaudrate;

// 参数控件
typedef struct
{
    uint8_t SubWidgetNums;          // 子控件数目
    uint8_t CurrentIndex;           // 当前控件索引
    uint8_t WidgetIDTable[SUBWIDGET_MAX_NUM];   // 子控件ID列表
}ParameterWidget;

// 参数控件列表
ParameterWidget ParameterTable [] =
{
        {
                .SubWidgetNums = 3,
                .CurrentIndex = 0,
                .WidgetIDTable = {7, 8, 9}
        },

        {
                .SubWidgetNums = 1,
                .CurrentIndex = 0,
                .WidgetIDTable = {13}
        },

        {
                .SubWidgetNums = 1,
                .CurrentIndex = 0,
                .WidgetIDTable = {12}
        }
};

// 参数标题ID栏
uint8_t TitleIDTable[] = {0, 1, 2};

typedef enum
{
    WIDGET_TITLE = 0x00,
    WIDGET_PARAMETER
}WidgetType;


// 当前关注的控件
struct
{
    uint8_t     Column;     // 聚焦的行
    WidgetType  Type;       // 聚焦的类型
    uint8_t     ID;         // 聚焦的ID
}FocusWidget;

/**
 * 用于使能字符控件的定时器是否启动
 * @param State
 */
void enable_widget_twinckle(FunctionalState State)
{
    char SendBuff[20] = {0};
    rt_sprintf(SendBuff, "tm0.en=%d", State);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

/**
 * 设置指定标题栏窗口为指定颜色
 * @param WidgetID
 * @param Color
 */
void select_title_widget(uint8_t WidgetID, uint16_t Color)
{
    char SendBuff[20] = {0};

    if(FocusWidget.Type != WIDGET_TITLE)
        return;

    rt_sprintf(SendBuff, SELECT_TITLE_WIDGET, WidgetID, Color);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

/**
 * 选中指定字符控件进行闪烁
 * @param WidgetID
 * @param Color
 */
void select_parameter_widget(uint8_t WidgetID)
{
    char SendBuff[20] = {0};

    if(FocusWidget.Type != WIDGET_PARAMETER)
        return;

    rt_sprintf(SendBuff, SELECT_PARAMETER_WIDGET, WidgetID);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _device_setting_page_show_background(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", DEVICE_SETTING_PAGE_I);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    ModbusAddress = get_data_center_info()->DeviceParameter.GatewayAddress;
    ModbusBaudrate = get_data_center_info()->DeviceParameter.GatewayBaudrate;
    DebugBaudrate = get_data_center_info()->DeviceParameter.DebugBaudrate;

    // 设置初始化
    FocusWidget.Type = WIDGET_TITLE;
    FocusWidget.ID = TitleIDTable[0];
    FocusWidget.Column = 0;

    select_title_widget(FocusWidget.ID, COLOR_GREEN);
}

#define MODBUS_ADDRESS_CHAR_WIDGET      "A%d.txt=\"%d\""
void __update_modbus_address_data(void)
{
    char SendBuff[20] = {0};
    uint8_t Address = ModbusAddress;
    uint8_t WidgetLength = ParameterTable[0].SubWidgetNums;

    for(int i = 0; i < WidgetLength; i++)
    {
        rt_sprintf(SendBuff, MODBUS_ADDRESS_CHAR_WIDGET, i, (Address % 10));
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));

        Address = Address / 10;
    }
}

#define MODBUS_BAUDRATE_CHAR_WIDGET      "B0.txt=\"%d\""
void __update_modbus_baudrate_data(void)
{
    char SendBuff[20] = {0};
    uint32_t Baudrate = ModbusBaudrate;

    rt_sprintf(SendBuff, MODBUS_BAUDRATE_CHAR_WIDGET, (Baudrate));
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

#define DEBUG_BAUDRATE_CHAR_WIDGET      "D0.txt=\"%d\""
void __update_debug_baudrate_data(void)
{
    char SendBuff[20] = {0};
    uint32_t Baudrate = DebugBaudrate;

    rt_sprintf(SendBuff, DEBUG_BAUDRATE_CHAR_WIDGET, (Baudrate));
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _device_setting_page_update_data(void *parameter)
{
    // 更新MODBUS地址数据
    __update_modbus_address_data();

    // 更新MODBUS波特率数据
    __update_modbus_baudrate_data();

    // 更新
    __update_debug_baudrate_data();
}

// 校验设置的地址是否合法
uint16_t check_address(uint8_t Address)
{
    uint8_t HundredBit, DecadeBit, UnitBit;
    uint16_t ModbusAddress = Address;

    // 地址小于255 合法直接退出
    if(ModbusAddress < 0xFF && ModbusAddress > 0)
        return ModbusAddress;

    // 不合法，需要检验
    HundredBit = ModbusAddress / 100;
    DecadeBit  = (ModbusAddress % 100) / 10;
    UnitBit    = ModbusAddress % 10;

    if(DecadeBit > 5)
        DecadeBit = 5;

    if(UnitBit > 4)
        UnitBit = 4;

    ModbusAddress = HundredBit*100 + DecadeBit*10 + UnitBit;
    return ModbusAddress;
}

void __modbus_widget_add_key(void)
{
    uint16_t Address = ModbusAddress;
    uint8_t HundredBit, DecadeBit, UnitBit;

    HundredBit = Address / 100;
    DecadeBit  = (Address % 100) / 10;
    UnitBit    = Address % 10;

    switch(ParameterTable[FocusWidget.Column].CurrentIndex)
    {
        case 2: // 调整百位
            HundredBit = (HundredBit + 1) % 3;
            break;

        case 1: // 调整十位
            if(HundredBit == 2)
                DecadeBit = (DecadeBit + 1) % 6;
            else
                DecadeBit = (DecadeBit + 1) % 10;
            break;

        case 0: //调整个位
            if(HundredBit == 2 && DecadeBit == 5)
                UnitBit = (UnitBit + 1) % 5;
            else
                UnitBit = (UnitBit + 1) % 10;
            break;
    }

    Address = HundredBit*100 + DecadeBit*10 + UnitBit;

    // 检查地址合法并保存
    ModbusAddress = check_address(Address);
}

void __modbus_baudrate_add_key(void)
{
    uint32_t Baud = ModbusBaudrate;

    switch(Baud)
    {
        case 2400:
            Baud = 4800;
            break;
        case 4800:
            Baud = 9600;
            break;
        case 9600:
            Baud = 115200;
            break;
        case 115200:
            Baud = 2400;
            break;
        default:
            Baud = 9600;
            break;
    }

    ModbusBaudrate = Baud;
}

void _device_setting_page_add_key(void *parameter)
{
    if(FocusWidget.Type == WIDGET_TITLE)
    {
        select_title_widget(FocusWidget.ID, COLOR_BLACK);
        FocusWidget.ID = (FocusWidget.ID == 2)? 0 : (FocusWidget.ID + 1);
        FocusWidget.Column = (FocusWidget.Column == 2)? 0 : (FocusWidget.Column + 1);
        select_title_widget(FocusWidget.ID, COLOR_GREEN);
    }
    else if(FocusWidget.Type == WIDGET_PARAMETER)
    {
        switch(FocusWidget.Column)
        {
            case 0:
                __modbus_widget_add_key();
                break;
            case 1:
                __modbus_baudrate_add_key();
                break;
        }
    }
}

void __modbus_widget_del_key(void)
{
    uint16_t Address = ModbusAddress;
    uint8_t HundredBit, DecadeBit, UnitBit;

    HundredBit = Address / 100;
    DecadeBit  = (Address % 100) / 10;
    UnitBit    = Address % 10;

    switch(ParameterTable[FocusWidget.Column].CurrentIndex)
    {
        case 2: // 调整百位
            HundredBit = (HundredBit + 2) % 3;
            break;

        case 1: // 调整十位
            if(HundredBit == 2)
                DecadeBit = (DecadeBit + 5) % 6;
            else
                DecadeBit = (DecadeBit + 9) % 10;
            break;

        case 0: //调整个位
            if(HundredBit == 2 && DecadeBit == 5)
                UnitBit = (UnitBit + 4) % 5;
            else
                UnitBit = (UnitBit + 9) % 10;
            break;
    }

    Address = HundredBit*100 + DecadeBit*10 + UnitBit;

    // 检查地址合法并保存
    ModbusAddress = check_address(Address);
}

void __modbus_baudrate_del_key(void)
{
    uint32_t Baud = ModbusBaudrate;

    switch(Baud)
    {
        case 2400:
            Baud = 115200;
            break;
        case 4800:
            Baud = 2400;
            break;
        case 9600:
            Baud = 4800;
            break;
        case 115200:
            Baud = 9600;
            break;
        default:
            Baud = 9600;
            break;
    }

    ModbusBaudrate = Baud;
}

void _device_setting_page_del_key(void *parameter)
{
    if(FocusWidget.Type == WIDGET_TITLE)
    {
        // 上下切换选项
        select_title_widget(FocusWidget.ID, COLOR_BLACK);
        FocusWidget.ID = (FocusWidget.ID == 0)? 2 : (FocusWidget.ID - 1);
        FocusWidget.Column = (FocusWidget.Column == 0)? 2 : (FocusWidget.Column - 1);
        select_title_widget(FocusWidget.ID, COLOR_GREEN);
    }
    else if(FocusWidget.Type == WIDGET_PARAMETER)
    {
        switch(FocusWidget.Column)
        {
            case 0:
                __modbus_widget_del_key();
                break;
            case 1:
                __modbus_baudrate_del_key();
                break;
        }
    }
}

#define SET_PARAMETER_APH       "b[%d].aph=%d"
#define APH_ZERO                0
#define APH_ENTIRE              127

void set_parameter_widget_aph(uint8_t Aph)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, SET_PARAMETER_APH, FocusWidget.ID, Aph);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _device_setting_page_s1_key(void *parameter)
{
    if(FocusWidget.Type == WIDGET_TITLE)
    {
        // 标题栏切换到参数栏
        FocusWidget.ID = ParameterTable[FocusWidget.Column].WidgetIDTable[0];
        ParameterTable[FocusWidget.Column].CurrentIndex = 0;
        FocusWidget.Type = WIDGET_PARAMETER;

        select_parameter_widget(FocusWidget.ID);

        // 使能闪烁
        enable_widget_twinckle(ENABLE);
    }
    // 字控件切换闪烁
    else if(FocusWidget.Type == WIDGET_PARAMETER)
    {
       // 将当前闪烁的控件强制显性
       enable_widget_twinckle(DISABLE);
       set_parameter_widget_aph(APH_ENTIRE);

       if(ParameterTable[FocusWidget.Column].CurrentIndex == ParameterTable[FocusWidget.Column].SubWidgetNums - 1)
           ParameterTable[FocusWidget.Column].CurrentIndex = 0;
       else
           ParameterTable[FocusWidget.Column].CurrentIndex++;

       // 更新选中的控件 Column指向第几行的控件， CurrentIndex指向需要闪烁的控件
       FocusWidget.ID = ParameterTable[FocusWidget.Column].WidgetIDTable[ParameterTable[FocusWidget.Column].CurrentIndex];
       select_parameter_widget(FocusWidget.ID);
       enable_widget_twinckle(ENABLE);
    }
}

void _device_setting_check_update(void)
{
    Device_Saving_Parameter_t *Data = &get_data_center_info()->DeviceParameter;
    if(Data->DebugBaudrate != DebugBaudrate || Data->GatewayAddress != ModbusAddress ||\
       Data->GatewayBaudrate != ModbusBaudrate)
    {
        if(Data->DebugBaudrate != DebugBaudrate)
        {
            Data->DebugBaudrate = DebugBaudrate;
        }

        if(Data->GatewayAddress != ModbusAddress)
        {
            rt_event_t SendEvent = get_modbus_control_event();
            Data->GatewayAddress = ModbusAddress;

            rt_event_send(SendEvent, MODBUS_CONTROL_ADDRESS_EVENT);
        }

        if(Data->GatewayBaudrate != ModbusBaudrate)
        {
            rt_event_t SendEvent = get_modbus_control_event();
            Data->GatewayBaudrate = ModbusBaudrate;

            rt_event_send(SendEvent, MODBUS_CONTROL_BAUDRATE_EVENT);
        }

        save_device_parameter();
    }
}

void _device_setting_page_s2_key(void *parameter)
{
    if(FocusWidget.Type == WIDGET_TITLE)
    {
        __jump_battery_info_page(RT_NULL);
    }
    else if(FocusWidget.Type == WIDGET_PARAMETER)
    {
        // 停止闪烁
        enable_widget_twinckle(DISABLE);

        // 强制设置为显示阶段
        set_parameter_widget_aph(APH_ENTIRE);

        // 切换到标题栏
        FocusWidget.ID = TitleIDTable[FocusWidget.Column];
        FocusWidget.Type = WIDGET_TITLE;

        // 对比是否需要更新
        _device_setting_check_update();
    }
}

/********************************************************************************************/
//更新标题栏信息 通讯状态以及软件版本号
#define TITLE_BUTTON_SWITCH     "Tbt%d.val=%d"
#define TITLE_VERSION_UPDATE    "Tx0.val=%d"
void __update_title_info(void)
{
    char SendBuff[20] = {0};
    uint8_t Flag = SET;

    Device_Running_Parameter_t Data = get_data_center_info()->RunningParameter;

    if(rt_tick_get() - Data.GatewayTick > 30*1000)
        Flag = RESET;

    rt_sprintf(SendBuff, TITLE_BUTTON_SWITCH, 0, (Flag == SET)?0:1);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, TITLE_BUTTON_SWITCH, 1, (Data.BMSStatus == BMS_NORMAL)?0:1);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, TITLE_VERSION_UPDATE, Data.BoardSoftwareVersion);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}


//处理界面显示刷新
void __update_handle(void)
{
    if(LCDDevice.LCDPageSwitchFlag)
    {
        // 清空禁止突发跳转标志
        CLEAR_BIT(LCDDevice.LCDGloablFlag, LCD_BURST_EVENT_DISABLE_FLAG);

        if(LCDDevice.show_background != RT_NULL)
            LCDDevice.show_background(&LCDDevice);

        //更新后，强制刷新界面
        LCDDevice.UpdateTick = 0;
        LCDDevice.LCDPageSwitchFlag = RT_FALSE;

        LCDDevice.TimeoutTick = rt_tick_get();
    }

    //定时刷新界面
    if(rt_tick_get() - LCDDevice.UpdateTick > LCDDevice.LCDUpdateInteval)
    {
        __update_title_info();

        if(LCDDevice.update_page != RT_NULL)
            LCDDevice.update_page(&LCDDevice);

        LCDDevice.UpdateTick = rt_tick_get();
    }

    // 执行页面超时函数
    if(rt_tick_get() - LCDDevice.TimeoutTick > 30000)
    {
        if(LCDDevice.timeout != RT_NULL)
            LCDDevice.timeout(RT_NULL);
    }
}

//处理按键事件
void __key_event_handle(void)
{
    rt_event_t ReEvent = get_interrupt_anti_shake_event();
    rt_uint32_t ReceiveEvent = 0;

    //通过按键对页面进行切换
    if(rt_event_recv(ReEvent, REMOTE_KEY_ALL_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR,
            RT_WAITING_NO, &ReceiveEvent) == RT_EOK)
    {
        LCDDevice.TimeoutTick = rt_tick_get();

        if(ReceiveEvent & REMOTE_KEY_FUNC_EVENT)
        {
            LOG_D("FUNC KEY Pressed\n.");
            if(LCDDevice.function_key != RT_NULL)
                LCDDevice.function_key(&LCDDevice);
        }

        if(ReceiveEvent & REMOTE_KEY_ADD_EVENT)
        {
            LOG_D("ADD KEY Pressed\n.");
            if(LCDDevice.add_key != RT_NULL)
                LCDDevice.add_key(&LCDDevice);
        }

        if(ReceiveEvent & REMOTE_KEY_DEL_EVENT)
        {
            LOG_D("DEL KEY Pressed\n.");
            if(LCDDevice.del_key != RT_NULL)
                LCDDevice.del_key(&LCDDevice);
        }

        if(ReceiveEvent & REMOTE_KEY_S1_EVENT)
        {
            LOG_D("S1 KEY Pressed\n.");
            if(LCDDevice.s1_key != RT_NULL)
                LCDDevice.s1_key(&LCDDevice);
        }

        if(ReceiveEvent & REMOTE_KEY_S2_EVENT)
        {
            LOG_D("S2 KEY Pressed\n.");
            if(LCDDevice.s2_key != RT_NULL)
                LCDDevice.s2_key(&LCDDevice);
        }
    }
}

//处理突发事件 比如报警、比如超时返回。。。
void __burst_event_handle(void)
{
    uint32_t TempFlag = get_data_center_info()->PowerBoardData.ControlFlag;
    uint32_t CurrentFlag = LCDDevice.AbnormalFlag;
    uint32_t NewTriggleFlag = (CurrentFlag ^ TempFlag) & (~CurrentFlag);

    // 屏蔽一些不需要的“报警”
    NewTriggleFlag &= ~((0x0001 << ALARM_DEVICE_SLEEP_MODE));

    // 检测是否新的标志位置高了 触发突发切换
    if(NewTriggleFlag)
    {
        if(IS_ENABLE_BURST_EVENT(LCDDevice.LCDGloablFlag) == DISABLE)
            return;

        if((NewTriggleFlag & (0x0001 << ALARM_AC_SHORT_CIRCUIT)) || (NewTriggleFlag & (0x0001 << ALARM_SEVER_DISCHARGE)))
            lcd_page_switch(LCD_ALARM_INFO_PAGE2);
        else if(NewTriggleFlag & (0x0001 << ALARM_BMS_VOLTAGE_OPEN_CIRCUIT))
            lcd_page_switch(LCD_ALARM_INFO_PAGE4);
        else if(NewTriggleFlag & (0x0001 << ALARM_BMS_TEMP_OPEN_CIRCUIT))
            lcd_page_switch(LCD_ALARM_INFO_PAGE3);
        else
            lcd_page_switch(LCD_ALARM_INFO_PAGE1);

    }
    // 记录新报警标志位
    LCDDevice.AbnormalFlag = TempFlag;
}

//将LCD各个按键功能初始化设置为空操作指针
void __init_lcd_key_function(void)
{
    LCDDevice.add_key = __lcd_nop_page;
    LCDDevice.del_key = __lcd_nop_page;
    LCDDevice.function_key = __lcd_nop_page;
    LCDDevice.update_page = __lcd_nop_page;
    LCDDevice.show_background = __lcd_nop_page;
    LCDDevice.s1_key = __lcd_nop_page;
    LCDDevice.s2_key = __jump_battery_info_page;
    LCDDevice.timeout = __jump_battery_info_page;
}


//用于在主循环中切换页面
void lcd_page_switch(LCDPage_e Page)
{
    if(LCDDevice.LCDCurrentPage == Page)
        return;

    LCDDevice.add_key = __lcd_nop_page;
    LCDDevice.del_key = __lcd_nop_page;
    LCDDevice.function_key = __jump_menu_page;
    LCDDevice.update_page = __lcd_nop_page;
    LCDDevice.show_background = __lcd_nop_page;
    LCDDevice.s1_key = __lcd_nop_page;
    LCDDevice.s2_key = __jump_battery_info_page;
    LCDDevice.timeout = __jump_battery_info_page;
    switch(Page)
    {
        case LCD_BATTERY_INFO_PAGE:
            LCDDevice.show_background = _battery_info_page_show_background;
            LCDDevice.update_page = _battery_info_page_update_data;
            LCDDevice.function_key = __jump_menu_page;
//            LCDDevice.s1_key = _battery_info_page_s1_key;
//            LCDDevice.s2_key = _battery_info_page_s2_key;
            LCDDevice.timeout = __lcd_nop_page;
            break;
        case LCD_MENU_PAGE:
            LCDDevice.add_key = _menu_page_add_key;
            LCDDevice.del_key = _menu_page_del_key;
            LCDDevice.show_background = _menu_page_show_backgroud;
            LCDDevice.s1_key = _menu_page_s1_key;
            LCDDevice.s2_key = _menu_page_s2_key;
            break;
        case LCD_BATTERY_SINGLE_INFO_PAGE:
            LCDDevice.add_key = _battery_single_info_page_add_key;
            LCDDevice.del_key = _battery_single_info_page_del_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.update_page = _battery_single_info_page_update_date;
            LCDDevice.show_background = _battery_single_info_page_show_backgroud;
            LCDDevice.s1_key = __lcd_nop_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;
        case LCD_ALARM_INFO_PAGE1:
            LCDDevice.show_background = _alarm_info_page1_show_background;
            LCDDevice.update_page = _alarm_info_page1_update_data;
            LCDDevice.del_key = _alarm_info_page1_del_key;
            LCDDevice.add_key = _alarm_info_page1_add_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;
        case LCD_ALARM_INFO_PAGE2:
            LCDDevice.show_background = _alarm_info_page2_show_background;
            LCDDevice.update_page = _alarm_info_page2_update_data;
            LCDDevice.add_key = _alarm_info_page2_add_key;
            LCDDevice.del_key = _alarm_info_page2_del_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;
        case LCD_ALARM_INFO_PAGE3:
            LCDDevice.show_background = _alarm_info_page3_show_background;
            LCDDevice.update_page = _alarm_info_page3_update_data;
            LCDDevice.del_key = _alarm_info_page3_del_key;
            LCDDevice.add_key = _alarm_info_page3_add_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;

        case LCD_ALARM_INFO_PAGE4:
            LCDDevice.show_background = _alarm_info_page4_show_background;
            LCDDevice.update_page = _alarm_info_page4_update_data;
            LCDDevice.del_key = _alarm_info_page4_del_key;
            LCDDevice.add_key = _alarm_info_page4_add_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;

        case LCD_SLOT_DATA_PAGE:
        case LCD_SLOT_CONTROL_PAGE:
            LCDDevice.show_background = _slot_control_info_page_show_backgroud;
            LCDDevice.update_page = _slot_control_info_page_update_data;
            LCDDevice.add_key = _slot_control_info_page_add_key;
            LCDDevice.del_key = _slot_control_info_page_del_key;
            LCDDevice.s1_key = _slot_control_info_page_s1_key;
            break;

        case LCD_AC_OUTPUT_DATA_PAGE:
        case LCD_AC_OUTPUT_CONTROL_PAGE:
            LCDDevice.show_background = _ac_output_info_page_show_backgroud;
            LCDDevice.update_page = _ac_output_info_page_update_data;
            LCDDevice.add_key = _ac_output_info_page_add_key;
            LCDDevice.del_key = _ac_output_info_page_del_key;
            LCDDevice.s1_key = _ac_output_info_page_s1_key;
            break;

        case LCD_DEVICE_INFO_PAGE:
            LCDDevice.show_background = _device_info_page_show_backgroud;
            LCDDevice.update_page = _device_info_page_update_data;
            LCDDevice.add_key = _device_info_page_add_key;
            LCDDevice.del_key = _device_info_page_del_key;
            LCDDevice.timeout = __lcd_nop_page;
            break;

        case LCD_DEVICE_INFO_PAGE2:
            LCDDevice.show_background = _device_info_page2_show_backgroud;
            LCDDevice.update_page = _device_info_page2_update_data;
            LCDDevice.add_key = _device_info_page2_add_key;
            LCDDevice.del_key = _device_info_page2_del_key;
            LCDDevice.timeout = __lcd_nop_page;
            break;

        case LCD_DEVICE_SETTING_PAGE:
            LCDDevice.show_background = _device_setting_page_show_background;
            LCDDevice.update_page = _device_setting_page_update_data;
            LCDDevice.add_key = _device_setting_page_add_key;
            LCDDevice.del_key = _device_setting_page_del_key;
            LCDDevice.s1_key = _device_setting_page_s1_key;
            LCDDevice.s2_key = _device_setting_page_s2_key;
            break;

        default:
            break;
    }

    LCDDevice.LCDCurrentPage = Page;
    LCDDevice.LCDPageSwitchFlag = RT_TRUE;
}

void LCD_thread_entery(void *parameter)
{
    __lcd_screen_init(LCD_DEVICE_NAME);
    __init_lcd_key_function();
    rt_event_t SendEvent = get_watchdog_event();

    //初始切换到主体信息界面
    lcd_page_switch(LCD_BATTERY_INFO_PAGE);
    while(1)
    {
        __burst_event_handle();
        __update_handle();
        __key_event_handle();

        rt_event_send(SendEvent, WATCHDOG_SCREEN_EVENT);
        rt_thread_delay(20);
    }
}

static uint8_t LCDThreadStack[LCD_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread lcd_thread;
static int lcd_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&lcd_thread, "lcd", LCD_thread_entery, RT_NULL, LCDThreadStack,
            LCD_THREAD_STACK_SIZE, LCD_THREAD_PRIORITY, LCD_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", lcd_thread.name);
        rt_thread_startup(&lcd_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(lcd_thread_init);
