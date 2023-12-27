/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-08-02     18197       the first version
 */
#include <rtthread.h>
#include "stm32f1xx_hal.h"
#include "global.h"
#include "drv_flash.h"

void write_data_to_flash(uint32_t address, uint32_t data)
{
    HAL_FLASH_Unlock(); // 解锁Flash

    // 擦除Flash扇区
    FLASH_EraseInitTypeDef eraseInitStruct;
    eraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;
    eraseInitStruct.PageAddress = address;
    eraseInitStruct.NbPages = 1;
    uint32_t pageError = 0;
    HAL_FLASHEx_Erase(&eraseInitStruct, &pageError);

    // 写入数据
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address, data);

    HAL_FLASH_Lock(); // 锁定Flash
}

uint32_t read_data_from_flash(uint32_t address)
{
    return *(__IO uint32_t*)address; // 直接读取Flash地址中的数据
}

/**
 * @brief 在一页中连续写指定长度的数据，数据长度要为偶数
 * @param Address
 * @param data
 * @param length
 */
void STMFlash_write_page(uint32_t Address, void *data, uint32_t length)
{
    uint8_t *Data  = (uint8_t *)data;

    HAL_FLASH_Unlock(); // 解锁Flash
    // 擦除Flash扇区
    FLASH_EraseInitTypeDef eraseInitStruct;
    eraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;
    eraseInitStruct.PageAddress = Address;
    eraseInitStruct.NbPages = 1;
    uint32_t pageError = 0;
    HAL_FLASHEx_Erase(&eraseInitStruct, &pageError);

    for(uint32_t i = 0; i < length; i += 2)
    {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, Address + i, *(uint16_t *)(Data + i));
    }
    HAL_FLASH_Lock(); // 锁定FlashAddress
}


/**
 * @brief 在一页中，读指定长度的数据
 * @param Address
 * @param data
 * @param length
 */
void STMFlash_read_page(uint32_t Address, void *data, uint32_t length)
{
    uint16_t *Data  = (uint16_t *)data;

    rt_memcpy(Data, (uint16_t *)Address, length);
}

/**
 * @brief 初始化升级标志位的flash
 */
void FLASH_If_Init(void)
{
    /* Unlock the Program memory */
    HAL_FLASH_Unlock();

    /* Clear all FLASH flags */
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);


    //  STMFlash_read_page(UPDATE_FLAG_ADDRESS, &Flag, sizeof(Flag));

    /* Unlock the Program memory */
    HAL_FLASH_Lock();

    //上电校验标志位是否准确
}

