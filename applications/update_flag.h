/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-08-02     18197       the first version
 */
#ifndef APPLICATIONS_UPDATE_FLAG_H_
#define APPLICATIONS_UPDATE_FLAG_H_

#include <stm32f1xx_hal.h>

#define UPDATE_FLAG_ADDRESS            (0x8000000 + (0x800 * 126))         //保存在页
#define UPDATE_APPLICATION_ADDRESS            (0x8000000 + (0x800 * 20))         //bootloader 占用40K数据
#define UPDATE_IAP_ADDRESS              (0x8000000)

/*内部flash 以16位组织内存，尽量按照16位*N进行读写*/
typedef struct UpdateFlag
{
    uint16_t Flag;              //升级标志位
    uint16_t Status;            //升级状态
    uint16_t FlagCRC;           //标志校验和
}UpdateFlag_t;

typedef enum
{
    IAP_NORMAL = 0x00,          //不要进行OTA升级操作
    IAP_APP_NEED_UPGRADE = 0x01,    //需要升级
    IAP_BMS_NEED_UPGRADE,        //BMS需要升级
    IAP_IS_UPGRADING,           //正在升级
    IAP_UPGRADE_SUCCESS,        //OTA 升级完成
    IAP_UPGRADE_FAIL,           //OTA 升级失败

    IAP_ALL_FLAG,
}Upgrade_Flag_e;

void update_flag_init(void);
void read_upgrade_flag_from_flash(UpdateFlag_t *Flag);
void save_upgrade_flag_to_flash(Upgrade_Flag_e Flag);
void JumpToApp(uint32_t app_addr);

uint16_t crc_cumulative_sum(const void *Data, uint16_t size);

#endif /* APPLICATIONS_UPDATA_FLAG_H_ */
