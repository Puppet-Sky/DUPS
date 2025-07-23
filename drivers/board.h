/*
 * Copyright (c) 2006-2023, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-10-25     RealThread   first version
 */

#ifndef __BOARD_H__
#define __BOARD_H__

#include <stm32f1xx.h>
#include <drv_common.h>
#include "drv_pin.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*-------------------------- CHIP CONFIG BEGIN --------------------------*/

#define CHIP_FAMILY_STM32
#define CHIP_SERIES_STM32F1
#define CHIP_NAME_STM32F103VC

/*-------------------------- CHIP CONFIG END --------------------------*/

/*-------------------------- ROM/RAM CONFIG BEGIN --------------------------*/

#define ROM_START              ((uint32_t)0x08000000)
#define ROM_SIZE               (256 * 1024)
#define ROM_END                ((uint32_t)(ROM_START + ROM_SIZE))

#define RAM_START              (0x20000000)
#define RAM_SIZE               (48 * 1024)
#define RAM_END                (RAM_START + RAM_SIZE)

/*-------------------------- ROM/RAM CONFIG END --------------------------*/

/*-------------------------- CLOCK CONFIG BEGIN --------------------------*/

#define BSP_CLOCK_SOURCE                  ("HSE")
#define BSP_CLOCK_SOURCE_FREQ_MHZ         ((int32_t)0)
#define BSP_CLOCK_SYSTEM_FREQ_MHZ         ((int32_t)72)

/*-------------------------- CLOCK CONFIG END --------------------------*/

/*-------------------------- UART CONFIG BEGIN --------------------------*/

/** After configuring corresponding UART or UART DMA, you can use it.
 *
 * STEP 1, define macro define related to the serial port opening based on the serial port number
 *                 such as     #define BSP_USING_UART1
 *
 * STEP 2, according to the corresponding pin of serial port, define the related serial port information macro
 *                 such as     #define BSP_UART1_TX_PIN       "PA9"
 *                             #define BSP_UART1_RX_PIN       "PA10"
 *
 */

#define BSP_USING_UART1
#define BSP_UART1_TX_PIN       "PA9"
#define BSP_UART1_RX_PIN       "PA10"

#define BSP_USING_UART2
#define BSP_UART2_TX_PIN       "PD5"
#define BSP_UART2_RX_PIN       "PD6"
#define BSP_UART2_BAUDRATE      115200

#define BSP_USING_UART3
#define BSP_UART3_TX_PIN       "PD8"
#define BSP_UART3_RX_PIN       "PD9"
#define BSP_UART3_BARDRATE      115200

#define BSP_USING_UART4  //需要Remap
#define BSP_UART4_TX_PIN       "PC10"
#define BSP_UART4_RX_PIN       "PC11"
#define BSP_UART4_BAUDRATE      115200

#define BSP_USING_UART5
#define BSP_UART5_TX_PIN       "PC12"
#define BSP_UART5_RX_PIN       "PD2"
#define BSP_UART5_BARDRATE      115200

#define BSP_USING_USB
#define USB_D_P                 "PA11"
#define USB_D_N                 "PA12"

#define BSP_USING_SPI1
#define BSP_SPI1_SCLK           "PB3"
#define BSP_SPI1_MOSI           "PB4"
#define BSP_SPI1_MISO           "PB5"

#define BSP_USING_SPI2
#define BSP_SPI2_SCLK           "PB13"
#define BSP_SPI2_MISO           "PB14"
#define BSP_SPI2_MOSI           "PB15"

/*-------------------------- UART CONFIG END --------------------------*/


/*-------------------------- GPIO CONFIG BEGIN --------------------------*/

// I2C功能引脚定义
#define CTRL1       "PE7"   // ADS7142 I2C 功能引脚
#define SDA1        "PE8"
#define SCL1        "PE9"

#define CTRL2       "PB0"  // ADS7142 I2C 功能引脚
#define SDA2        "PB1"
#define SCL2        "PB2"

#define CTRL3       "PA7"   // ADS7142 I2C 功能引脚
#define SDA3        "PC4"
#define SCL3        "PC5"

#define CTRL4       "PA4"  // ADS7142 I2C 功能引脚
#define SDA4        "PA5"
#define SCL4        "PA6"

/*----------------- 其他功能引脚定义 ---------------------*/
// Port A
#define INVERT_RC           "PA8"   // 逆变器RC控制接口
#define WK2124_SCS          "PA15"   // WK2124片选脚

// Port B
#define WK2124_RST          "PB6"   // WK2124芯片复位引脚
#define WK2124_IRQ          "PB7"   // WK2124芯片中断信号
#define FLASH_CSS           "PB12"   // 外置FLASH 片选脚

// Port C
#define TEMP1               "PC0"   // 腔体温度
#define TEMP2               "PC1"   // MOS管温度
#define TEMP3               "PC2"   // MOS管温度
#define TEMP4               "PC3"  // MOS管温度
#define AC_SW_IN            "PC6"   // 外部开关检测
#define PRECHARGE_CONTROL   "PC7"
#define BAT_CONTROL         "PC8"
#define CHARGE_CONTROL      "PC9"

// Port D
#define RS485_RTC               "PD12"  // MODBUS控制信号
#define BOARD_24V_CONTROL       "PD13"  // 直流板24V总控制
#define ACBOARD_24VCONTROL      "PD14"  // 交流板24V控制
#define CHARGE_PRE_CONTROL      "PD15"  // 充电预充开关


// Port E
#define WDG             "PE4"  // 交流输入检测
#define HOLD_ON         "PE10"  // 外部交流输入控制
#define IR_K1           "PE11"
#define IR_K2           "PE12"
#define IR_K3           "PE13"
#define IR_K4           "PE14"
#define IR_K5           "PE15"

/************************************************************************************/
#define ENABLE_DE_RE()              gpio_write_output(RS485_RTC, SET)
#define DISABLE_DE_RE()             gpio_write_output(RS485_RTC, RESET)

#define ENABLE_INVERTER_OUTPUT()        gpio_write_output(INVERT_RC, GPIO_PIN_RESET)
#define DISABLE_INVERTER_OUTPUT()       gpio_write_output(INVERT_RC, GPIO_PIN_SET)

#define ENABLE_BATTERY_OUTPUT()         gpio_write_output(BAT_CONTROL, GPIO_PIN_SET)
#define DISABLE_BATTERY_OUTPUT()        gpio_write_output(BAT_CONTROL, GPIO_PIN_RESET)

#define ENABLE_PRECHARGE_CONTROL()      gpio_write_output(PRECHARGE_CONTROL, GPIO_PIN_SET)
#define DISABLE_PRECHARGE_CONTROL()     gpio_write_output(PRECHARGE_CONTROL, GPIO_PIN_RESET)

#define ENABLE_CHARGE_PRE_CONTROL()     gpio_write_output(CHARGE_PRE_CONTROL, GPIO_PIN_SET)
#define DISABLE_CHAGRE_PRE_CONTROL()    gpio_write_output(CHARGE_PRE_CONTROL, GPIO_PIN_RESET)

#define ENABLE_BATTERY_CHARGING()       gpio_write_output(CHARGE_CONTROL, GPIO_PIN_SET)
#define DISABLE_BATTERY_CHARGING()      gpio_write_output(CHARGE_CONTROL, GPIO_PIN_RESET)


#ifdef __cplusplus
}
#endif

#endif /* __BOARD_H__ */
