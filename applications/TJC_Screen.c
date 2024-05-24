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

#define LCD_PAGE_UPDATE_TICK_INTERVAL       1000

typedef enum
{
    LCD_BATTERY_INFO_PAGE = 0x00,
    LCD_BATTERY_SINGLE_INFO_PAGE,
    LCD_ALARM_INFO_PAGE1,
    LCD_ALARM_INFO_PAGE2,
    LCD_ALARM_INFO_PAGE3,
    LCD_OUTPUT_CONTROL_PAGE,
    LCD_MENU_PAGE,
    LCD_OUTPUT_INFO_PAGE,
    LCD_CALIBRATION_PAGE,
    LCD_VOLTAGE_CALIBRATE_PAGE,
    LCD_CURRENT_CALIBRATE_PAGE,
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

    uint8_t LCDCurrentPage;        //LCD 当前页面
    uint8_t LCDPageSwitchFlag;     //是否进行切换操作

    uint32_t AbnormalFlag;          // 上一次报警标志位
    uint32_t LCDPageFlag;           //LCD中用于保存页面的一些标志位，用位表示，由各页面指定

    uint8_t BatteryNum;             // 当前显示中电池节数

}LCD_Device_t;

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
#define OUTPUT_CONTROL_PAGE_I       "page5"
#define OUTPUT_INFO_PAGE            "page6"
#define CALIBRATION_PAGE_I          "page7"

#define VOLTAGE_CALIBRATE_PAGE_I    "page10"
#define CURRENT_CALIBRATE_PAGE_I    "page11"
#define ALARM_INFO_PAGE3_I          "page12"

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

void _battery_info_page_s1_key(void *paramter)
{
    lcd_page_switch(LCD_OUTPUT_INFO_PAGE);
}


char *DeviceStatusMap[] = {"外部供电状态", "充电状态", "放电状态", "维护放电状态", "电池充电报警",
                            "电池放电报警", "电池异常"};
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

    Device_Saving_Parameter_t AddrData = get_data_center_info()->DeviceParameter;
    Power_Board_Data_t PowerData = get_data_center_info()->PowerBoardData;
    BMS_Data_t  BMSData = get_data_center_info()->BMSData;

//    UpdateData[0] = PowerData.DeviceStatus;
    UpdateData[1] = BMSData.bat_capiaity;
    UpdateData[2] = BMSData.bat_voltage_total;
    UpdateData[3] = PowerData.ChargingCurrent;
    UpdateData[4] = PowerData.DischargingCurrent;
    UpdateData[5] = AddrData.DeviceNumber;
    UpdateData[6] = AddrData.GatewayAddress;
//    UpdateData[7] = AddrData.ACOutputVoltage/100;
//    UpdateData[8] = ScreenData.ACOutputCurrent;
//    UpdateData[9] = ScreenData.ACLoardPower;

    __battery_info_page_update_devcie_status();

    for(int i = 1; i < 10; i++)
    {
        rt_sprintf(SendBuff, INFO_PAGE_UPDATE_FORMATE, BATTERY_INFO_PAGE_I, i, UpdateData[i]);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

/**********************MENU 界面********************************************/
#define MENU_PAGE_BUTTON_SWITCH     "click bt%d,1"          //切换按键状态

#define MAX_MENU_BUTTON_NUM      5                               //当前菜单界面一共五个选项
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
                                          LCD_ALARM_INFO_PAGE1, LCD_OUTPUT_CONTROL_PAGE, LCD_CALIBRATION_PAGE};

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

