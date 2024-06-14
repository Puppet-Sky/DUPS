/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-05-17     18197       the first version
 */
#include "drv_wk2124.h"
#include "stm32f1xx_hal.h"
#include "rtthread.h"
#include "global.h"
#include "board.h"

SPI_HandleTypeDef hspi1, hspi2;
#define WK_SPI1_HANDLE              (&hspi1)
#define WK_SPI2_HANDLE              (&hspi2)
#define WK2124_RESET_TIME           600

typedef struct
{
    SPI_HandleTypeDef *SPIHandle;
    char *CSPin;        // 片选引脚
    char *RstPin;       // 复位引脚
    uint8_t SPort;      // 子串口端口号
} WK2124RemapPort_t;

/****************************************************************************/
/**
 * @brief 延时nms
 * @param nms
 */
static void WK2124_Delay_ms(uint32_t nms)
{
    rt_thread_delay(nms);
}

/**
 * 读写一字节数据
 * @param TxData
 * @param Port
 * @return
 */
static uint8_t WK2124_SPI_ReadWriteByte(uint8_t TxData, WK2124RemapPort_t *Port)
{
    uint8_t RxData = 0x00;
    if (HAL_SPI_TransmitReceive(Port->SPIHandle, &TxData, &RxData, 1, 10) != HAL_OK)
    {
        RxData = 0xFF;
    }
    return RxData;
}

/**
 * @brief 将1~8的子串口端口重映射到对应芯片的子串口号
 * @param Port          0~7的串口号
 * @param RemapPort     对应芯片端口 0~3
 * @return
 */
rt_err_t wk2124_remap_port(WK2124Serial_e Port, WK2124RemapPort_t *RemapPort)
{
    if (RemapPort == RT_NULL)
        return RT_ERROR;

    if (Port < 4)
    {
        RemapPort->SPIHandle = WK_SPI1_HANDLE;
        RemapPort->CSPin = WK2124_SCS;
        RemapPort->RstPin = WK2124_RST;
        RemapPort->SPort = Port;
    }
    else
        return RT_ERROR;

    return RT_EOK;
}

/**
 * 写全局控制寄存器
 * @param Port      映射后的端口
 * @param Reg       寄存器地址
 * @param Value
 */
void WK2124_WriteGReg(WK2124RemapPort_t *Port, uint8_t Reg, uint8_t Value)
{
    if (Port == RT_NULL)
        return;

    gpio_write_output(Port->CSPin, GPIO_PIN_RESET);

    WK2124_SPI_ReadWriteByte(WK2XX_WRITE_REG | Reg, Port);
    WK2124_SPI_ReadWriteByte(Value, Port);

    gpio_write_output(Port->CSPin, GPIO_PIN_SET);

}

/**
 * 读全局寄存器地址
 * @param Port      映射的端口
 * @param Reg       寄存器地址
 * @return  读出的数据
 */
uint8_t WK2124_ReadGReg(WK2124RemapPort_t *Port, uint8_t Reg)
{
    uint8_t Value = 0X00;

    if (Port == RT_NULL)
        return 0xFF;

    gpio_write_output(Port->CSPin, GPIO_PIN_RESET);

    WK2124_SPI_ReadWriteByte(WK2XX_READ_REG | Reg, Port);
    Value = WK2124_SPI_ReadWriteByte(0X00, Port);

    gpio_write_output(Port->CSPin, GPIO_PIN_SET);

    return Value;
}

/**
 * SPI 写子串口单个寄存器
 * @param Port  映射后的端口
 * @param Reg   寄存器地址
 * @param Value 写入的数据
 */
void WK2124_WriteSReg(WK2124RemapPort_t *Port, uint8_t Reg, uint8_t Value)
{
    if (Port == RT_NULL)
        return;

    gpio_write_output(Port->CSPin, GPIO_PIN_RESET);

    WK2124_SPI_ReadWriteByte(WK2XX_WRITE_REG | (Port->SPort << 4) | Reg, Port);
    WK2124_SPI_ReadWriteByte(Value, Port);

    gpio_write_output(Port->CSPin, GPIO_PIN_SET);
}

/**
 * 读子串口单个寄存器
 * @param Port  映射后的端口
 * @param Reg   寄存器地址
 * @return读取的寄存器值，0xFF表示无效
 */
uint8_t WK2124_ReadSReg(WK2124RemapPort_t *Port, uint8_t Reg)
{
    uint8_t Value = 0X00;

    if (Port == RT_NULL)
        return 0xFF;

    gpio_write_output(Port->CSPin, GPIO_PIN_RESET);

    WK2124_SPI_ReadWriteByte(WK2XX_READ_REG | (Port->SPort << 4) | Reg, Port);
    Value = WK2124_SPI_ReadWriteByte(0X00, Port);

    gpio_write_output(Port->CSPin, GPIO_PIN_SET);

    return Value;
}

