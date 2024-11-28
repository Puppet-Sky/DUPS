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
    save_upgrade_flag_to_flash(Flag.Flag);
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

        save_upgrade_flag_to_flash(IAP_NORMAL);
    }

    *Flag = Temp;

}

void save_upgrade_flag_to_flash(Upgrade_Flag_e Flag)
{
    UpdateFlag_t UpdateFlag;

    if(Flag >=  IAP_ALL_FLAG)
    {
        rt_kprintf("Power on check fail, %04X\n", Flag);
        UpdateFlag.Flag = IAP_NORMAL;
        UpdateFlag.Status = 0;
    }
    else
        UpdateFlag.Flag = Flag;

    UpdateFlag.FlagCRC = update_crc_cumulative_sum(&Flag, 4);
    STMFlash_write_page(UPDATE_FLAG_ADDRESS, &UpdateFlag, sizeof(UpdateFlag));
}

void JumpToApp(uint32_t app_addr)
{
    uint32_t i=0;
    void (*SysMemBootJump)(void);        /* 声明一个函数指针 */
    __IO uint32_t BootAddr = app_addr;

    if (((*(__IO uint32_t*)BootAddr) & 0x2FFE0000 ) == 0x20000000)
    {

        LOG_I("Jump to App\n");
        /* 设置所有时钟到默认状态，使用HSI时钟 */
        HAL_RCC_DeInit();

        /* 关闭全局中断 */
        __set_PRIMASK(1);

        /* 关闭滴答定时器，复位到默认值 */
        SysTick->CTRL = 0;
        SysTick->LOAD = 0;
        SysTick->VAL = 0;

        /* 关闭所有中断，清除所有中断挂起标志 */
        for (i = 0; i < 8; i++)
        {
            NVIC->ICER[i]=0xFFFFFFFF;
            NVIC->ICPR[i]=0xFFFFFFFF;
        }

        /* 使能全局中断 */
        __set_PRIMASK(0);

        /* 跳转到系统BootLoader，首地址是MSP，地址+4是复位中断服务程序地址 */
        SysMemBootJump = (void (*)(void)) (*((uint32_t *) (BootAddr + 4)));

        /* 设置主堆栈指针 */
        __set_MSP(*(uint32_t *)BootAddr);

        /* 在RTOS工程，这条语句很重要，设置为特权级模式，使用MSP指针 */
        __set_CONTROL(0);

        /* 跳转到系统BootLoader */
        SysMemBootJump();
    }
    else
    {
        //跳转失败，没有APP程序，需要下载APP
        LOG_I("Jump to IAP failed\n");
//        save_upgrade_flag_to_flash(IAP_APP_NEED_UPGRADE);

        // 重启单片机
        JumpToApp(UPDATE_IAP_ADDRESS);
    }
}

