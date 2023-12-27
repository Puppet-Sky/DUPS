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
#define BSP_UART3_TX_PIN       "PB10"
#define BSP_UART3_RX_PIN       "PB11"
#define BSP_UART3_BARDRATE      115200

#define BSP_USING_UART4
#define BSP_UART4_TX_PIN       "PC10"
#define BSP_UART4_RX_PIN       "PC11"
#define BSP_UART4_BAUDRATE      115200

//#define BSP_USING_UART5
#define BSP_UART5_TX_PIN       "PC12"
#define BSP_UART5_RX_PIN       "PD2"
#define BSP_UART5_BARDRATE      115200

/*-------------------------- UART CONFIG END --------------------------*/


/*-------------------------- GPIO CONFIG BEGIN --------------------------*/

// I2C功能引脚定义
#define CTRL1       "PC8"   // ADS7142 I2C 功能引脚
#define SCL1        "PC9"
#define SDA1        "PA8"

#define CTRL2       "PD15"  // ADS7142 I2C 功能引脚
#define SCL2        "PC6"
#define SDA2        "PC7"

#define CTRL3       "PD12"  // ADS7142 I2C 功能引脚
#define SCL3        "PD13"
#define SDA3        "PD14"

#define CTRL4       "PD9"   // ADS7142 I2C 功能引脚
#define SCL4        "PD10"
#define SDA4        "PD11"

#define CTRL5       "PB5"   // ADS7142 I2C 功能引脚
#define SCL5        "PB6"
#define SDA5        "PB7"

#define CTRL6       "PB9"   // ADS7142 I2C 功能引脚
#define SCL6        "PE0"
#define SDA6        "PE1"

#define CTRL7       "PE4"   // ADS7142 I2C 功能引脚
#define SCL7        "PE3"
#define SDA7        "PE2"

#define CTRL8       "PC4"   // ADS7142 I2C 功能引脚
#define SCL8        "PA7"
#define SDA8        "PA6"


/*----------------- 其他功能引脚定义 ---------------------*/
// Port A
#define CDI_AD       "PA3"   // 充放电电流检测

// Port B
#define DSG_C        "PB0"   // 放电控制开关
#define CHG_C        "PB1"   // 充电控制开关
#define WDG          "PB12"  // 看门狗复位引脚

// Port D
#define IR_K1        "PD0"   // 红外按键信号
#define IR_K2        "PD1"
#define IR_K3        "PD2"
#define IR_K4        "PD3"
#define IR_K5        "PD4"
#define RS485_C      "PD7"   // BMS 485 控制脚

// Port E
#define DSG_P_IN     "PE7"   // 放电保护检测
#define DSG_P_R      "PE8"   // 放电保护检测复位
#define CHG_P_IN     "PE9"   // 充电保护检测
#define CHG_P_R      "PE10"  // 充电保护检测复位
#define AC_IN        "PE11"  // 交流输入检测
#define AC_SW        "PE12"  // 外部交流输入控制
#define DE_RE        "PE15"  // 上位机485控制脚





#ifdef __cplusplus
}
#endif

#endif /* __BOARD_H__ */
