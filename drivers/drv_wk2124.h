/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-05-17     18197       the first version
 */
#ifndef DRIVERS_DRV_WK2124_H_
#define DRIVERS_DRV_WK2124_H_

#include "board.h"
#include "drv_pin.h"

// 片选与复位引脚控制
#define WK2124_RST1_OFF          gpio_write_output(WK2124_RST, GPIO_PIN_RESET)
//#define WK2124_RST2_OFF          gpio_write_output(SPI2_RST, GPIO_PIN_RESET)
#define WK2124_RST1_ON           gpio_write_output(WK2124_RST, GPIO_PIN_SET)
//#define WK2124_RST2_ON           gpio_write_output(SPI2_RST, GPIO_PIN_SET)

#define WK2124_CS1_OFF          gpio_write_output(WK2124_SCS, GPIO_PIN_RESET)
#define WK2124_CS1_ON           gpio_write_output(WK2124_SCS, GPIO_PIN_SET)
//#define WK2124_CS2_OFF          gpio_write_output(BSP_SPI2_CSS, GPIO_PIN_RESET)
//#define WK2124_CS2_ON           gpio_write_output(BSP_SPI2_CSS, GPIO_PIN_SET)
///////////////////////////////////////////////////////

#define WK2124_IRQ_1_Read       gpio_read_input(WK2124_IRQ)
/*************The debug control **********************************/


/*************Functional control interface************************/
#define WK_FIFO_FUNCTION
//#define WK_FlowControl_FUNCTION
#define WK_WORK_KTHREAD
//#define WK_RS485_FUNCTION
//#define WK_RSTGPIO_FUNCTION
//#define WK_CSGPIO_FUNCTION
/*************SPI control interface******************************/
#define SPI_LEN_LIMIT       50                  //MAX<=255
#define WK_RESET_TIME       5000                // WK2124无数据接收中断复位时间(2s)

/*************Uart Setting interface******************************/
#define WK2XXX_TXFIFO_LEVEL     (0x01) /* TX FIFO level */
#define WK2XXX_RXFIFO_LEVEL     (0x40) /* RX FIFO level */

#define WK2XXX_STATUS_PE    1
#define WK2XXX_STATUS_FE    2
#define WK2XXX_STATUS_BRK   4
#define WK2XXX_STATUS_OE    8

typedef enum
{
    WK2124_SERIAL_PORT_1,
    WK2124_SERIAL_PORT_2,
    WK2124_SERIAL_PORT_3,
    WK2124_SERIAL_PORT_4,
    WK2124_SERIAL_PORT_5,
    WK2124_SERIAL_PORT_6,
    WK2124_SERIAL_PORT_7,
    WK2124_SERIAL_PORT_8,
}WK2124Serial_e;


/******************************************/
#define     NR_PORTS                    4
//
#define     SERIAL_WK2XXX_MAJOR         207
#define     CALLOUT_WK2XXX_MAJOR        208
#define     MINOR_START                 5
//wk2xxx hardware configuration
#define     wk2xxx_spi_speed            10000000
//#define   WK_CRASTAL_CLK              (24000000)
#define     WK_CRASTAL_CLK              (8000000)       //8M
#define     WK2XXX_ISR_PASS_LIMIT       2
#define     PORT_WK2XXX                 1
/******************************************/


/************** WK2XXX register definitions********************/

#define     WK2XX_WRITE_REG     0x00    /*Write Register Command add */
#define     WK2XX_READ_REG      0x40    /*READ Register Command add */
#define     WK2XX_WRITE_FIFO    0x80    /*Write Data  FIFO Command add */
#define     WK2XX_READ_FIFO     0xC0    /*Read Data FIFO Command add */
/*wk2xxx  Global register address defines*/
#define     WK2XXX_GENA_REG     0X00    /*Slave UART Clock Set */
#define     WK2XXX_GRST_REG     0X01    /*Reset Slave UART*/
#define     WK2XXX_GMUT_REG     0X02    /*Master UART Control*/
#define     WK2XXX_GIER_REG     0X10    /*Slave UART Interrupt Enable */
#define     WK2XXX_GIFR_REG     0X11    /*Slave UART Interrupt Flag*/
#define     WK2XXX_GPDIR_REG    0X21    /*GPIO Direction*/ /*WK2168/WK2212*/
#define     WK2XXX_GPDAT_REG    0X31    /*GPIO Data Input and Data Output*/ /*WK2168/WK2212*/