rt_err_t WK2124_WriteFIFO(WK2124RemapPort_t *Port, const void* Buf, uint16_t BuffLen)
{
    if (Port == RT_NULL)
        return RT_ERROR;

    gpio_write_output(Port->CSPin, GPIO_PIN_RESET);

    WK2124_SPI_ReadWriteByte(WK2XX_WRITE_FIFO | (Port->SPort << 4), Port);
    HAL_SPI_Transmit(Port->SPIHandle, (uint8_t *) Buf, BuffLen, 100);

    gpio_write_output(Port->CSPin, GPIO_PIN_SET);

    return RT_EOK;
}

rt_err_t WK2124_ReadFIFO(WK2124RemapPort_t *Port, const void* Buf, uint16_t BuffLen)
{
    if (Port == RT_NULL)
        return RT_ERROR;

    uint8_t *RecievrBuff = (uint8_t *) Buf;

    gpio_write_output(Port->CSPin, GPIO_PIN_RESET);

    WK2124_SPI_ReadWriteByte(WK2XX_READ_FIFO | (Port->SPort << 4), Port);
    HAL_SPI_Receive(Port->SPIHandle, RecievrBuff, BuffLen, 100);

    gpio_write_output(Port->CSPin, GPIO_PIN_SET);

    return RT_EOK;
}

/**
 * 从串口读取指定长度数据，当FIFP缓冲区数据不足时，有多少读多少
 * @param Port          虚拟端口映射
 * @param RecvBuff      接收数据缓冲区
 * @param BuffLen       缓冲区长度
 * @param RecvLen       期望接收数据长度
 * @return实际接收长度
 */
uint16_t wk2124_recv_data(WK2124RemapPort_t *Port, void *RecvBuff, uint16_t BuffLen, uint16_t RecvLen)
{
    uint8_t State = 0, ReadNums = 0;
    // 读取子串口FSR 寄存器
    State = WK2124_ReadSReg(Port, WK2XXX_FSR_REG);

    // 接收FIFP非空
    if(State & WK2XXX_FSR_RDAT_BIT)
    {
        ReadNums = WK2124_ReadSReg(Port, WK2XXX_RFCNT_REG);
        ReadNums = (RecvLen > ReadNums) ? ReadNums : RecvLen;
        WK2124_ReadFIFO(Port, RecvBuff, ReadNums);
    }

    return ReadNums;
}

/**
 * 从指定子串口发送数据包
 * @param Port          虚拟串口号
 * @param Buff          发送数据包
 * @param BuffLen       发送的数据长度
 * @return实际发送的长度
 */
uint16_t wk2124_send_packet(WK2124Serial_e SerialPort, void *SendBuff, uint16_t BuffLen, uint16_t Timeout)
{
    uint8_t State = 0, SendLen = 0;
    uint16_t LeftSendLen = BuffLen;
    WK2124RemapPort_t Port;
    uint8_t *Buf = (uint8_t *)SendBuff;
    rt_tick_t TimeoutTick = rt_tick_get();

    wk2124_remap_port(SerialPort, &Port);

    // 在超时时间范围内尝试发送数据
    while(LeftSendLen)
    {
        State = WK2124_ReadSReg(&Port, WK2XXX_FSR_REG);

        // FIFO 队列为满
        if((State & WK2XXX_FSR_TFULL_BIT) == 0x00)
        {
            WK2124_Delay_ms(5);

            // 超时返回
            if(rt_tick_get() - TimeoutTick > Timeout)
                return BuffLen - LeftSendLen;
        }


        // 读取发送FIFO已用空间
        State = WK2124_ReadSReg(&Port, WK2XXX_TFCNT_REG);

        // 更新状态
        SendLen = ((256 - State) > LeftSendLen) ? LeftSendLen : (256 - State);
        LeftSendLen = (State > LeftSendLen) ? 0 : (LeftSendLen - SendLen);

        WK2124_WriteFIFO(&Port, Buf, SendLen);
        Buf += SendLen;
    }

    return BuffLen - LeftSendLen;
}

/**
 * 从指定至川口读取数据包
 * @param Port          虚拟串口号
 * @param RecvBuff      接收数据包缓冲区
 * @param BuffLen       缓冲区长度
 * @param RecvLen       接收长度
 * @param Timeout       超时时间，单位ms
 * @return实际接收数据包长度
 */
