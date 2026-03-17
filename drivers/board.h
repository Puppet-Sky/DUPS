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

//#define BSP_USING_USB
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
#define INS_FAULT_IN        "PA1"   // 绝缘漏电检测
#define INS_FAULT_OUT       "PA2"
#define INVERT_RC           "PA8"   // 逆变器RC控制接口
#define WK2124_SCS          "PA15"   // WK2124片选脚

// Port B
#define WK2124_RST          "PB6"   // WK2124芯片复位引脚
#define WK2124_IRQ          "PB7"   // WK2124芯片中断信号
#define X_IN                "PB10"  // 红外检测引脚
#define HOLD_ON_BACKUP      "PB11"  // HOLD_ON 备份控制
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
#define ALARM_SIGN_OUTPUT       "PD7"
#define RS485_RTC               "PD12"  // MODBUS控制信号
#define BOARD_24V_CONTROL       "PD13"  // 直流板24V总控制
#define ACBOARD_24VCONTROL      "PD14"  // 交流板24V控制
#define CHARGE_PRE_CONTROL      "PD15"  // 充电预充开关


// Port E
#define WDG             "PE4"
#define HOLD_ON         "PE10"
#define BAORD_5V_CONTROL    "PE11"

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

#define ENABLE_ACB_24V()                gpio_write_output(ACBOARD_24VCONTROL, GPIO_PIN_RESET)
#define DISABLE_ACB_24()                gpio_write_output(ACBOARD_24VCONTROL, GPIO_PIN_SET)

#define ENABLE_SYSTEM_24V()                gpio_write_output(BOARD_24V_CONTROL, GPIO_PIN_SET)
#define DISABLE_SYSTEM_24()                gpio_write_output(BOARD_24V_CONTROL, GPIO_PIN_RESET)

#define ENABLE_SYSTEM_5V()                 gpio_write_output(BAORD_5V_CONTROL, GPIO_PIN_SET)
#define DISABLE_SYSTEM_5V()                gpio_write_output(BAORD_5V_CONTROL, GPIO_PIN_RESET)

/*-------------------------- HARDWARE TIMER CONFIG BEGIN --------------------------*/

/** if you want to use hardware timer you can use the following instructions.
 *
 * STEP 1, open hwtimer driver framework support in the RT-Thread Settings file
 *
 * STEP 2, define macro related to the hwtimer
 *                 such as     #define BSP_USING_TIM  and
 *                             #define BSP_USING_TIM1
 *
 * STEP 3, copy your hardwire timer init function from stm32xxxx_hal_msp.c generated by stm32cubemx to the end of board.c file
 *                 such as     void HAL_TIM_Base_MspInit(TIM_HandleTypeDef* htim_base)
 *
 * STEP 4, modify your stm32xxxx_hal_config.h file to support hardwere timer peripherals. define macro related to the peripherals
 *                 such as     #define HAL_TIM_MODULE_ENABLED
 *
 */

 #define BSP_USING_TIM
 #ifdef BSP_USING_TIM
 /*#define BSP_USING_TIM15*/
 #define BSP_USING_TIM3
 /*#define BSP_USING_TIM17*/
 #endif

#ifdef __cplusplus
}
#endif

#endif /* __BOARD_H__ */