//void _alarm_info_page3_show_background(void *parameter)
//{
//    char SendBuff[20] = {0};
//
//    rt_sprintf(SendBuff, "page %s", ALARM_INFO_PAGE3_I);
//
//    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
//}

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
    uint8_t BatteryNum = get_data_center_info()->BMSData.bat_num;
    uint16_t TempLine = get_data_center_info()->BMSData.temp_line_open1;
    uint16_t VolatgeLine = get_data_center_info()->BMSData.bat_line_open1;

    //电压开路报警  温度开路报警
    for(int i = 0; i < BatteryNum; i++)
    {
        if(TempLine & (0x01 << i))
            rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, i, 1);
        else
            rt_sprintf(SendBuff, ALARM_INFO_PAGE1_UPDATE, i, 0);
        lcd_send_buff(SendBuff, rt_strlen(SendBuff));


        if(VolatgeLine & (1 << i))
            rt_sprintf(SendBuff, ALARM_INFO_PAGE2_V_SWITCH, i, 1);
        else
            rt_sprintf(SendBuff, ALARM_INFO_PAGE2_V_SWITCH, i, 0);

        lcd_send_buff(SendBuff, rt_strlen(SendBuff));
    }
}

void _alarm_info_page1_del_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE2);
}

void _alarm_info_page2_add_key(void *parameter)
{
    lcd_page_switch(LCD_ALARM_INFO_PAGE1);
}

/**********************校准设置选择 界面********************************************/
#define CALIBRATION_PAGE_BUTTON_SWITCH     "click bt%d,1"          //切换按键状态

#define MAX_CALIBRATION_BUTTON_NUM      3                               //当前界面一共两个个选项
#define VOLTAGE_CALIBRATION_PAGE_ACTIVE_FLAG       (0x0001 << 0)          //激活采样数据的功能，由S1触发，
                                                                          //触发后，禁止所有的按键操作
#define VOLTAGE_CALIBRATION_PAGE_RUNNING_FLAG      (0x0001 << 1)          //启动页面采集进度，并采集数据
#define VOLTAGE_CALUBRATION_PAGE_COMPLETE_FLAG     (0x0001 << 2)          //数据采集完成标志，进度显示完成
uint8_t CalibrationButtonID = 0;

void __set_calibration_key_function(void);
rt_err_t __current_zero_button_function(void);
rt_err_t __exit_button_function(void);
rt_err_t __complete_button_function(void);

/* 按钮回调函数 */
typedef rt_err_t (*button_callback_func)(void);
button_callback_func CalibrationCallback[MAX_CALIBRATION_BUTTON_NUM] = {
        __exit_button_function,
        __complete_button_function,
        __current_zero_button_function
};

void _calibration_page_show_background(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", CALIBRATION_PAGE_I);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    CalibrationButtonID = 2;

    rt_sprintf(SendBuff, "bt%d.val=1", CalibrationButtonID);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

}

void _calibration_page_update_data(void *parameter)
{
    if(LCDDevice.LCDPageFlag & VOLTAGE_CALIBRATION_PAGE_ACTIVE_FLAG)
    {
        //标志位设置
        LCDDevice.LCDPageFlag ^= VOLTAGE_CALIBRATION_PAGE_ACTIVE_FLAG;
        LCDDevice.LCDPageFlag |= VOLTAGE_CALIBRATION_PAGE_RUNNING_FLAG;

        LCDDevice.LCDUpdateInteval = 50;
    }

    if(LCDDevice.LCDPageFlag & VOLTAGE_CALIBRATION_PAGE_RUNNING_FLAG)
    {
        button_callback_func __callback_func = CalibrationCallback[CalibrationButtonID];

        // 当校准完成后，释放按键控制，同时清除标志位
        if(__callback_func() == RT_EOK)
        {
            LCDDevice.LCDPageFlag ^= VOLTAGE_CALIBRATION_PAGE_RUNNING_FLAG;
        }
    }
}

