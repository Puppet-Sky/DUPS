/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-11     18197       the first version
 */

#define DBG_TAG "BMS"
//#define DBG_LVL DBG_LOG
#define DBG_LVL DBG_INFO
#include <rtdbg.h>

#include "board.h"
#include "global.h"
#include "drv_pin.h"
#include "BMS.h"
#include "power_board.h"

#define BMS_SHUTDOWN_TIMEOUT    (30*1000)   // 30秒后关机

/* bms串口设备结构体 */
typedef struct mbus_t
{
    rt_bool_t rx_ind;
    rt_device_t device;
    char *ControlPin;
    uint16_t BMSVersion;        //软件版本
    rt_tick_t shutdown_tick;    // 关机计时
    rt_bool_t shutdown_flag;    // 关机标志
}MBUS_T;

MBUS_T bms;
uint8_t BMS_comm_buff[BMS_COMM_BUF_SIZE];  //BMS 通讯缓冲区

/*
**用于串口中断时做的回调，通知应用程序有收到数据的标志
*/
static rt_err_t bms_rx_ind(rt_device_t dev, rt_size_t size)
{
    /* release semaphore to let bootsh thread rx data */
    bms.rx_ind = RT_TRUE;
    return RT_EOK;
}

void __clear_device_rx_buff(rt_device_t Device)
{
    uint8_t RecvLen, Recv;

    if(Device == RT_NULL)
        return;
    while((RecvLen = rt_device_read(Device, 0, &Recv, 1)) != 0);
}


/*@} end of gas sensors Functions */

/*
** 通过串口发送一帧数据，每帧数据发送时间间隔至少为7个字符时间
*/
rt_bool_t _bms_send_one_frame_data(const void* data_buf, uint16_t data_len)
{
    char* buf_pos = (char*)data_buf;
    uint16_t left_size = data_len;

    RT_ASSERT((data_buf != RT_NULL) && (data_len != 0));

    while (left_size > 0)
    {
        int16_t ret = rt_device_write(bms.device, 0, buf_pos, left_size);
        if (ret < 0)
        {
            break;
        }
        buf_pos += ret;
        left_size -= ret;

        //LOG_D("left size: %d\r\n", left_size);
    }
    rt_thread_delay(2);
    return (!left_size) ? RT_TRUE : RT_FALSE;
}

uint8_t first_adjust = 0;
uint8_t _adjust_soc(uint8_t ActualSOC, uint8_t DisplaySOC)
{
    static uint8_t HD1 = RESET;
    static uint8_t HD2 = RESET;
    static uint8_t HD3 = RESET;
    static rt_tick_t AdjustTick = 0;

    uint8_t SOC_t = DisplaySOC;
    Power_Board_e State = get_data_center_info()->PowerBoardData.DeviceStatus;
    uint8_t ACState = get_data_center_info()->ACData.ACState;

    if(first_adjust == 0)
    {
        first_adjust = 1;
        return ActualSOC;
    }
    if(State == POWER_BOARD_NORMAL)
    {
        SOC_t = (ActualSOC >= DisplaySOC) ? ActualSOC : DisplaySOC;
        HD1 = SET;
        HD2 = RESET;
        HD3 = RESET;

        return SOC_t;
    }
    else if((HD1 == SET && State == POWER_BOARD_CHARGE) || HD2 == SET)
    {
        if(DisplaySOC == 100)
        {
            SOC_t = 99;
            HD1 = RESET;
            HD2 = SET;

            return SOC_t;
        }
        // 第二态浮充，需要实时更新
        else
        {
            HD1 = RESET;
            HD2 = RESET;
            HD3 = SET;
        }
    }

    // 在交流断开或者强制放电或者低电量时强制进行电量更新
    if(ACState != SET || (State == POWER_BOARD_MAINTAIN_DISCHARGE || State == POWER_BOARD_LOW_POWER))
    {
        HD1 = RESET;
        HD2 = RESET;
        HD3 = RESET;
    }

    if(HD1 != SET && HD2 != SET)
    {
        if(rt_tick_get() - AdjustTick >  60*1000)
        {
            if(DisplaySOC > ActualSOC && HD3 != SET)
                SOC_t = DisplaySOC - 1;
            else if(DisplaySOC < ActualSOC)
                SOC_t = DisplaySOC + 1;

            AdjustTick = rt_tick_get();
        }
    }

    return SOC_t;
}

