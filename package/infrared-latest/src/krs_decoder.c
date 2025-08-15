/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-11-19     18197       the first version
 */
#include <infrared.h>
#include "rtdevice.h"

#define DBG_SECTION_NAME     "krs.decoder"
#define DBG_LEVEL     DBG_INFO
#include <rtdbg.h>

#ifdef INFRARED_KRS_DECODER

#define KRS_BUFF_SIZE  45

static struct decoder_class krs_decoder;
static struct rt_ringbuffer *krs_ringbuff;
struct rt_ringbuffer krs_ringbuffer_t;
static uint8_t krs_ringbuffer_stack[sizeof(struct nec_data_struct) * KRS_BUFF_SIZE + 5];

static struct ir_raw_data read_raw_data[100];
static struct ir_raw_data write_raw_data[100];

static rt_uint8_t krs_state = 0;

static rt_err_t krs_decoder_init(void)
{
    if ((!krs_ringbuff))
    {
        rt_ringbuffer_init(&krs_ringbuffer_t, krs_ringbuffer_stack, sizeof(krs_ringbuffer_stack));
        krs_ringbuff = &krs_ringbuffer_t;

        if (krs_ringbuff)
        {
            krs_decoder.user_data = krs_ringbuff;
            return RT_EOK;
        }
        else
        {
            return -RT_ERROR;
        }
    }
    else
    {
        return -RT_ERROR;
    }
}

static rt_err_t krs_decoder_deinit(void)
{
    return RT_EOK;
}

static rt_err_t krs_decoder_read(struct infrared_decoder_data *nec_data)
{
    if (rt_ringbuffer_get(krs_ringbuff, (rt_uint8_t *) &(nec_data->data.nec), sizeof(struct nec_data_struct))
            == sizeof(struct nec_data_struct))
    {
        LOG_D("KRS addr:0x%01X key:0x%01X repeat:%d", nec_data->data.nec.addr, nec_data->data.nec.key,
                nec_data->data.nec.repeat);
        return RT_EOK;
    }
    else
    {
        return -RT_ERROR;
    }
}

static rt_err_t krs_decoder_control(int cmd, void *arg)
{
    if(cmd == RT_IPC_CMD_RESET)
        krs_state = 0;

    return RT_EOK;
}

static rt_err_t krs_decoder_decode(rt_size_t size)
{
    static struct ir_raw_data state_code[2];

    static struct nec_data_struct krs_data;

    static rt_uint32_t command;
    rt_uint8_t t1;

    if (krs_state == 0x01)
    {
        // 对应 x 电平状态
        if (size >= KRS_BUFF_SIZE)
        {
            // 对应 x 个边沿切换状态
            for (rt_uint8_t i = 0; i < KRS_BUFF_SIZE; i++)
            {
                decoder_read_data(&read_raw_data[i]);
                if (read_raw_data[i].level == IDLE_SIGNAL)
                {
                    if ((read_raw_data[i].us > (1150 - NEC_DEVIATION)) && (read_raw_data[i].us < (1350 + NEC_DEVIATION)))
                    {
                        command <<= 1;
                        command |= 1;
                    }
                    else if ((read_raw_data[i].us > (350 - NEC_DEVIATION))
                            && (read_raw_data[i].us < (550 + NEC_DEVIATION)))
                    {
                        command <<= 1;
                        command |= 0;
                    }
                    if ((read_raw_data[i].us > (34000 - NEC_DEVIATION)) && (read_raw_data[i].us < (36000 + NEC_DEVIATION)))
                    {
                        command = 0;
                    }
                }
                else if ((i == KRS_BUFF_SIZE - 1)
                        && ((read_raw_data[i].us > (350 - NEC_DEVIATION))
                                && (read_raw_data[i].us < (550 + NEC_DEVIATION))))
                {
                    t1 = command >> 8;
                    if (t1 == 0x01)
                    {
                        krs_data.key = (rt_uint8_t)command;
                        krs_data.addr = t1;
                        krs_data.repeat = 0;
                        krs_data.end_tick = rt_tick_get();
                        rt_ringbuffer_put(krs_ringbuff, (rt_uint8_t *) &krs_data, sizeof(struct nec_data_struct));
                        krs_state = 0x00;
                    }
                    else
                    {
                        krs_state = 0x00;
                        krs_data.addr = 0;
                        krs_data.key = 0;
                        krs_data.repeat = 0;

                        LOG_E("command not right: %04X", command);
                        while(decoder_read_data(&read_raw_data[i]) == RT_EOK);
                    }
                }

            }

            krs_state = 0x00;
        }
    }
    else if (krs_state == 0x04)
    {
        decoder_read_data(&state_code[1]);
        if ((state_code[1].level == IDLE_SIGNAL) && ((state_code[1].us > 250) && (state_code[1].us < 550))) /* if guidance code 4500us */
        {
            krs_state = 0x01;
            krs_data.start_tick = rt_tick_get();
            LOG_D("guidance");
        }
        else
        {
            krs_data.repeat = 0;
            krs_state = 0x00;
            LOG_E("no guidance: %dus", state_code[1].us);
            return -RT_ERROR;
        }

        state_code[0].level = NO_SIGNAL;
        state_code[1].level = NO_SIGNAL;
    }
    else
    {
        decoder_read_data(&state_code[0]);
        if ((state_code[0].level == CARRIER_WAVE) && ((state_code[0].us > 1100) && (state_code[0].us < 1400))) /* if (guidance code or repetition code) */
        {
            krs_state = 0x04;
        }
        else
        {
            krs_state = 0x00;
//            LOG_E("no 9000us:%d", state_code[0].us);
            return -RT_ERROR;
        }
    }

    return RT_EOK;
}

