/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-17     18197       the first version
 */
#include "output_slot.h"
#include "drv_pin.h"
#include "ads7142.h"
#include "board.h"
#include "global.h"

rt_err_t __slot_init(SlotID_e Slotx);

typedef struct {
    Output_Slot_t Slot[MAX_SLOT_NUM];     // 8路本安输出槽设置
    uint16_t OutputControl;                     // 控制8路本安输出，SET为打开， RESET为关闭
    uint16_t DataUpdateFlag;                    // 数据更新标志位，0~7位表示8路数据是否更新了
}OutputSlot_t;
OutputSlot_t OutputSlot;

/**
 * @brief 向指定输出槽，发送数据
 * @param Slotx         槽编号
 * @param data          发送的数据
 * @param data_lenth    数据长度
 * @return
 */
uint16_t slot_send(SlotID_e Slotx, void *data, uint16_t data_lenth)
{

    return 0;
}


/**
 * @brief 从指定输出槽读取数据
 * @param Slotx         槽编号
 * @return RT_EOK       通讯正常，数据同步到了数据中心
 *         RT_EBUSY     刚上电，无法正常通讯，需要延迟等待
 *         RT_ERROR     通讯出错
 *         RT_EEMPTY    设备被关闭，不能读
 */
rt_err_t __slot_read_single(SlotID_e Slotx)
{
    uint16_t TempVoltage = 0xFFFF;
    uint16_t TempCurrent = 0xFFFF;
    uint8_t Result;

    switch(OutputSlot.Slot[Slotx].SlotStatus)
    {
        case SLOT_STATUS_ERROR:                 // 当通讯故障时，尝试重启
            if(rt_tick_get() - OutputSlot.Slot[Slotx].RebootTimestamp > OutputSlot.Slot[Slotx].FaultRebootTimes*3000)
            {
                __slot_init(Slotx);
                // 故障重启一次，下一次重启时间延长
                OutputSlot.Slot[Slotx].FaultRebootTimes++;
                return RT_EBUSY;
            }
            return RT_ERROR;
            break;

        case SLOT_STATUS_INIT:                  //
            if(rt_tick_get() - OutputSlot.Slot[Slotx].RebootTimestamp > 1000)
            {
                uint8_t State;
                State = ads7142_init(OutputSlot.Slot[Slotx].IIC);                               // 初始化 ADS

                if(State == ERROR)
                    OutputSlot.Slot[Slotx].SlotStatus = SLOT_STATUS_ERROR;
                else
                    OutputSlot.Slot[Slotx].SlotStatus = SLOT_STATUS_NORMAL;
            }
            return RT_EBUSY;
            break;

        case SLOT_STATUS_CLOSE:
            return RT_EEMPTY;
            break;

        case SLOT_STATUS_NORMAL:
            break;

        default:
            return RT_ERROR;
    }


    Result = ads7142_sample(OutputSlot.Slot[Slotx].IIC, &TempVoltage, &TempCurrent);

    if(Result == ERROR)
        return RT_ERROR;


    OutputSlot.Slot[Slotx].Voltage = TempVoltage;
    OutputSlot.Slot[Slotx].Current = TempCurrent;


    return RT_EOK;
}

// 读取八路本安输出
rt_err_t slot_read(void)
{
    rt_err_t Result = 0;
//    OutputSlot.OutputControl = get_data_center_info()->OutputSlotData.OutputControlFlag;
    for(int i = 0; i < MAX_SLOT_NUM; i++)
    {
        if((OutputSlot.OutputControl & (0x0001 << i)) == 0)      //根据控制位决定是否读取该槽数据
        {
            OutputSlot.Slot[i].Voltage = 0;
            OutputSlot.Slot[i].Current = 0;
            OutputSlot.Slot[i].SlotStatus = SLOT_STATUS_CLOSE;
            goto SLOT_UPDATE;
        }
        Result = __slot_read_single(i);                         // 读取数据

        if(Result == RT_ERROR)                                  // 通讯出错的情况
        {
            if(++OutputSlot.Slot[i].FaultTimes > MAX_ERROR_TIME)
            {
                OutputSlot.Slot[i].SlotStatus = SLOT_STATUS_ERROR;
                OutputSlot.Slot[i].Voltage = 0xFFFF;
                OutputSlot.Slot[i].Current = 0xFFFF;
                OutputSlot.Slot[i].FaultTimes = MAX_ERROR_TIME;
            }
        }
        else if(Result == RT_EBUSY)
        {
            OutputSlot.Slot[i].Voltage = 0;
            OutputSlot.Slot[i].Current = 0;
        }
        else if(Result == RT_EOK)                               // 通讯正常的情况
        {
            OutputSlot.Slot[i].SlotStatus = SLOT_STATUS_NORMAL;
            OutputSlot.Slot[i].FaultRebootTimes = 0;
            OutputSlot.Slot[i].FaultTimes = 0;
        }
        else if(Result == RT_EEMPTY)
        {
            OutputSlot.Slot[i].SlotStatus = SLOT_STATUS_CLOSE;
            OutputSlot.Slot[i].Voltage = 0;
            OutputSlot.Slot[i].Current = 0;
            OutputSlot.Slot[i].FaultRebootTimes = 0;
            OutputSlot.Slot[i].FaultTimes = 0;
        }

        // 将数据同步到数据中心
SLOT_UPDATE:
        get_slot_data()->SingleData[i].Voltage = OutputSlot.Slot[i].Voltage;
        get_slot_data()->SingleData[i].Current = OutputSlot.Slot[i].Current;
        get_slot_data()->SingleData[i].Status = OutputSlot.Slot[i].SlotStatus;
    }

    rt_event_send(get_synch_data_event(), SYNCH_SLOT_EVENT);    // 发送数据同步事件

    return Result;
}