void update_data_center_from_bms(BMS_Data_t *Data)
{
    BMS_Data_t *CenterData = &get_data_center_info()->BMSData;
    rt_event_t Event = get_synch_data_event();

    uint8_t SOC_t = _adjust_soc(Data->bat_capiaity, CenterData->bat_capiaity);

    *CenterData = *Data;
    CenterData->bat_capiaity = SOC_t;

    rt_event_send(Event, SYNCH_BMS_EVENT);
}

rt_tick_t TimeoutTick = 0;
void _update_bms_comm_status(BMS_Status_e Status)
{
    if(Status == BMS_NORMAL)
    {
        TimeoutTick = rt_tick_get();
        get_data_center_info()->RunningParameter.BMSStatus = BMS_NORMAL;
        power_board_alarm_state_update(ALARM_BMS_COMMUNICATION, ALARM_UNSET);
        bms.shutdown_flag = RESET;  // 通讯恢复，取消关机标志
        return;
    }
    else
    {
        if(rt_tick_get() - TimeoutTick > BMS_TIMEOUT_TICK*50)
        {
            power_board_alarm_state_update(ALARM_BMS_COMMUNICATION, ALARM_SET);
            get_data_center_info()->RunningParameter.BMSStatus = Status;
            uint8_t ACState = get_data_center_info()->ACData.ACState;
            uint8_t ACBaordState = get_data_center_info()->ACData.BoardConnect;
            
            // 检查是否有交流输入
            if((ACState == RESET || ACBaordState == RESET)&& !bms.shutdown_flag)
            {
                // 无交流输入时启动关机计时
                bms.shutdown_flag = SET;
                bms.shutdown_tick = rt_tick_get();
                LOG_W("BMS communication lost, system will shutdown in %d seconds", BMS_SHUTDOWN_TIMEOUT/1000);
            }
        }

        // bms status状态不变
        __clear_device_rx_buff(bms.device);
    }
}