static rt_err_t krs_decoder_write(struct infrared_decoder_data *data)
{
    rt_uint8_t addr, key;
    rt_uint32_t data_buff;

    addr = data->data.nec.addr;
    key = data->data.nec.key;

    data_buff = ((addr & 0xFF) << 24) + ((~addr & 0xFF) << 16) + ((key & 0xff) << 8) + (~key & 0xFF);

    /* guidance code */
    write_raw_data[0].level = CARRIER_WAVE;
    write_raw_data[0].us = 9000;
    write_raw_data[1].level = IDLE_SIGNAL;
    write_raw_data[1].us = 4500;

    for (rt_uint8_t index = 0; index < 64; index += 2)
    {
        if (((data_buff << (index / 2)) & 0x80000000)) /* Logic 1 */
        {
            write_raw_data[2 + index].level = CARRIER_WAVE;
            write_raw_data[2 + index].us = 560;
            write_raw_data[2 + index + 1].level = IDLE_SIGNAL;
            write_raw_data[2 + index + 1].us = 1690;
        }
        else /* Logic 0 */
        {
            write_raw_data[2 + index].level = CARRIER_WAVE;
            write_raw_data[2 + index].us = 560;
            write_raw_data[2 + index + 1].level = IDLE_SIGNAL;
            write_raw_data[2 + index + 1].us = 560;
        }
    }

    /* epilog code */
    write_raw_data[66].level = CARRIER_WAVE;
    write_raw_data[66].us = 560;
    write_raw_data[67].level = IDLE_SIGNAL;
    write_raw_data[67].us = 43580;

    if (data->data.nec.repeat > 8)
    {
        data->data.nec.repeat = 8;
    }
    /* repetition code */
    for (rt_uint32_t i = 0; i < (4 * data->data.nec.repeat); i += 4)
    {
        write_raw_data[68 + i].level = CARRIER_WAVE;
        write_raw_data[68 + i].us = 9000;
        write_raw_data[68 + i + 1].level = IDLE_SIGNAL;
        write_raw_data[68 + i + 1].us = 2250;
        write_raw_data[68 + i + 2].level = CARRIER_WAVE;
        write_raw_data[68 + i + 2].us = 560;
        write_raw_data[68 + i + 3].level = IDLE_SIGNAL;
        write_raw_data[68 + i + 3].us = 43580;
    }

    LOG_D("%d size:%d + %d", sizeof(struct ir_raw_data), 68, (data->data.nec.repeat) * 4);
    decoder_write_data(write_raw_data, 68 + (data->data.nec.repeat) * 4);

    rt_thread_mdelay(200);

    return RT_EOK;
}

static struct decoder_ops ops;

int krs_decoder_register()
{
    krs_decoder.name = "krs";

    ops.control = krs_decoder_control;
    ops.decode = krs_decoder_decode;
    ops.init = krs_decoder_init;
    ops.deinit = krs_decoder_deinit;
    ops.read = krs_decoder_read;
    ops.write = krs_decoder_write;

    krs_decoder.ops = &ops;

    ir_decoder_register(&krs_decoder);
    return 0;
}
INIT_PREV_EXPORT(krs_decoder_register);

#endif /* INFRARED_NEC_DECODER */