/**
 * @brief 初始化本安输出槽输出状态以及控制
 * @param Slotx   输出槽编号
 * @return
 */
rt_err_t __slot_init(SlotID_e Slotx)
{
    gpio_write_output(OutputSlot.Slot[Slotx].ControlPin, GPIO_PIN_RESET);     // 打开控制脚
//    ads7142_init(OutputSlot.Slot[Slotx].IIC);                               // 初始化 ADS

    OutputSlot.Slot[Slotx].RebootTimestamp = rt_tick_get();                 // 记录启动时间
    OutputSlot.Slot[Slotx].SlotStatus = SLOT_STATUS_INIT;                   // 状态置为初始化
//    OutputSlot.Slot[Slotx].FaultRebootTimes = 0;                            // 故障次数置为0

    rt_kprintf("ads7142[%d] init ok \r\n", Slotx);
    return RT_EOK;
}


/**
 * @brief 接口设置，初始化输出槽硬件相关
 * @param IICx      IIC引脚配置
 * @param Control   ADS 输出控制引脚
 * @return
 */
rt_err_t slot_device_init(SlotID_e Slotx, i2c_struct_t IICx, char *Control)
{
    OutputSlot.Slot[Slotx].IIC = IICx;
    OutputSlot.Slot[Slotx].ControlPin = Control;

    __slot_init(Slotx);

    return RT_EOK;
}


typedef struct
{
    I2C_Struct IICx;
    char *ControlPin;
}Slot_Device_Init;

#define IIC_DEVICE(x)   {{SCL##x, SDA##x, 10}, CTRL##x}

Slot_Device_Init SlotDevice[] =
{
        IIC_DEVICE(1), IIC_DEVICE(2), IIC_DEVICE(3), IIC_DEVICE(4)
};

void slot_init(void)
{
    Output_Slot_Data_t *SlotData = &get_data_center_info()->OutputSlotData;

    OutputSlot.OutputControl = 0xFFFF;
    SlotData->SlotOutputEnable = ENABLE;


    // 初始化对应的数据中心
    SlotData->OutputChannelNums = MAX_SLOT_NUM;
    SlotData->OutputControlFlag = OutputSlot.OutputControl;
    SlotData->HisControlFlag = SlotData->OutputControlFlag;

    get_data_center_info()->OutputSlotData.OutputControlFlag = OutputSlot.OutputControl;
    for(int i = 0; i < MAX_SLOT_NUM; i++)
        slot_device_init(i, &SlotDevice[i].IICx, SlotDevice[i].ControlPin);
}

/**
 * @brief 开启指定的输出槽，并将此输出槽设置为SLOT_STATUS_INIT状态
 * @param Slotx
 */
void set_slot_control(SlotID_e Slotx)
{
    if(Slotx >= MAX_SLOT_NUM)
        return ;
//    OutputSlot.OutputControl = get_data_center_info()->OutputSlotData.HisControlFlag;

    // 已置位
    if(OutputSlot.OutputControl & (0x0001 << Slotx))
        return;

    OutputSlot.OutputControl |= (0x0001 << Slotx);

    // 重新初始化
    __slot_init(Slotx);

    get_data_center_info()->OutputSlotData.HisControlFlag = OutputSlot.OutputControl;
}


void reset_slot_control(SlotID_e Slotx)
{
    if(Slotx >= MAX_SLOT_NUM)
        return ;

//    OutputSlot.OutputControl = get_data_center_info()->OutputSlotData.HisControlFlag;
    OutputSlot.OutputControl &= (~(0x0001 << Slotx));

    gpio_write_output(OutputSlot.Slot[Slotx].ControlPin, GPIO_PIN_SET);
    OutputSlot.Slot[Slotx].SlotStatus = SLOT_STATUS_CLOSE;

    get_data_center_info()->OutputSlotData.HisControlFlag = OutputSlot.OutputControl;
}
