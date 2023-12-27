/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-21     18197       the first version
 */
#ifndef DRIVERS_DRV_FLASH_H_
#define DRIVERS_DRV_FLASH_H_




void FLASH_If_Init(void);
uint32_t read_data_from_flash(uint32_t address);
void STMFlash_read_page(uint32_t Address, void *data, uint32_t length);
void STMFlash_write_page(uint32_t Address, void *data, uint32_t length);

#endif /* DRIVERS_DRV_FLASH_H_ */