void _calibration_page_add_key(void *parameter)
{
    char SendBuff[20] = {0};

    //add 键按下，将当前按键切换一下状态，再对下一个按键进行一次切换
    rt_sprintf(SendBuff, MENU_PAGE_BUTTON_SWITCH, CalibrationButtonID);
    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));

    CalibrationButtonID = (CalibrationButtonID + 1)%MAX_CALIBRATION_BUTTON_NUM;

    rt_sprintf(SendBuff, CALIBRATION_PAGE_BUTTON_SWITCH, CalibrationButtonID);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _calibration_page_del_key(void *parameter)
{
    char SendBuff[20] = {0};

    //add 键按下，将当前按键切换一下状态，再对上一个按键进行一次切换
    rt_sprintf(SendBuff, CALIBRATION_PAGE_BUTTON_SWITCH, CalibrationButtonID);
    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));

    CalibrationButtonID = (CalibrationButtonID - 1 + MAX_CALIBRATION_BUTTON_NUM)%MAX_CALIBRATION_BUTTON_NUM;

    rt_sprintf(SendBuff, CALIBRATION_PAGE_BUTTON_SWITCH, CalibrationButtonID);
    lcd_send_buff((uint8_t *)SendBuff, rt_strlen(SendBuff));
}

void _calibration_page_s1_key(void *parametr)
{
    //置位标志位
    LCDDevice.LCDPageFlag |= VOLTAGE_CALIBRATION_PAGE_ACTIVE_FLAG;

    //禁止各按键功能, 除了S2的退出键
    __init_lcd_key_function();

    LCDDevice.update_page = _calibration_page_update_data;
}

//设置校准页面按键功能
void __set_calibration_key_function(void)
{
    LCDDevice.show_background = _calibration_page_show_background;
    LCDDevice.update_page = _calibration_page_update_data;
    LCDDevice.function_key = __jump_menu_page;
    LCDDevice.add_key = _calibration_page_add_key;
    LCDDevice.del_key = _calibration_page_del_key;
    LCDDevice.s1_key = _calibration_page_s1_key;
    LCDDevice.s2_key = __jump_battery_info_page;
}

/* 零点校准按钮按下回调函数 */
#define CALIBRATION_TEMP_NUMS        20
uint16_t CalibrationTempBuff[CALIBRATION_TEMP_NUMS] = {0};      //缓冲数组
uint16_t CalibrationSampleBuff[4] = {0};    //结果保存数组
rt_err_t __current_zero_button_function(void)
{
    static rt_tick_t Tick = 0;              // 按照一定时间间隔
    static int       Count = 0;             // 计数

    // 53ms采集一次
    if(rt_tick_get() - Tick < 53)
        return RT_EBUSY;

    // 获取到当前的采样值
    if(Count < CALIBRATION_TEMP_NUMS)
    {
        CalibrationTempBuff[Count++] = get_data_center_info()->RunningParameter.CurrentSampleValue;
        return RT_EBUSY;
    }

    // 采集完成
    bubble_sortArray(CalibrationTempBuff, CALIBRATION_TEMP_NUMS);
    Power_Board_Parameter_t *Setting = &get_data_center_info()->DeviceParameter.PowerBoardSetting;

    // 更新数值
    Setting->ChargingFitting.ZeroDrift = CalibrationTempBuff[0];
    Setting->DisChargingFitting.ZeroDrift = CalibrationTempBuff[CALIBRATION_TEMP_NUMS - 1];
    save_device_parameter();

    LOG_D("ChargingFitting ZeroDrift: %d", Setting->ChargingFitting.ZeroDrift);
    LOG_D("DisChargingFitting ZeroDrift %d", Setting->DisChargingFitting.ZeroDrift);

    Count = 0;

    //恢复按键功能
    __set_calibration_key_function();

    return RT_EOK;
}

rt_err_t __exit_button_function(void)
{
    lcd_page_switch(LCD_BATTERY_INFO_PAGE);
    return RT_EOK;
}

rt_err_t __complete_button_function(void)
{
    lcd_page_switch(LCD_MENU_PAGE);
    return RT_EOK;
}