/*****************************
****wk2xxx  slave uarts  register address defines****
******************************/
#define     WK2XXX_SPAGE_REG    0X03    /*Slave UART Register page selection*/
#define     WK2XXX_PAGE1        1
#define     WK2XXX_PAGE0        0

/*PAGE0**/
#define     WK2XXX_SCR_REG      0X04    /*Slave UART Transmitter and Receiver Enable*/
#define     WK2XXX_LCR_REG      0X05    /* Line Control */
#define     WK2XXX_FCR_REG      0X06    /* FIFO control */
#define     WK2XXX_SIER_REG     0X07    /* Interrupt enable */
#define     WK2XXX_SIFR_REG     0X08    /* Interrupt Identification */
#define     WK2XXX_TFCNT_REG    0X09    /* TX FIFO counter */
#define     WK2XXX_RFCNT_REG    0X0A    /* RX FIFO counter */
#define     WK2XXX_FSR_REG      0X0B    /* FIFO Status */
#define     WK2XXX_LSR_REG      0X0C    /* Line Status */
#define     WK2XXX_FDAT_REG     0X0D    /* Write transmit FIFO data or Read receive FIFO data */
#define     WK2XXX_FWCR_REG     0X0E    /* Flow  Control */
#define     WK2XXX_RS485_REG    0X0F    /* RS485 Control */
/*PAGE1*/
#define     WK2XXX_BAUD1_REG    0X04    /* Divisor Latch High */
#define     WK2XXX_BAUD0_REG    0X05    /* Divisor Latch Low */
#define     WK2XXX_PRES_REG     0X06    /* Divisor Latch Fractional Part */
#define     WK2XXX_RFTL_REG     0X07    /* Receive FIFO Trigger Level */
#define     WK2XXX_TFTL_REG     0X08    /* Transmit FIFO Trigger Level */
#define     WK2XXX_FWTH_REG     0X09    /*Flow control trigger high level*/
#define     WK2XXX_FWTL_REG     0X0A    /*Flow control trigger low level*/
#define     WK2XXX_XON1_REG     0X0B    /* Xon1 word */
#define     WK2XXX_XOFF1_REG    0X0C    /* Xoff1 word */
#define     WK2XXX_SADR_REG     0X0D    /*RS485 auto address*/
#define     WK2XXX_SAEN_REG     0X0E    /*RS485 auto address mask*/
#define     WK2XXX_RRSDLY_REG   0X0F    /*RTS delay when transmit in RS485*/


//wkxxx register bit defines
/*GENA register*/
#define     WK2XXX_GENA_UT4EN_BIT       0x08
#define     WK2XXX_GENA_UT3EN_BIT       0x04
#define     WK2XXX_GENA_UT2EN_BIT       0x02
#define     WK2XXX_GENA_UT1EN_BIT       0x01
/*GRST register*/
#define     WK2XXX_GRST_UT4SLEEP_BIT    0x80
#define     WK2XXX_GRST_UT3SLEEP_BIT    0x40
#define     WK2XXX_GRST_UT2SLEEP_BIT    0x20
#define     WK2XXX_GRST_UT1SLEEP_BIT    0x10
#define     WK2XXX_GRST_UT4RST_BIT      0x08
#define     WK2XXX_GRST_UT3RST_BIT      0x04
#define     WK2XXX_GRST_UT2RST_BIT      0x02
#define     WK2XXX_GRST_UT1RST_BIT      0x01
/*GIER register bits*/
#define     WK2XXX_GIER_UT4IE_BIT       0x08
#define     WK2XXX_GIER_UT3IE_BIT       0x04
#define     WK2XXX_GIER_UT2IE_BIT       0x02
#define     WK2XXX_GIER_UT1IE_BIT       0x01
/*GIFR register bits*/
#define     WK2XXX_GIFR_UT4INT_BIT      0x08
#define     WK2XXX_GIFR_UT3INT_BIT      0x04
#define     WK2XXX_GIFR_UT2INT_BIT      0x02
#define     WK2XXX_GIFR_UT1INT_BIT      0x01
/*SPAGE register bits*/
#define     WK2XXX_SPAGE_PAGE_BIT       0x01
/*SCR register bits*/
#define     WK2XXX_SCR_SLEEPEN_BIT      0x04
#define     WK2XXX_SCR_TXEN_BIT         0x02
#define     WK2XXX_SCR_RXEN_BIT         0x01
/*LCR register bits*/
#define     WK2XXX_LCR_BREAK_BIT        0x20
#define     WK2XXX_LCR_IREN_BIT         0x10

