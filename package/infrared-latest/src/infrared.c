/*
 * Copyright (c) 2006-2019, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2019-03-25     balanceTWK   the first version
 */

#include <infrared.h>
#include "rtdevice.h"

#define DBG_SECTION_NAME     "infrared"
#define DBG_LEVEL     DBG_INFO
#include <rtdbg.h>

static struct infrared_class infrared;

struct rt_ringbuffer infrared_ringbuffer;
uint8_t infrared_ringbuffer_data[INFRARED_BUFF_SIZE * sizeof(struct ir_raw_data)];
uint8_t key_message_stack[sizeof(struct infrared_key)*20];

struct infrared_device
{
    struct rt_thread parser;                 // 线程
    struct rt_thread key_parser;             // 按键组码

    rt_sem_t    rx_sem;                 // 接收信号量

    rt_mq_t     key_mq;                 // 键值消息队列

    char *decoder;                      // 解码协议

    rt_uint32_t flag;                   // 标志位
};

#define INFRARED_DECODER_CHANGE         (0x0001 << 0)

uint8_t parser_stack[400];
uint8_t key_parser_stack[400];
typedef struct infrared_device* infrared_device_t;
struct rt_semaphore infrared_rx_sem;
struct rt_messagequeue infrared_key_mq;
static struct infrared_device infrared_d;

struct decoder_class* ir_find_decoder(const char* name)
{
    for(rt_uint8_t i = 0;i<infrared.count;i++)
    {
        if(rt_strcmp(infrared.decoder_tab[i]->name,name) == 0)
        {
            return infrared.decoder_tab[i];
        }
    }
    return RT_NULL;
}

rt_err_t ir_select_decoder(const char* name)/* Selective decoder */
{
    struct decoder_class* decoder;

    decoder = ir_find_decoder(name);

    if(decoder)
    {
        if(infrared.current_decoder)
        {
            infrared.current_decoder->ops->deinit();
        }
        infrared.current_decoder = decoder;
        if(infrared.current_decoder->ops->init)
        {
            infrared.current_decoder->ops->init();
        }
        LOG_D("select decoder name:%s\n",infrared.decoder_tab[i]->name);
        return RT_EOK;
    }
    LOG_W("The decoder%s cannot be found",name);

    return -RT_ERROR;
}

rt_err_t ir_decoder_register(struct decoder_class *decoder)/* Registered decoder */
{
    infrared.decoder_tab[infrared.count] = decoder;
    infrared.count++;
    return RT_EOK;
}

rt_err_t decoder_read_data(struct ir_raw_data* data)
{
    if(rt_ringbuffer_get(infrared.ringbuff, (rt_uint8_t*)data, 4) == sizeof(struct ir_raw_data))
    {
//        LOG_I("Code level: %02X, us: %d", data->level, data->us);
        return RT_EOK;
    }
    else
    {
        return -RT_ERROR;
    }
}

rt_err_t driver_report_raw_data(rt_uint8_t level,rt_uint32_t us)/* Low-level driver usage */
{
    struct ir_raw_data data;

    if(infrared.current_decoder)
    {
        data.level = level;
        data.us = us;

        if( rt_ringbuffer_put(infrared.ringbuff, (rt_uint8_t*)&data, sizeof(struct ir_raw_data)) == sizeof(struct ir_raw_data) )
        {
            if(infrared_d.rx_sem)
                rt_sem_release(infrared_d.rx_sem);
            LOG_D("it_ringbuffer put success | count:%d;0x%01X;us:%d",(rt_ringbuffer_data_len(infrared.ringbuff)/sizeof(struct ir_raw_data)),data.level,data.us);
//            infrared.current_decoder->ops->decode(rt_ringbuffer_data_len(infrared.ringbuff)/4);
        }
        else
        {
            LOG_E("ir_ringbuffer put fail");
            if(infrared_d.rx_sem)
                rt_sem_release(infrared_d.rx_sem);

            return RT_EFULL;
        }

        return RT_EOK;
    }
    return -RT_ERROR;
}