/*********************安全栅输出显示界面***************************/
#define OUTPUT_INFO_PAGE_VOLTAGE_UPDATE         "v%d.txt=\"%d.%03d\""
#define OUTPUT_INFO_PAGE_CURRENT_UPDATE         "c%d.txt=\"%d\""
#define OUTPUT_INFO_PAGE_VOLTAGE_ERROR          "v%d.txt=\"%s\""
#define OUTPUT_INFO_PAGE_CURRENT_ERROR          "c%d.txt=\"%s\""

void _output_slot_info_page_show_backgroud(void *parameter)
{
    char SendBuff[20] = {0};

    rt_sprintf(SendBuff, "page %s", OUTPUT_INFO_PAGE);

    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}

void _output_slot_info_page_update_data(void *parameter)
{
    char SendBuff1[30] = {0};
    char SendBuff2[30] = {0};
    SingleSlotData_t *DisplayData = get_data_center_info()->OutputSlotData.SingleData;

    for(int i = 0; i < MAX_OUTPUT_CHANNEL; i++)
    {
        switch(DisplayData[i].Status)
        {
            case SLOT_STATUS_INIT:
            case SLOT_STATUS_NORMAL:
                rt_sprintf(SendBuff1, OUTPUT_INFO_PAGE_VOLTAGE_UPDATE, i, DisplayData[i].Voltage/1000, DisplayData[i].Voltage%1000);
                rt_sprintf(SendBuff2, OUTPUT_INFO_PAGE_CURRENT_UPDATE, i, DisplayData[i].Current);
                break;

            case SLOT_STATUS_CLOSE:
                rt_sprintf(SendBuff1, OUTPUT_INFO_PAGE_VOLTAGE_ERROR, i, "CLOSE");
                rt_sprintf(SendBuff2, OUTPUT_INFO_PAGE_CURRENT_ERROR, i, "CLOSE");
                break;

            case SLOT_STATUS_ERROR:
                rt_sprintf(SendBuff1, OUTPUT_INFO_PAGE_VOLTAGE_ERROR, i, "!ERROR");
                rt_sprintf(SendBuff2, OUTPUT_INFO_PAGE_CURRENT_ERROR, i, "!ERROR");
                break;
            default:
                break;
        }

        lcd_send_buff(SendBuff1, rt_strlen(SendBuff1));
        lcd_send_buff(SendBuff2, rt_strlen(SendBuff2));
    }

}

void _output_slot_info_page_s1_key(void *parameter)
{
    lcd_page_switch(LCD_BATTERY_INFO_PAGE);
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
#define COLOR_WHITE                 0xFFFF
#define COLOR_GREEN                 0x87E0
#define COLOR_BLACK                 0x0000

void _output_control_page_show_background(void *parameter)
{
    char SendBuff[20] = {0};
    PowerSwitch = 0;

    rt_sprintf(SendBuff, "page %s", OUTPUT_CONTROL_PAGE_I);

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


//更新标题栏信息 通讯状态以及软件版本号
#define TITLE_BUTTON_SWITCH     "Tbt%d.val=%d"
#define TITLE_VERSION_UPDATE    "Tx0.val=%d"
void __update_title_info(void)
{
    char SendBuff[20] = {0};

    Device_Running_Parameter_t Data = get_data_center_info()->RunningParameter;

    rt_sprintf(SendBuff, TITLE_BUTTON_SWITCH, 0, (Data.GatewayStatus == GATEWAY_NORMAL)?0:1);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, TITLE_BUTTON_SWITCH, 1, (Data.BMSStatus == BMS_NORMAL)?0:1);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));

    rt_sprintf(SendBuff, TITLE_VERSION_UPDATE, Data.BoardSoftwareVersion);
    lcd_send_buff(SendBuff, rt_strlen(SendBuff));
}