void upper_analyse(void *data)
{
    // 向数据中心更新BMS数据
    BMSRecievePack_t *Pack = (BMSRecievePack_t *)data;
    Device_Saving_Parameter_t DeviceData = get_data_center_info()->DeviceParameter;
    Device_Running_Parameter_t *RunningData = &get_data_center_info()->RunningParameter;
    static int zero_count = 0;

    // 向data center 更新数据
    update_data_center_from_bms(&Pack->Data);

    // 过充报警
    if(IS_BAT_OVERCHARGE_ALARM_SET(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_BMS_CHARGE_PROTECT, ALARM_SET);
    else
        power_board_alarm_state_update(ALARM_BMS_CHARGE_PROTECT, ALARM_CLEAR_FORCE);

    //充电保护失效报警
    if(IS_BAT_OVERCHARGE_FAIL_SET(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_BMS_CHARGE_PROTECT_FAIL, ALARM_SET);
    // 当有放电电流时清除标志
    else
        power_board_alarm_state_update(ALARM_BMS_CHARGE_PROTECT_FAIL, ALARM_CLEAR_FORCE);

    // 过放报警
    if(IS_BAT_OVERDISCHARGE_ALARM_SET(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_BMS_DISCHARGE_PROTECT, ALARM_SET);
    // 当有充电电流时清除过放报警
    else if(Pack->Data.bat_capiaity > 10 && IS_BAT_BATTERY_CHARGING_STATUS_BIT(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_BMS_DISCHARGE_PROTECT, ALARM_CLEAR_FORCE);

    // 放电保护失效报警
    if(IS_BAT_OVERDISCHARGE_FAIL_SET(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_BMS_DISCHARGE_PROTECT_FAIL, ALARM_SET);
    // 当有充电电流时清除过放报警
    else if(Pack->Data.bat_capiaity > 10 && IS_BAT_BATTERY_CHARGING_STATUS_BIT(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_BMS_DISCHARGE_PROTECT_FAIL, ALARM_CLEAR_FORCE);

    // 放电过流保护
    if(IS_BAT_OVERDISCHARGE_CURRENT_ALARM_BIT(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_OVERDISCHARGING, ALARM_SET);
    else
        power_board_alarm_state_update(ALARM_OVERDISCHARGING, ALARM_UNSET);

    // 充电过流保护
    if(IS_BAT_CHARGE_ALARM_SET(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_OVERCHARGING, ALARM_SET);
    else
        power_board_alarm_state_update(ALARM_OVERCHARGING, ALARM_UNSET);

    //低温报警
    if(IS_BAT_LOWTEMP_ALARM_SET(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALARM_BMS_UNDERTEMP, ALARM_SET);
    else
        power_board_alarm_state_update(ALARM_BMS_UNDERTEMP, ALARM_UNSET);

    //高温报警
    if(IS_BAT_OVERTEMP_ALARM_SET(Pack->Data.abnormal_alarm))
        power_board_alarm_state_update(ALRAM_BMS_OVERTEMP, ALARM_SET);
    else
        power_board_alarm_state_update(ALRAM_BMS_OVERTEMP, ALARM_UNSET);

    //开路报警
    if(Pack->Data.temp_line_open1 || Pack->Data.temp_line_open2)
        power_board_alarm_state_update(ALARM_BMS_TEMP_OPEN_CIRCUIT, ALARM_SET);
    else
        power_board_alarm_state_update(ALARM_BMS_TEMP_OPEN_CIRCUIT, ALARM_UNSET);

    //开路报警
    if(Pack->Data.bat_line_open1 || Pack->Data.bat_line_open2)
        power_board_alarm_state_update(ALARM_BMS_VOLTAGE_OPEN_CIRCUIT, ALARM_SET);
    else
        power_board_alarm_state_update(ALARM_BMS_VOLTAGE_OPEN_CIRCUIT, ALARM_UNSET);

    //处于维护放电状态，电量低于阈值, 关闭
    if(get_maintain_discharge_flag() && Pack->Data.bat_capiaity < DeviceData.ModbusSetting.MaintenanceDischargeThreshold)
    {
        // 关闭维护放电
        modbus_maintainous_discharge_control(DISABLE);
    }

    // 电池电量低于5%时， 关闭电池输出
    else if(Pack->Data.bat_capiaity <= 5)
    {
        power_board_alarm_state_update(ALARM_LOW_CAPCITY, ALARM_SET);

        // 在放电状态，电池电量低于 1 的时候需要进入休眠状态
        if(Pack->Data.bat_capiaity < 1)
        {
            // 如果交流输入关闭，则关闭设备（自杀）
            uint8_t ACState = get_data_center_info()->ACData.ACState;
            if(ACState == RESET && zero_count++ > 5)
                power_off();
            else if(ACState == SET)
                zero_count = 0;
        }
    }

    // 当电池电量高于10时，容许清除过放报警与低电量状态
    else if(Pack->Data.bat_capiaity > 10 && IS_BAT_BATTERY_CHARGING_STATUS_BIT(Pack->Data.abnormal_alarm))
    {
        power_board_alarm_state_update(ALARM_LOW_CAPCITY, ALARM_CLEAR_FORCE);
    }

    // 判定充满状态
    uint8_t ACState = get_data_center_info()->ACData.ACState;
    Power_Board_e State = get_data_center_info()->PowerBoardData.DeviceStatus;
    if((Pack->Data.bat_capiaity == 100 && Pack->Data.bat_discharge_current == 0) ||
            (RunningData->FullCapFlag == SET && Pack->Data.bat_capiaity >= 90))
    {
        RunningData->FullCapFlag = SET;

        if(ACState != SET || State == POWER_BOARD_MAINTAIN_DISCHARGE)
            RunningData->FullCapFlag = RESET;
    }
    // 当电池充满后，等到电池电量自然衰减到90时再开启充电,
    else if((Pack->Data.bat_capiaity < 90 && RunningData->FullCapFlag == SET))
    {
        RunningData->FullCapFlag = RESET;
    }
}

/*
** 通过串口接收一帧数据，整帧数据为连续的流传输，有超过1.5个字符时间
** 的停顿时间则认为一帧数据接收完成。
*/
static uint16_t _bms_rec_one_frame_data(const void* data_buf,
                                                uint16_t data_len)
{
    char* buf_pos = (char*)data_buf;
    uint16_t rec_size = 0;
    uint16_t pause_time = 0;
    int16_t ret = 0;

    RT_ASSERT((data_buf != RT_NULL) && (data_len != 0));

    while (1)
    {
        while(rec_size == 0)
        {
            //往其中读取一字节
            ret = rt_device_read(bms.device, 0, buf_pos, 1);

            //接收到帧头
            if(ret > 0 && buf_pos[0] == 0x5A)
            {
                rec_size++;
                buf_pos++;
                pause_time = 0;
                break;
            }

            /* 在10ms内没有接收到数据认为接收完一帧数据 */
            if (++pause_time > 2000)
            {
                break;
            }
        }

        //没有接收到数据直接退出
        if(rec_size == 0)
            break;

        while(rec_size < data_len)
        {
            ret = rt_device_read(bms.device, 0, buf_pos, data_len - rec_size);

            //认为一帧数据接收完成
            if(ret <= 0)
            {
                pause_time++;
                if(pause_time >= 2000)
                    break;
                else
                    continue;
            }

            pause_time = 0;
            rec_size += ret;
            buf_pos += ret;
        }

        return rec_size;
    }
    return 0;
}



/*
 ** 主机接收从机BMS的回应消息
 */
uint16_t _bms_rec_respond_msg(uint8_t *p_msg_buf, uint16_t buf_len)
{
    rt_bool_t wait_rec = RT_TRUE;
    rt_tick_t start_tick = rt_tick_get();

    if ((RT_NULL == p_msg_buf) || (0 == buf_len))
    {
        LOG_E("msg buf is null\n");
        return RT_FALSE;
    }

    while (1)
    {
        uint16_t size = 0;

        if (bms.rx_ind)
        {
            size = _bms_rec_one_frame_data(p_msg_buf, buf_len);
            bms.rx_ind = RT_FALSE;
            wait_rec = RT_FALSE;


            if (!size)
            {
                return RT_FALSE;
            }

            if (size < BMS_SYNC_SIZE)
            {
                LOG_E("BMS rec frame data size %d error\n", size);
                return RT_FALSE;
            }
            return size;
        }

        if (wait_rec &&
            (rt_tick_get() - start_tick > BMS_TIMEOUT_TICK*3))
        {
            LOG_D("BMS rcv data timeout\n");
            return RT_FALSE;
        }
    }
}

/**
 * @brief 与BMS进行通讯，发送一帧
 * @param cmd
 * @param p_data
 * @param data_len
 * @return -1  表示通讯异常
 *         -2  表示包头以及数据解析出错
 *         -3  CRC校验失败
 */
static BMS_Status_e _gas_individual_comm(uint8_t cmd, uint8_t *p_data, uint16_t data_len)
{
    BMSPackHeader_t *slv_hdr = RT_NULL;
    uint16_t send_fcs = 0;
    uint16_t rec_fcs = 0;
    uint16_t fcs = 0;
    uint16_t size = 0;

    /* 检验数据是否正常 */
    if ((RT_NULL == p_data) || (0 == data_len))
    {
        LOG_E("gas buf is null\n");
        return BMS_NORMAL;
    }
    if (data_len > BMS_COMM_BUF_SIZE)
    {
        LOG_E("bms comm data is too big, len %d\n", data_len);
        return BMS_NORMAL;
    }
    /* 求和校验 */
    fcs = crc_cumulative_sum(p_data + 2, data_len - 4);
    ((BMSSendPack_t *)p_data)->BMSCRC = fcs;
    /* 串口发送 */
    LOG_D("BMS SEND\n");

    if (_bms_send_one_frame_data(p_data, data_len))
    {
        //mem_printfx("\n|########>gas gas send: ", (uint8_t *)p_data, data_len);
        //LOG_D("%u gas send slv_id %d cmd %d\n", time(RT_NULL), slv_id, cmd);
    }
    else
    {
        LOG_E("gas send msg packet error\n");
        return BMS_DISCONNECT;
    }

    rt_thread_delay(30);
    /* 串口接收 */
    rt_memset(BMS_comm_buff, 0, BMS_COMM_BUF_SIZE);
    size = _bms_rec_respond_msg(BMS_comm_buff, sizeof(BMSRecievePack_t));
    if (!size)
    {
        LOG_E("BMS slv do not respond\n");
        return BMS_DISCONNECT;
    }
    slv_hdr = (BMSPackHeader_t *)BMS_comm_buff;

    LOG_D("BMS recv size: %d", size);
    mem_printfx("BMS recieve buff: ", BMS_comm_buff, size);

    if(slv_hdr->FrameHead != BMS_FRAME_HEAD && slv_hdr->Command != cmd)
    {
        LOG_E("BMS frame check failure, recv framehead: 0x%02X, command: %d\n",
                slv_hdr->FrameHead, slv_hdr->Command);
        return BMS_HEAD_ERROR;
    }

    /** 求和校验 */
    send_fcs = *(uint16_t*)(BMS_comm_buff + sizeof(BMSPackHeader_t) + sizeof(BMS_Data_t));
    //校验时，排除了包头的两字节引导符
    rec_fcs = crc_cumulative_sum(BMS_comm_buff + 2, sizeof(BMSPackHeader_t) + sizeof(BMS_Data_t) - 2);
    if (send_fcs != rec_fcs){
        LOG_E("BMS rec crc 0x%0X is not send crc 0x%02X\n", rec_fcs, send_fcs);
        return BMS_CRC_ERROR;
    }

    LOG_D("encoding over \n\n\r");
    /* 解码封包发送 */
    upper_analyse(BMS_comm_buff);
    return BMS_NORMAL;
}


/**
 *
 * This function sets the input device of modbus.
 *
 * @param device_name the name of new input device.
 */
static void Gas_set_device(const char* device_name)
{
    rt_device_t dev = RT_NULL;

    RT_ASSERT(device_name != RT_NULL);
    dev = rt_device_find(device_name);

    if (dev != RT_NULL && rt_device_open(dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX) == RT_EOK)
    {
        bms.device = dev;
        /* 设置接收回调函数 */
        rt_device_set_rx_indicate(dev, bms_rx_ind);
    }
    else
    {
        if (bms.device != RT_NULL){
            /* close old finsh device */
            rt_device_close(bms.device);
        }
        LOG_E("gas can not find device: %s\n", device_name);
    }
    bms.rx_ind = RT_FALSE;
}



//开机上电读取BMS 软件版本
rt_err_t read_bms_version(void)
{
    BMSPollVersionPack_t SendPack;

    SendPack.Head.Command = BOARD_POLL_BMS_VERSION;
    SendPack.Head.FrameHead = BMS_FRAME_HEAD;
    SendPack.Head.Length = 0x00;

    SendPack.BMSCRC = (uint16_t)(SendPack.Head.Command + SendPack.Head.Length);

    _bms_send_one_frame_data(&SendPack, sizeof(SendPack));

    //接收响应
    uint16_t RecvSize = _bms_rec_respond_msg(BMS_comm_buff, sizeof(BMS_comm_buff));

    if(RecvSize == 0)
    {
        LOG_E("===>Version query failure");
        return RT_ERROR;
    }

    //打印信息
    mem_printfx("BMS VERSION buff", BMS_comm_buff, RecvSize);
    //解包
    BMSVersionPack_t *RecvPack = (BMSVersionPack_t *)BMS_comm_buff;
    uint16_t RecvCRC = 0;

    if(RecvPack->Head.Command != BOARD_POLL_BMS_VERSION)
        return RT_ERROR;

    RecvCRC = crc_cumulative_sum(&(RecvPack->Head.Command), 4);
    if(RecvCRC != RecvPack->BMSCRC)
    {
        LOG_E("===>Version CRC check fail");
        return RT_ERROR;
    }

    get_data_center_info()->RunningParameter.BMSSoftware =RecvPack->Version;
    return RT_EOK;
}

/*********************************线程设置************************************************/
rt_device_t BMSDevice = RT_NULL;
void bms_thread_entry(void *parameter)
{
    Gas_set_device(BMS_DEVICE_NAME);

    rt_tick_t BMSTick = 0;
    rt_event_t SendEvent = get_watchdog_event();

    for(int i = 0; i < 10; i++)
    {
        rt_event_send(SendEvent, WATCHDOG_BMS_EVENT);
        rt_thread_delay(200);
    }

    //查询BMS版本号
//    while(read_bms_version() != RT_EOK);

    // 清空BMS串口接受缓冲区
    __clear_device_rx_buff(bms.device);

    // 防止第一次通讯出错立马就报警
    bms.rx_ind = RT_FALSE;
    TimeoutTick = rt_tick_get();
    
       bms.shutdown_flag = RT_FALSE;

    while (1)
    {
        BMS_Status_e BMSStatus = 0;
        if(rt_tick_get() - BMSTick > BMS_POLL_INTERVAL)
        {
            LOG_D("BMS thread running\n");

            BMSSendPack_t BMSSendPackage;

            BMSSendPackage.Head.FrameHead   = BMS_FRAME_HEAD;
            BMSSendPackage.Head.Command     = BOARD_POLL_DATA;
            BMSSendPackage.Head.Length      = sizeof(BMSSendPackage.Data);

            BMSStatus = _gas_individual_comm(0, (uint8_t *)&BMSSendPackage, sizeof(BMSSendPackage));

            //更新BMS通讯标志位BMS_Status_e
            _update_bms_comm_status(BMSStatus);

            BMSTick = rt_tick_get();
        }

        // 检查是否需要关机
//        if(bms.shutdown_flag)
//        {
//            if(rt_tick_get() - bms.shutdown_tick >= BMS_SHUTDOWN_TIMEOUT)
//            {
//
//                if(get_data_center_info()->ACData.BoardConnect == SET && get_data_center_info()->ACData.ACState == SET)
//                {
//                    bms.shutdown_flag = RESET;
//                    return;
//                }
//
//                LOG_E("BMS communication timeout, system shutdown!");
//                // 执行关机
//
//                power_off();
//            }
//        }

        rt_event_send(SendEvent, WATCHDOG_BMS_EVENT);
        rt_thread_delay(10);
    }
}

uint8_t BMSThreadStack[BMS_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread bms_thread;
static int bms_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&bms_thread, "BMS", bms_thread_entry, RT_NULL, BMSThreadStack,
    BMS_THREAD_STACK_SIZE, BMS_THREAD_PRIORITY, BMS_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", bms_thread.name);
        rt_thread_startup(&bms_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(bms_thread_init);