uint16_t wk2124_recv_packet(WK2124Serial_e SerialPort, void *RecvBuff, uint16_t BuffLen, uint16_t RecvLen, uint16_t Timeout)
{
    WK2124RemapPort_t Port;
    rt_tick_t TimeoutTick = rt_tick_get();
    uint16_t ReadLens = 0, Len = 0;
    uint8_t *Buff = (uint8_t *)RecvBuff;

    // 剩下接收长度
    uint8_t LeftRecvLen = RecvLen;

    // 映射端口
    wk2124_remap_port(SerialPort, &Port);

    // 读取帧头判断起始位置
    while(ReadLens == 0)
    {
        // 接收帧头
        Len = wk2124_recv_data(&Port, Buff + ReadLens, BuffLen - ReadLens, 1);

        // 0x01是 modbus地址
        if(Len > 0 && Buff[0] == 0x01)
        {
            ReadLens++;
            LeftRecvLen--;
            TimeoutTick = rt_tick_get();
            break;
        }

        if(rt_tick_get() - TimeoutTick > 10)
        {
            return 0;
        }
    }

    // 持续接收数据，直至超时
    while(LeftRecvLen)
    {
        // 读取数据
        Len = wk2124_recv_data(&Port, Buff + ReadLens, BuffLen - ReadLens, LeftRecvLen);

        // 读出数据非空, 继续读
        if(Len)
        {
            ReadLens += Len;
            LeftRecvLen -= Len;
            continue;
        }
        else
            WK2124_Delay_ms(10);

        // 超过指定超时时间，返回
        if(rt_tick_get() - TimeoutTick > Timeout)
            break;
    }

    return ReadLens;
}

/**
 * 计算设置的波特率寄存器值
 * @param fosc          // 外部晶振频率
 * @param Baudrate      // 串口晶振频率
 * @param BAUD0         //
 * @param BAUD1
 * @param PRES
 */
void WK2124_PortCalcBaudrate(uint32_t fosc, uint32_t Baudrate, uint8_t* BAUD0, uint8_t* BAUD1, uint8_t* PRES)
{
    float value = (float)fosc / (float)(Baudrate << 4);
    *BAUD0 = (((uint32_t)value) - 1) & 0XFF;
    *BAUD1 = ((((uint32_t)value) - 1) >> 8) & 0XFF;
    *PRES  = ((uint32_t)(value * 10)) % 10;
}