#define     WK2XXX_LCR_PAEN_BIT         0x08
#define     WK2XXX_LCR_PAM1_BIT         0x04
#define     WK2XXX_LCR_PAM0_BIT         0x02
/*ODD Parity*/
#define     WK2XXX_LCR_ODD_PARITY       0x0a
/*Even Parity*/
#define     WK2XXX_LCR_EVEN_PARITY      0x0c
/*Parity :=0*/
#define     WK2XXX_LCR_SPACE_PARITY     0x08
/*Parity :=1*/
#define     WK2XXX_LCR_MARK_PARITY      0x0e

#define     WK2XXX_LCR_STPL_BIT         0x01


/*FCR register bits*/
#define     WK2XXX_FCR_TFEN_BIT           0x08
#define     WK2XXX_FCR_RFEN_BIT           0x04
#define     WK2XXX_FCR_TFRST_BIT          0x02
#define     WK2XXX_FCR_RFRST_BIT          0x01
/*SIER register bits*/
#define     WK2XXX_SIER_FERR_IEN_BIT      0x80
#define     WK2XXX_SIER_CTS_IEN_BIT       0x40
#define     WK2XXX_SIER_RTS_IEN_BIT       0x20
#define     WK2XXX_SIER_XOFF_IEN_BIT      0x10
#define     WK2XXX_SIER_TFEMPTY_IEN_BIT   0x08
#define     WK2XXX_SIER_TFTRIG_IEN_BIT    0x04
#define     WK2XXX_SIER_RXOUT_IEN_BIT     0x02
#define     WK2XXX_SIER_RFTRIG_IEN_BIT    0x01
/*SIFR register bits*/
#define     WK2XXX_SIFR_FERR_INT_BIT      0x80
#define     WK2XXX_SIFR_CTS_INT_BIT       0x40
#define     WK2XXX_SIFR_RTS_INT_BIT       0x20
#define     WK2XXX_SIFR_XOFF_INT_BIT      0x10
#define     WK2XXX_SIFR_TFEMPTY_INT_BIT   0x08
#define     WK2XXX_SIFR_TFTRIG_INT_BIT    0x04
#define     WK2XXX_SIFR_RXOVT_INT_BIT     0x02
#define     WK2XXX_SIFR_RFTRIG_INT_BIT    0x01
/*FSR register bits*/
#define     WK2XXX_FSR_RFOE_BIT           0x80
#define     WK2XXX_FSR_RFBI_BIT           0x40
#define     WK2XXX_FSR_RFFE_BIT           0x20
#define     WK2XXX_FSR_RFPE_BIT           0x10

#define     WK2XXX_FSR_ERR_MASK           0xF0

#define     WK2XXX_FSR_RDAT_BIT           0x08
#define     WK2XXX_FSR_TDAT_BIT           0x04
#define     WK2XXX_FSR_TFULL_BIT          0x02
#define     WK2XXX_FSR_TBUSY_BIT          0x01
/*LSR register bits*/
#define     WK2XXX_LSR_BRK_ERROR_MASK     0X0F  /* BI, FE, PE, OE bits */
#define     WK2XXX_LSR_OE_BIT             0x08
#define     WK2XXX_LSR_BI_BIT             0x04
#define     WK2XXX_LSR_FE_BIT             0x02
#define     WK2XXX_LSR_PE_BIT             0x01
/*FWCR register bits*/
#define     WK2XXX_FWCR_RTS_BIT           0x02
#define     WK2XXX_FWCR_CTS _BIT          0x01
/*RS485 register bits*/
#define     WK2XXX_RS485_RSRS485_BIT      0x40
#define     WK2XXX_RS485_ATADD_BIT        0x20
#define     WK2XXX_RS485_DATEN_BIT        0x10
#define     WK2XXX_RS485_RTSEN_BIT        0x02
#define     WK2XXX_RS485_RTSINV_BIT       0x01

/////////////////////////////////////////////////////////


/////////////////////////////////////////////////////////
void wk2124_init(void);
uint16_t wk2124_recv_packet(WK2124Serial_e SerialPort, void *RecvBuff, uint16_t BuffLen, uint16_t RecvLen, uint16_t Timeout);
uint16_t wk2124_send_packet(WK2124Serial_e SerialPort, void *SendBuff, uint16_t BuffLen, uint16_t Timeout);
void WK2124_IRQHandler(uint8_t SelectChip);
void WK2124_Port_ALL(void);
void WK2124_PortInit(WK2124Serial_e SerialPort, uint32_t Baudrate);


#endif /* DRIVERS_DRV_WK2124_H_ */