//处理界面显示刷新
void __update_handle(void)
{
    static rt_tick_t LCDUpdateTick = 0;
    if(LCDDevice.LCDPageSwitchFlag)
    {
        if(LCDDevice.show_background != RT_NULL)
            LCDDevice.show_background(&LCDDevice);

        //更新后，强制刷新界面
        LCDUpdateTick = 0;
        LCDDevice.LCDPageSwitchFlag = RT_FALSE;
    }

    //定时刷新界面
    if(rt_tick_get() - LCDUpdateTick > LCDDevice.LCDUpdateInteval)
    {
        __update_title_info();

        if(LCDDevice.update_page != RT_NULL)
            LCDDevice.update_page(&LCDDevice);

        LCDUpdateTick = rt_tick_get();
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

    // 检测是否新的标志位置高了 触发突发切换
    if((CurrentFlag ^ TempFlag) & (~CurrentFlag))
    {
        // 开路报警
        if((TempFlag & (0x0001 << ALARM_BMS_TEMP_OPEN_CIRCUIT)) || (TempFlag & (0x0001 << ALARM_BMS_VOLTAGE_OPEN_CIRCUIT)))
            lcd_page_switch(LCD_ALARM_INFO_PAGE2);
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
}


//用于在主循环中切换页面
void lcd_page_switch(LCDPage_e Page)
{
    LCDDevice.add_key = __lcd_nop_page;
    LCDDevice.del_key = __lcd_nop_page;
    LCDDevice.function_key = __jump_menu_page;
    LCDDevice.update_page = __lcd_nop_page;
    LCDDevice.show_background = __lcd_nop_page;
    LCDDevice.s1_key = __lcd_nop_page;
    LCDDevice.s2_key = __jump_battery_info_page;
    switch(Page)
    {
        case LCD_BATTERY_INFO_PAGE:
            LCDDevice.show_background = _battery_info_page_show_background;
            LCDDevice.update_page = _battery_info_page_update_data;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s1_key = _battery_info_page_s1_key;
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
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;
        case LCD_ALARM_INFO_PAGE2:
            LCDDevice.show_background = _alarm_info_page2_show_background;
            LCDDevice.update_page = _alarm_info_page2_update_data;
            LCDDevice.add_key = _alarm_info_page2_add_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;
        case LCD_OUTPUT_CONTROL_PAGE:
            LCDDevice.show_background = _output_control_page_show_background;
            LCDDevice.update_page = _output_control_page_update_data;
            LCDDevice.add_key = _output_control_page_add_key;
            LCDDevice.del_key = _output_control_page_del_key;
            LCDDevice.s1_key = _output_control_page_s1_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
            break;
        case LCD_OUTPUT_INFO_PAGE:
            LCDDevice.show_background = _output_slot_info_page_show_backgroud;
            LCDDevice.update_page = _output_slot_info_page_update_data;
            LCDDevice.s1_key = _output_slot_info_page_s1_key;
            break;

        case LCD_CALIBRATION_PAGE:
            LCDDevice.show_background = _calibration_page_show_background;
            LCDDevice.update_page = _calibration_page_update_data;
            LCDDevice.add_key = _calibration_page_add_key;
            LCDDevice.del_key = _calibration_page_del_key;
            LCDDevice.s1_key = _calibration_page_s1_key;
            LCDDevice.function_key = __jump_menu_page;
            LCDDevice.s2_key = __jump_battery_info_page;
        default:

            break;
    }

    LCDDevice.LCDPageSwitchFlag = RT_TRUE;
}

void LCD_thread_entery(void *parameter)
{
    __lcd_screen_init(LCD_DEVICE_NAME);
    rt_event_t SendEvent = get_watchdog_event();

    //初始切换到主体信息界面
    lcd_page_switch(LCD_BATTERY_INFO_PAGE);
    while(1)
    {
        __burst_event_handle();
        __update_handle();
        __key_event_handle();

        rt_event_send(SendEvent, WATCHDOG_SCREEN_EVENT);
        rt_thread_delay(10);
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