struct infrared_class* infrared_init(void)/* Initializes the necessary functions of the decoder */
{
    if(!infrared.ringbuff)
    {
        rt_ringbuffer_init(&infrared_ringbuffer,infrared_ringbuffer_data,sizeof(infrared_ringbuffer_data));
        infrared.ringbuff = &infrared_ringbuffer;
    }

    return &infrared;
}

int infrared_deinit(void)/* release resource */
{
    return 0;
}

int infrared_reset(void)
{
    rt_ringbuffer_reset(infrared.ringbuff);
    infrared.current_decoder->ops->control(RT_IPC_CMD_RESET, RT_NULL);
    rt_sem_control(infrared_d.rx_sem, RT_IPC_CMD_RESET, RT_NULL);
    LOG_I("ring buff has been reset");
    return 0;
}

rt_err_t decoder_write_data(struct ir_raw_data* data, rt_size_t size)
{
    infrared.send(data, size);
    return RT_EOK;
}
rt_err_t infrared_get_key(struct infrared_key *key, rt_uint32_t timeout)
{
    if(infrared_d.key_mq == RT_NULL)
    {
        rt_memset(key, 0, sizeof(struct infrared_key));
        return RT_ERROR;
    }

    return rt_mq_recv(infrared_d.key_mq, key, sizeof(struct infrared_key), timeout);
}

rt_err_t infrared_read(const char* decoder_name, struct infrared_decoder_data* data)
{
    struct decoder_class *decoder;

    if(decoder_name)
    {
        decoder = ir_find_decoder(decoder_name);
    }
    else
    {
        decoder = infrared.current_decoder;
    }

    if(decoder)
    {
        return decoder->ops->read(data);
    }
    return -RT_ERROR;
}

rt_err_t infrared_write(const char* decoder_name, struct infrared_decoder_data* data)
{
    struct decoder_class *decoder;

    if(decoder_name)
    {
        decoder = ir_find_decoder(decoder_name);
    }
    else
    {
        decoder = infrared.current_decoder;
    }

    if(decoder)
    {
        return decoder->ops->write(data);
    }
    return -RT_ERROR;
}

/**
 * ������������ƽ���̣��Զ�ѡ��ʹ�ú��ֽ���Э��
 * @param diff_us
 */
void decoder_manager(rt_uint32_t diff_us)
{
    if(diff_us > 8000 && diff_us < 10000)
        infrared_d.decoder = "nec";
    else if(diff_us > 1100 && diff_us < 1400)
        infrared_d.decoder ="krs";
    else
        infrared_d.decoder ="nec";

    if(rt_strcmp(infrared.current_decoder->name, infrared_d.decoder))
        infrared_d.flag |= INFRARED_DECODER_CHANGE;
}

void infrared_decode_thread_entery(void *parameter)
{
    LOG_I("infrared decoder start...");

    while(1)
    {
        if(infrared_d.rx_sem && (rt_sem_take(infrared_d.rx_sem, RT_WAITING_FOREVER) == RT_EOK))
        {
            if(infrared_d.flag & INFRARED_DECODER_CHANGE)
            {
                ir_select_decoder(infrared_d.decoder);

                infrared_d.flag &= ~INFRARED_DECODER_CHANGE;
            }

            infrared.current_decoder->ops->decode(RT_RINGBUFFER_SIZE(infrared.ringbuff)/4);
        }
    }
}

/**
 * @brief 处理红外按键事件
 * @param send_key 要发送的按键事件结构体
 * @param key_data 当前按键数据
 * @param last_key 上一次按键数据
 * @param flag 按键状态标志位
 * @note 根据按键时序判断按键类型(单击/双击/长按)并发送按键消息
 */