void WK2124_PortInit(WK2124Serial_e SerialPort, uint32_t Baudrate)
{
    uint8_t BAUD0 = 0, BAUD1 = 0, PRES = 0, value = 0, ret = 0;

    WK2124RemapPort_t SPort, *Port;
    wk2124_remap_port(SerialPort, &SPort);
    Port = &SPort;

    // 使能子串口时钟
    value = WK2124_ReadGReg(Port, WK2XXX_GENA_REG);
    value |= (1 << Port->SPort);
    WK2124_WriteGReg(Port, WK2XXX_GENA_REG, value);
    ret = WK2124_ReadGReg(Port, WK2XXX_GENA_REG);   // ret = 0x3X

    value = WK2124_ReadGReg(Port, WK2XXX_GENA_REG);
    value |= (1 << Port->SPort);
    WK2124_WriteGReg(Port, WK2XXX_GENA_REG, value);
    ret = WK2124_ReadGReg(Port, WK2XXX_GENA_REG);

    // 软件复位子串口
    value = WK2124_ReadGReg(Port, WK2XXX_GRST_REG);
    value |= (1 << Port->SPort);
    WK2124_WriteGReg(Port, WK2XXX_GRST_REG, value);
    ret = WK2124_ReadGReg(Port, WK2XXX_GRST_REG);

    // 使能子串口总中断
    value = WK2124_ReadGReg(Port, WK2XXX_GIER_REG);
    value |= (1 << Port->SPort);

    WK2124_WriteGReg(Port, WK2XXX_GIER_REG, value);
    ret = WK2124_ReadGReg(Port, WK2XXX_GIER_REG);   // ret = (0x01 << i)

    // 使能子串口FIFO相关中断
    value = WK2124_ReadSReg(Port, WK2XXX_SIER_REG);
    // value |= WK2XXX_SIER_RFTRIG_IEN_BIT;                // 接收FIFO触点中断
    // value |= WK2XXX_SIER_TFEMPTY_IEN_BIT;                  // 发送FIFO空中断
    value |= WK2XXX_SIER_RXOUT_IEN_BIT; // 接收FIFO超时中断
    WK2124_WriteSReg(Port, WK2XXX_SIER_REG, value);
    ret = WK2124_ReadSReg(Port, WK2XXX_SIER_REG);   // ret = 0x02

    // 设置FCR寄存器
    value = 0;
    value |= WK2XXX_FCR_RFRST_BIT; // 复位接收FIFO
    value |= WK2XXX_FCR_TFRST_BIT; // 复位发送FIFO
    value |= WK2XXX_FCR_RFEN_BIT;  // 使能接收FIFO(这一步必须)
    value |= WK2XXX_FCR_TFEN_BIT;  // 使能发送FIFO(这一步必须)
    value |= (0 << 4);  // 设置接收FIFO触点固定为8字节
    value |= (0 << 6);  // 设置发送FIFO触点固定为8字节
    WK2124_WriteSReg(Port, WK2XXX_FCR_REG, value);

    // 返回0x01
    ret = WK2124_ReadSReg(Port, WK2XXX_FCR_REG);

    // 切换到page1设置中断触点和波特率
    WK2124_WriteSReg(Port, WK2XXX_SPAGE_REG, 1);
    ret = WK2124_ReadSReg(Port, WK2XXX_SPAGE_REG);

    WK2124_WriteSReg(Port, WK2XXX_RFTL_REG, 10); // 设置接收触点为10个字节
    ret = WK2124_ReadSReg(Port, WK2XXX_RFTL_REG);   // ret = 0x0A

    WK2124_WriteSReg(Port, WK2XXX_TFTL_REG, 10); // 设置发送触点为10个字节
    ret = WK2124_ReadSReg(Port, WK2XXX_TFTL_REG);   // ret = 0x0A

    WK2124_PortCalcBaudrate(WK_CRASTAL_CLK, Baudrate, &BAUD0, &BAUD1, &PRES);  // 计算波特率

    WK2124_WriteSReg(Port, WK2XXX_BAUD1_REG, BAUD1); // 设置BAUD1
    ret = WK2124_ReadSReg(Port, WK2XXX_BAUD1_REG);

    WK2124_WriteSReg(Port, WK2XXX_BAUD0_REG, BAUD0); // 设置BAUD0
    ret = WK2124_ReadSReg(Port, WK2XXX_BAUD0_REG);

    WK2124_WriteSReg(Port, WK2XXX_PRES_REG, PRES); // 设置PRES
    ret = WK2124_ReadSReg(Port, WK2XXX_PRES_REG);

    // 切换回page0
    WK2124_WriteSReg(Port, WK2XXX_SPAGE_REG, 0);
    ret = WK2124_ReadSReg(Port, WK2XXX_SPAGE_REG);

    // 使能子串口收发
    value = WK2124_ReadSReg(Port, WK2XXX_SCR_REG);
    value |= WK2XXX_SCR_TXEN_BIT;
    value |= WK2XXX_SCR_RXEN_BIT;
    WK2124_WriteSReg(Port, WK2XXX_SCR_REG, value);
    ret = WK2124_ReadSReg(Port, WK2XXX_SCR_REG);
    UNUSED(ret);
}

/**
 * @brief 复位WK2124芯片
 */
void WK2124_Rst(void)
{
    WK2124_RST1_OFF;
    WK2124_Delay_ms(50);
    WK2124_RST1_ON;
    WK2124_Delay_ms(50);
}

/**
 * 初始化所有的端口
 */
void WK2124_Port_ALL(void)
{
    WK2124_PortInit(WK2124_SERIAL_PORT_2, INVERTER_SERIAL_BAUDRATE);

}

/**
 * 开机初始化WK2124芯片，上电复位、初始化所有子串口
 */
void wk2124_init(void)
{
    // SPI初始化已在系统初始化时完成

    // 初始化WK2124中断指示脚, GPIO初始化已经在Global初始化完成

    // 芯片上电复位
    WK2124_Rst();

    // 初始化对应的子串口端口
    WK2124_Port_ALL();

}

/**
 * 从若干WK2124芯片中读取全局中断标志位，并拼接成一个
 * @param Mode
 * @return GIFR
 */
uint8_t read_wk2124_GIFR(uint16_t Mode)
{
    uint8_t GIFR = 0;
    // 读取子串口全局中断寄存器
    WK2124RemapPort_t Port;
    if(Mode == 0x00)
    {
        wk2124_remap_port(WK2124_SERIAL_PORT_1, &Port);
        GIFR = WK2124_ReadGReg(&Port, WK2XXX_GIFR_REG);
    }
    else if(Mode == 0x01)
    {
        // 读取第二篇芯片的标志中断位
        wk2124_remap_port(WK2124_SERIAL_PORT_5, &Port);
        GIFR = WK2124_ReadGReg(&Port, WK2XXX_GIFR_REG);

    }

    return GIFR;
}

