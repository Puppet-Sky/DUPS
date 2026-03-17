/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-05-23     18197       the first version
 */
#include "global.h"
#include "board.h"
#include "communication.h"
#include "stm32f1xx.h"
#include "stm32f1xx_hal.h"
#include "power_board.h"
#include <stdint.h>
#define DBG_TAG "ACB"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

typedef struct
{
    rt_device_t Device;
    uint32_t    DeviceFlag;
    rt_tick_t   SendTimestamps;         // 上一次发送时间， 前后间距100ms
    uint16_t    TimeoutCount;           // 超时计数
}AC_Device_t;
AC_Device_t ACDevice;


uint8_t COMM_comm_buff[AC_COMM_BUF_SIZE];  //BMS 通讯缓冲区
struct rt_timer ACPollTimer;
struct rt_timer ACCommucationTimeout;

/*
** 通过串口接收一帧数据，整帧数据为连续的流传输，有超过1.5个字符时间
** 的停顿时间则认为一帧数据接收完成。
*/
static uint16_t _rec_head_frame(const void* data_buf, uint16_t data_len)
{
    char* buf_pos = (char*)data_buf;
    uint16_t rec_size = 0;
    uint16_t pause_time = 0;
    int16_t ret = 0;

    RT_ASSERT((data_buf != RT_NULL) && (data_len != 0));
    // 接收帧头
    while(rec_size == 0)
    {
        //往其中读取一字节
        ret = rt_device_read(ACDevice.Device, 0, buf_pos, 1);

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
        return 0;

    while(rec_size < data_len)
    {
        ret = rt_device_read(ACDevice.Device, 0, buf_pos, data_len - rec_size);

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

uint16_t recv_data_frame(void *data_buf, uint16_t data_len)
{
    char* buf_pos = (char*)data_buf;
    uint16_t rec_size = 0;
    uint16_t pause_time = 0;
    int16_t ret = 0;

    while(rec_size < data_len)
    {
        ret = rt_device_read(ACDevice.Device, 0, buf_pos, data_len - rec_size);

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

// 包头检验后，接收整包数据
COMM_Status_e __recieve_pack(uint8_t *COMM_comm_buff)
{
    PackHeader_t *Head = (PackHeader_t *)COMM_comm_buff;
    uint16_t send_fcs = 0;
    uint16_t rec_fcs = 0;
    uint16_t PackLength = BSWAP_16(Head->Length);

    if(Head->Command != AC_COMMAND_VERSION &&  Head->Command != AC_COMMAND_POLL_DATA && Head->Command != AC_COMMAND_ISSUE_INSTRUCTION)
    {
        LOG_E("COMM frame check failure, recv framehead: 0x%02X, command: 0x01\n", Head->Command);
        return COMM_HEAD_ERROR;
    }

    // 接受剩余的数据
    recv_data_frame(COMM_comm_buff + sizeof(PackHeader_t), PackLength);
//    mem_printfx("ac board pack=======>", COMM_comm_buff, PackLength + sizeof(PackHeader_t));

    /** 求和校验 */
    send_fcs = *(uint16_t*)(COMM_comm_buff + sizeof(PackHeader_t) + PackLength - 2);
    send_fcs = BSWAP_16(send_fcs);
    //校验时，排除了包头的两字节引导符，指令和长度字节
    rec_fcs = crc_cumulative_sum(COMM_comm_buff, sizeof(PackHeader_t) + PackLength- 2);
    if (send_fcs != rec_fcs){
        LOG_E("COMM rec crc 0x%04X is not send crc 0x%04X\n", rec_fcs, send_fcs);
        return COMM_CRC_ERROR;
    }

    LOG_D("encoding over");
    return COMM_NORMAL;
}


/*
** 通过串口发送一帧数据，每帧数据发送时间间隔至少为7个字符时间
*/
rt_bool_t _acb_send_one_frame_data(const void* data_buf, uint16_t data_len)
{
    char* buf_pos = (char*)data_buf;
    uint16_t left_size = data_len;

    // 前后发送间隔不低于100ms
    if(rt_tick_get() - ACDevice.SendTimestamps < 100)
        rt_thread_delay(10);

    RT_ASSERT((data_buf != RT_NULL) && (data_len != 0));

    while (left_size > 0)
    {
        int16_t ret = rt_device_write(ACDevice.Device, 0, buf_pos, left_size);
        if (ret < 0)
        {
            break;
        }
        buf_pos += ret;
        left_size -= ret;
    }
    rt_thread_delay(2);
    return (!left_size) ? RT_TRUE : RT_FALSE;
}

/**
 * 解析版本号包
 */
rt_err_t analyse_version_pack(void)
{
    // 接收剩余的数据
    COMM_Status_e Result;
    Result = __recieve_pack(COMM_comm_buff);

    if(Result == COMM_NORMAL)
    {
        VersionPack_t *Pack = (VersionPack_t *)COMM_comm_buff;
        Device_Running_Parameter_t *RunningData = &get_data_center_info()->RunningParameter;
        AC_Board_Data_t *ACData = &get_data_center_info()->ACData;

        ACData->OutputControlFlag = Pack->ACControlFlag;
        ACData->OutputMaxChannelNums = Pack->ACChannelNums;
        ACData->ACSWState = Pack->StatusFlag.ACSWStatus;
        ACData->ACEnableControl = ACData->ACSWState;
        RunningData->ACBoardSoftware = Pack->SoftwareVersion;
        update_acb_acstatus(Pack->StatusFlag.ACState, Pack->StatusFlag.ACSWStatus);
        return RT_EOK;
    }

    return RT_ERROR;
}

uint32_t _calc_output_voltage(uint32_t channel_data[], uint8_t channel_control_flag, uint16_t channel_nums)
{
    static uint32_t output_voltage_old = 0;
    uint32_t output_voltage = 0;
    uint8_t channel_index = 0;
    for(int i = 0; i < channel_nums; i++)
    {
        if(channel_control_flag & (1 << i))
        {
            channel_index ++;
            output_voltage += channel_data[i];
        }
    }
    /* 计算平均电压 */
    output_voltage /= channel_index;
    /* 计算平滑电压 */
    output_voltage = (output_voltage + output_voltage_old) / 2;
    output_voltage_old = output_voltage;

    return output_voltage;
}

/**
 * 解析周期数据上传包
 */
rt_err_t analyse_poll_data_pack(void)
{
    // 接收剩余的数据
    COMM_Status_e Result;
    Result = __recieve_pack(COMM_comm_buff);

    if(Result == COMM_NORMAL)
    {
        PollData_t *Pack = (PollData_t *)COMM_comm_buff;
        AC_Board_Data_t *ACData = &get_data_center_info()->ACData;
        uint32_t OutputVoltage = 0, OutputPower = 0, OutputCurrent = 0, OutputFrequency = 50;
        rt_event_t SendEvent;

        ACData->ACSWState = (Pack->StatusFlag.ACSWStatus == AC_INPUT_STATUS_DISCONNECTED) ? RESET : SET;
        ACData->ChargerControl = (Pack->StatusFlag.ChargerStatus == CHARGER_CONTROL_ENABLE) ? SET : RESET;

        // 当外部交流状态发生变化时 发送对应的事件
        if(ACData->ACState != Pack->StatusFlag.ACState)
        {
            SendEvent = get_device_status_event();
            if(Pack->StatusFlag.ACState == AC_INPUT_STATUS_DISCONNECTED)
                rt_event_send(SendEvent, DEVICE_STATUS_AC_DISCONN_EVENT);
            else
                rt_event_send(SendEvent, DEVICE_STATUS_AC_CONN_EVENT);
        }

        ACData->ACState = (Pack->StatusFlag.ACState == AC_INPUT_STATUS_DISCONNECTED) ? RESET : SET;
        ACData->OutputMaxChannelNums = Pack->ACOutputChannel;

        uint32_t ChannelsVoltage[8] = {0};
        for(int i = 0; i < ACData->OutputMaxChannelNums; i++)
        {
            ACData->OutputChannel[i] = Pack->ChannelData[i];

            ChannelsVoltage[i] = Pack->ChannelData[i].ACVoltage;

            OutputPower += Pack->ChannelData[i].ACPower;
            OutputCurrent += Pack->ChannelData[i].ACCurrent;
        }

        OutputVoltage = _calc_output_voltage(ChannelsVoltage, ACData->OutputControlFlag, ACData->OutputMaxChannelNums);

        OutputVoltage /= 10;    // 单位 mV
        OutputPower /= 10000;    // 单位 W
        OutputCurrent /= 10;    // 单位 mA


        Inverter_Data_t *InData = &get_data_center_info()->InverterData;

        InData->OutputVoltage = OutputVoltage;
        InData->OutputCurrent = OutputCurrent;
        InData->Frequency = OutputFrequency;
        InData->Power = OutputPower;

        // 更新AC板数据
        SendEvent = get_synch_data_event();
        rt_event_send(SendEvent, SYNCH_ACB_RECV_EVENT | SYNCH_INVERTER_EVENT);

        return RT_EOK;
    }

    return RT_ERROR;
}

/**
 * 解析控制指令包
 */
rt_err_t analyse_control_pack(void)
{
    // 接收剩余的数据
    COMM_Status_e Result;
    Result = __recieve_pack(COMM_comm_buff);

    if(Result == COMM_NORMAL)
    {
        ControlPack_t *Pack = (ControlPack_t *)COMM_comm_buff;
        AC_Board_Data_t *ACData = &get_data_center_info()->ACData;

        // 确保动作执行并正确回复
        if(ACData->OutputControlFlag != Pack->ACControlFlag)
        {
            return RT_ERROR;
        }

        return RT_EOK;
    }
    return RT_ERROR;
}

rt_err_t acb_analyse(rt_uint32_t Recieves)
{
    // 收到BMS数据（周期上传数据、控制指令ACK）
    uint16_t RecvLen = 0;
    rt_err_t Result = RT_ERROR;
    rt_memset(COMM_comm_buff, 0, sizeof(COMM_comm_buff));
    RecvLen = _rec_head_frame(COMM_comm_buff, sizeof(PackHeader_t));

    mem_printfx("\n\n=====>ACB RECEIVE: ", COMM_comm_buff, RecvLen);

    PackHeader_t *Head = (PackHeader_t *)COMM_comm_buff;

    switch(Head->Command)
    {
        case AC_COMMAND_VERSION:
            Result= analyse_version_pack();
            break;
        case AC_COMMAND_POLL_DATA:
            Result = analyse_poll_data_pack();
            // 收到AC板数据后，停止超时计数,并设置连接状态
            if(Result == RT_EOK)
            {   
                rt_timer_stop(&ACCommucationTimeout);
                get_data_center_info()->ACData.BoardConnect = SET;
                ACDevice.TimeoutCount = 0;
            }
            break;
        case AC_COMMAND_ISSUE_INSTRUCTION:
            Result = analyse_control_pack();
            break;
        default:
            break;
    }

    return Result;
}

void send_control_pack(void)
{
    AC_Board_Data_t *ACData = &get_data_center_info()->ACData;
    ControlPack_t Pack;

    Pack.Head.FrameHead = COMM_FRAME_HEAD;
    Pack.Head.Command = AC_COMMAND_ISSUE_INSTRUCTION;
    Pack.Head.Length = sizeof(Pack) - sizeof(Pack.Head);
    Pack.Head.Length = BSWAP_16(Pack.Head.Length);

    if(ACData->ACOutputEnable == ENABLE)
        Pack.ACControlFlag = ACData->OutputControlFlag;
    else
        Pack.ACControlFlag = 0x00;

    if(ACData->ACEnableControl == ENABLE)
        Pack.ControlFlag.ACSWControl = ACSW_AC_MODE;
    else
        Pack.ControlFlag.ACSWControl = ACSW_DC_FORCE_MODE;

    Pack.ControlFlag.ChargerControl = ACData->ChargerControl;

    Pack.PackCRC = BSWAP_16(crc_cumulative_sum(&Pack, sizeof(Pack) - 2));

    _acb_send_one_frame_data(&Pack, sizeof(Pack));
}

void send_poll_data_pack(void)
{
    PollDataPack_t Pack;

    Pack.Head.FrameHead = COMM_FRAME_HEAD;
    Pack.Head.Command = AC_COMMAND_POLL_DATA;
    Pack.Head.Length = sizeof(Pack) - sizeof(Pack.Head);
    Pack.Head.Length = BSWAP_16(Pack.Head.Length);

    Pack.PackCRC = BSWAP_16(crc_cumulative_sum(&Pack, sizeof(Pack) - 2));

    _acb_send_one_frame_data(&Pack, sizeof(Pack));
}

void send_version_pack(void)
{
    PollVersionPack_t Pack;

    Pack.Head.FrameHead = COMM_FRAME_HEAD;
    Pack.Head.Command = AC_COMMAND_VERSION;
    Pack.Head.Length = sizeof(Pack) - sizeof(Pack.Head);
    Pack.Head.Length = BSWAP_16(Pack.Head.Length);

    Pack.PackCRC = BSWAP_16(crc_cumulative_sum(&Pack, sizeof(Pack) - 2));

    _acb_send_one_frame_data(&Pack, sizeof(Pack));

}

/*******************************************************************************************************************/
static rt_err_t acb_rx_ind(rt_device_t dev, rt_size_t size)
{
    /* release semaphore to let bootsh thread rx data */
    rt_event_t SendEvent = get_synch_data_event();

    rt_event_send(SendEvent, SYNCH_ACB_RECV_EVENT);
    return RT_EOK;
}


void ac_board_set_device(const char* device_name)
{
    rt_device_t dev = RT_NULL;

    RT_ASSERT(device_name != RT_NULL);
    dev = rt_device_find(device_name);
    if (dev != RT_NULL && rt_device_open(dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX) == RT_EOK)
    {
        ACDevice.Device = dev;
        /* 设置接收回调函数 */
        rt_device_set_rx_indicate(dev, acb_rx_ind);
    }
    else
    {
        if (ACDevice.Device != RT_NULL){
            /* close old finsh device */
            rt_device_close(ACDevice.Device);
        }
        LOG_E("ac board can not find device: %s\n", device_name);
    }

    ACDevice.SendTimestamps = 0;
}

#define ACB_RECV_ALL_EVENTS      (SYNCH_ACB_RECV_EVENT | SYNCH_ACB_AC_SW_ENABLE_EVENT | SYNCH_ACB_AC_SW_DISABLE_EVENT \
                                    | SYNCH_ACB_OUTPUT_CONTROL_EVENT | SYNCH_ACB_POLL_DATA_EVENT | SYNCH_ACB_COMMUNICATION_TIMEOUT_EVENT \
                                    | SYNCH_ACB_CHARGER_ENABLE_EVENT | SYNCH_ACB_CHARGER_DISABLE_EVENT)

void ac_poll_timer_timeout(void *parameter)
{
    rt_event_t SendEvent = get_synch_data_event();

    rt_event_send(SendEvent, SYNCH_ACB_POLL_DATA_EVENT);
}

void ac_board_communication_timeout(void *parametr)
{
    ACDevice.TimeoutCount++;
    if(ACDevice.TimeoutCount >= 10)
    {
        rt_event_t SendEvent = get_synch_data_event();
        rt_event_send(SendEvent, SYNCH_ACB_COMMUNICATION_TIMEOUT_EVENT);
        ACDevice.TimeoutCount = 0;
    }   
}

/**
 * 初始化AC交流通讯数据，必须读取到AC板的初始化数据才进行下一步
 */
void ac_board_init(void)
{
    // 读取AC板初始化状态
    AC_Board_Data_t *ACData = &get_data_center_info()->ACData;
    ACData->ACOutputEnable = ENABLE;
    ACData->BoardConnect = RESET;
    ACData->ChargerControl = ENABLE;

    // 等待交流板启动完成
    rt_thread_delay(1000);

    while(1)
    {
        rt_event_t RecEvent = get_synch_data_event();
        rt_uint32_t RecEvents = 0;

        send_version_pack();
        LOG_D("Try to connect to AC board...");

        if(rt_event_recv(RecEvent, SYNCH_ACB_RECV_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, 5000, &RecEvents) == RT_EOK)
        {
            if(RecEvents & SYNCH_ACB_RECV_EVENT)
            {
                // 处理接收数据
                rt_err_t Result = acb_analyse(RecEvents);
                rt_event_recv(RecEvent, SYNCH_ACB_RECV_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_NO, RT_NULL);

                if(Result == RT_EOK)
                {
                    // 向PBI同步状态
                    ACData->BoardConnect = SET;
                    break;
                }
            }

        }

    }
}

void ac_thread_entery(void *parameter)
{
    LOG_D("AC board thread running");
    // 设置设备
    ac_board_set_device(ACB_DEVICE_NAME);

    rt_thread_delay(2000);
    ENABLE_ACB_24V();

    // 等待交流板启动完成
    rt_thread_delay(1000);

    ac_board_init();

    rt_timer_init(&ACPollTimer, "ACtimer", ac_poll_timer_timeout, RT_NULL, 2000, RT_TIMER_FLAG_SOFT_TIMER | RT_TIMER_FLAG_PERIODIC);
    rt_timer_init(&ACCommucationTimeout, "ACCommunicationTimeout", ac_board_communication_timeout, RT_NULL, 1500, RT_TIMER_FLAG_SOFT_TIMER | RT_TIMER_FLAG_ONE_SHOT);
    rt_timer_start(&ACPollTimer);
    while(1)
    {
        rt_event_t RecEvent = get_synch_data_event();
        rt_uint32_t RecEvents = 0;

        if(rt_event_recv(RecEvent, ACB_RECV_ALL_EVENTS, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_FOREVER, &RecEvents) == RT_EOK)
        {
            if(RecEvents & SYNCH_ACB_RECV_EVENT)
            {
                // 处理接收数据
                acb_analyse(RecEvents);
                rt_event_recv(RecEvent, SYNCH_ACB_RECV_EVENT, RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, RT_WAITING_NO, RT_NULL);

                rt_timer_start(&ACPollTimer);
            }

            if(RecEvents & (SYNCH_ACB_CHARGER_ENABLE_EVENT | SYNCH_ACB_CHARGER_DISABLE_EVENT | SYNCH_ACB_AC_SW_DISABLE_EVENT | 
                            SYNCH_ACB_AC_SW_ENABLE_EVENT | SYNCH_ACB_OUTPUT_CONTROL_EVENT))
            {
                AC_Board_Data_t *ACData = &get_data_center_info()->ACData;
                AC_Board_Control_t *ACControlData = &get_data_center_info()->ACControlData;

                if(RecEvents & (SYNCH_ACB_CHARGER_ENABLE_EVENT | SYNCH_ACB_CHARGER_DISABLE_EVENT))
                {
                    if(ACControlData->ChargerRequest == SET)
                    {
                        ACControlData->ChargerRequest = RESET;
                        ACData->ChargerControl = ACControlData->ChargerControl;
                    }
                }

                if(RecEvents & (SYNCH_ACB_AC_SW_ENABLE_EVENT | SYNCH_ACB_AC_SW_DISABLE_EVENT))
                {
                    if(ACControlData->ACEnableRequest == SET)
                    {
                        ACControlData->ACEnableRequest = RESET;
                        ACData->ACEnableControl = ACControlData->ACEnableControl;
                    }
                }
                
                send_control_pack();
            }

            // 周期触发发送数据事件，并启动超时计数
            if(RecEvents & SYNCH_ACB_POLL_DATA_EVENT)
            {
                send_poll_data_pack();
                rt_timer_start(&ACCommucationTimeout);
            }

            // 通讯超时，停止超时计数
            if(RecEvents & SYNCH_ACB_COMMUNICATION_TIMEOUT_EVENT)
            {
                get_data_center_info()->ACData.BoardConnect = RESET;
            }   
        }
    }
}
uint8_t ACBThreadStack[ACB_THREAD_STACK_SIZE] = { 0 };
static struct rt_thread acb_thread;
static int ac_thread_init(void)
{
    rt_err_t result = 0;
    result = rt_thread_init(&acb_thread, "ACBoard", ac_thread_entery, RT_NULL, ACBThreadStack,
            ACB_THREAD_STACK_SIZE, ACB_THREAD_PRIORITY, ACB_THREAD_TICK);

    if (RT_EOK == result)
    {
        LOG_D("thread[%s] init ok\n", acb_thread.name);
        rt_thread_startup(&acb_thread);
    }
    else
    {
        LOG_E("thread init fail\n");
    }

    return result;
}
INIT_APP_EXPORT(ac_thread_init);