#define KEY_HOLD_TIME    2000   // 2秒
#define KEY_DCLICK_TIME  250    // 双击间隔时间
void process_key_event(struct infrared_key *send_key, struct infrared_decoder_data *key_data, struct infrared_decoder_data *last_key, rt_uint8_t *flag)
{
    static rt_uint32_t toltal_tick = 0;
    if (last_key->data.nec.key != key_data->data.nec.key)
    {
        toltal_tick = 0;
        if (*flag & (0x01 << 0))
            rt_mq_send(infrared_d.key_mq, send_key, sizeof(struct infrared_key));

        send_key->key = key_data->data.nec.key;
        send_key->mode = KEY_MODE_CLICK;
        send_key->addr = key_data->data.nec.addr;

        *flag |= (0x01 << 0);
    }
    else
    {
        int tick_diff = key_data->data.nec.start_tick - last_key->data.nec.end_tick;
        toltal_tick += tick_diff; // 累积时间差
        LOG_I("tick diff: %dms", tick_diff);

        if (tick_diff < 120)
        {
            if (send_key->mode != KEY_MODE_HOLD && send_key->mode != KEY_MODE_CLICK)
                rt_mq_send(infrared_d.key_mq, send_key, sizeof(struct infrared_key));

            /* 超过2s后自动发送，按键设为长按 */
            if(toltal_tick > KEY_HOLD_TIME)
            {
                send_key->mode = KEY_MODE_HOLD;
                rt_mq_send(infrared_d.key_mq, send_key, sizeof(struct infrared_key));
            }

        }
        else if (tick_diff < KEY_DCLICK_TIME)
        {
            if (send_key->mode == KEY_MODE_CLICK)
                send_key->mode = KEY_MODE_DCLICK;
            else
            {
                rt_mq_send(infrared_d.key_mq, send_key, sizeof(struct infrared_key));
                last_key->data.nec.key = 0x00;
            }
        }
    }
}

void infrared_key_thread_entery(void *parameter)
{
    struct infrared_decoder_data key_data, last_key;
    struct infrared_key send_key;
    rt_err_t result;
    rt_uint8_t flag;

    rt_memset(&last_key, 0, sizeof(last_key));
    rt_memset(&send_key, 0, sizeof(send_key));

    while(1)
    {
        if ((result = infrared_read(RT_NULL, &key_data)) == RT_EOK)
        {
            if (key_data.data.nec.repeat)
            {
                LOG_I("repeat%d", key_data.data.nec.repeat);
            }
            else
            {
                LOG_I("APP addr:0x%02X key:0x%02X", key_data.data.nec.addr, key_data.data.nec.key);
            }

            process_key_event(&send_key, &key_data, &last_key, &flag);
            last_key = key_data;
        }

        if (flag & (0x01 << 0))
        {
            if (rt_tick_get() - last_key.data.nec.end_tick > 300)
            {
                rt_mq_send(infrared_d.key_mq, &send_key, sizeof(send_key));
                flag &= ~(0x01 << 0);
                last_key.data.nec.key = 0x00;
            }
        }

        rt_thread_mdelay(10);
    }
}


rt_err_t infrared_thread_init(void)
{
    rt_err_t    result;

    /*创建线程*/
    result = rt_thread_init(&infrared_d.parser, "infrared", infrared_decode_thread_entery, RT_NULL, parser_stack, sizeof(parser_stack), 8, 20);
    result = rt_thread_init(&infrared_d.key_parser, "key", infrared_key_thread_entery, RT_NULL, key_parser_stack, sizeof(key_parser_stack), 8, 20);

    if (result != RT_EOK)
    {
        LOG_E("infrared thread init fail. STEP1");
        result = -RT_ENOMEM;
        goto __exit;
    }

    /*创建信号量*/
    result = rt_sem_init(&infrared_rx_sem, "infr_sem", 0, RT_IPC_FLAG_FIFO);
    infrared_d.rx_sem = &infrared_rx_sem;
    if (result != RT_EOK)
    {
        LOG_E("infrared thread init fail. STEP2");
        result = -RT_ENOMEM;
        goto __exit;
    }

    result = rt_mq_init(&infrared_key_mq, "key_mq", key_message_stack, sizeof(struct infrared_key), sizeof(key_message_stack), RT_IPC_FLAG_FIFO);
    infrared_d.key_mq = &infrared_key_mq;
    if(result != RT_EOK)
    {
        LOG_E("infrared thread init fail. STEP3");
        result = -RT_ENOMEM;
        goto __exit;
    }

    /* 启动线程 */
    rt_thread_startup(&infrared_d.parser);
    rt_thread_startup(&infrared_d.key_parser);
    ir_select_decoder("krs");

    return RT_EOK;

__exit:
    return result;
}