/**
 * 清空全局中断标志
 * @param Mode
 */
void clear_wk2124_GIFR(uint16_t Mode)
{
    WK2124RemapPort_t Port;
    if(Mode == 0x00)
    {
        wk2124_remap_port(WK2124_SERIAL_PORT_1, &Port);
        WK2124_WriteGReg(&Port, WK2XXX_GIFR_REG, 0x00);
    }
    else if(Mode == 0x01)
    {
        wk2124_remap_port(WK2124_SERIAL_PORT_5, &Port);
        WK2124_WriteGReg(&Port, WK2XXX_GIFR_REG, 0x00);
    }
}

void WK2124_IRQHandler(uint8_t SelectChip)
{
    uint8_t GIFR = 0, SIFR = 0;
    uint8_t MaxPortNum = 0;

    // 确认最多有几个端口启用了

    // 一块芯片最多读取4个串口
    MaxPortNum = 4;

    // 读取子串口全局中断寄存器
    WK2124RemapPort_t Port;
    GIFR = read_wk2124_GIFR(SelectChip);

    // 查询哪个串口触发中断
    for(int i = 0; i < MaxPortNum; i++)
    {
        if((GIFR >> i) & 0x0001)
        {
            wk2124_remap_port((i + SelectChip * 4), &Port);
            SIFR = WK2124_ReadSReg(&Port, WK2XXX_SIFR_REG);

            // 有接收FIFO触点中断
            if (SIFR & WK2XXX_SIFR_RFTRIG_INT_BIT)
            {

            }

            // 有接收FIFO超时中断
            if (SIFR & WK2XXX_SIFR_RXOVT_INT_BIT)
            {
                rt_event_t SendEvent = get_virtual_serial_event();
                rt_event_send(SendEvent, (0x0001 << (i + SelectChip * 4)));
            }

            // 有发送FIFO触点中断
            if (SIFR & WK2XXX_SIFR_TFTRIG_INT_BIT)
            {

            }

            // 有发送FIFO空中断
            if (SIFR & WK2XXX_SIFR_TFEMPTY_INT_BIT)
            {

            }

            // 有接收FIFO数据错误中断
            if (SIFR & WK2XXX_SIFR_FERR_INT_BIT)
            {

            }
        }
    }

    // 清空芯片中断标志位
    clear_wk2124_GIFR(SelectChip);
}


/****************************************************************************************/
static void MX_GPIO_Init(void)
{
    /* USER CODE BEGIN MX_GPIO_Init_1 */
    /* USER CODE END MX_GPIO_Init_1 */

    /* GPIO Ports Clock Enable */
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* USER CODE BEGIN MX_GPIO_Init_2 */
    /* USER CODE END MX_GPIO_Init_2 */
}

/**
 * @brief SPI1 Initialization Function
 * @param None
 * @retval None
 */
void MX_SPI1_Init(void)
{
    /* SPI1 parameter configuration*/
    hspi1.Instance = SPI1;
    hspi1.Init.Mode = SPI_MODE_MASTER;
    hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi1.Init.NSS = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_64;
    hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial = 10;
    if (HAL_SPI_Init(&hspi1) != HAL_OK)
    {
        Error_Handler();
    }
    /* USER CODE BEGIN SPI1_Init 2 */

    /* USER CODE END SPI1_Init 2 */

}

/**
 * @brief SPI2 Initialization Function
 * @param None
 * @retval None
 */
void MX_SPI2_Init(void)
{
    /* SPI2 parameter configuration*/
    hspi2.Instance = SPI2;
    hspi2.Init.Mode = SPI_MODE_MASTER;
    hspi2.Init.Direction = SPI_DIRECTION_2LINES;
    hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi2.Init.NSS = SPI_NSS_SOFT;
    hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_32;
    hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    hspi2.Init.CRCPolynomial = 10;
    if (HAL_SPI_Init(&hspi2) != HAL_OK)
    {
        Error_Handler();
    }

}

int rt_hw_spi_init(void)
{
    MX_GPIO_Init();

#ifdef BSP_USING_SPI1
    MX_SPI1_Init();
    gpio_init_output(WK2124_SCS);
#endif

#ifdef BSP_USING_SPI2
    MX_SPI2_Init();
    gpio_init_output(FLASH_CSS);
#endif

    return RT_EOK;
}
INIT_APP_EXPORT(rt_hw_spi_init);





