/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-08-02     18197       the first version
 */
#include <update_flag.h>
#include <rtthread.h>
#include "drv_flash.h"

#define DBG_TAG "Update"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

/**
  * @brief: 计算指定长度数据的累加和
  * @param[in] {u8} *pData 数据首地址指针
  * @param[in] {uint16_t} size  计算校验和的数据长度
  * @note:
  * @return {u6} 累加和
  */
uint16_t update_crc_cumulative_sum(const void *Data, uint16_t size)
{
    uint16_t sum = 0;
    uint8_t *pData = (uint8_t *)Data;

    for (uint16_t i = 0; i < size; i++)
    {
        sum += pData[i];
    }
    return sum;
}

/**
 * @brief 初始化升级标志位的flash
 */
void update_flag_init(void)
{
    UpdateFlag_t Flag = {IAP_NORMAL, 0};

    STMFlash_read_page(UPDATE_FLAG_ADDRESS, &Flag, sizeof(Flag));
    rt_kprintf("Update FLag: %04X, %04X\n", Flag.Flag, Flag.Status);
    //上电校验标志位是否准确
    save_upgrade_flag_to_flash(Flag);
}

void read_upgrade_flag_from_flash(UpdateFlag_t *Flag)
{
    UpdateFlag_t Temp;
    uint16_t CalcCRC;
    STMFlash_read_page(UPDATE_FLAG_ADDRESS, &Temp, sizeof(UpdateFlag_t));

    // 检验flag CRC
    CalcCRC = update_crc_cumulative_sum(&Temp , 4);
    if(CalcCRC != Temp.FlagCRC)
    {
        LOG_E("Calc CRC: %04X, Recv CRC: %04X", CalcCRC, Temp.FlagCRC);
        Temp.Flag = IAP_NORMAL;
        Temp.Status = IAP_NORMAL;
        Temp.FlagCRC = crc_cumulative_sum(&Temp, 4);

        save_upgrade_flag_to_flash(Temp);
    }

    *Flag = Temp;

}

void save_upgrade_flag_to_flash(UpdateFlag_t Flag)
{

    if(Flag.Flag >=  IAP_ALL_FLAG)
    {
        rt_kprintf("Power on check fail, %04X, %04X\n", Flag.Flag, Flag.Status);
        Flag.Flag = IAP_NORMAL;
        Flag.Status = 0;
    }

    Flag.FlagCRC = update_crc_cumulative_sum(&Flag, 4);
    STMFlash_write_page(UPDATE_FLAG_ADDRESS, &Flag, sizeof(Flag));
}
