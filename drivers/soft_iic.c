/******************************************************************************
#include <soft_iic.h>
*  
*  版权所有（c)，2022-08-26，Yiri
*  
*******************************************************************************
*  
*  文件名称：SoftI2C.c
*  版 本 号：V1.0
*  作    者：赵茂松
*  生成日期：2022年9月13日
*  
*  功能描述：软件模拟I2C
*  
*  修改历史：
*         1. 日    期：2022年9月13日
*            作    者：赵茂松
*            修改内容：创建文件
*  
******************************************************************************/
/*----------------------------------------------*
 *  标准库头文件                                *
 *----------------------------------------------*/
#include <stm32f1xx_hal.h>
/*----------------------------------------------*
 *  非标准库头文件                              *
 *----------------------------------------------*/
#include "global.h"
#include "soft_iic.h"
#include "drv_pin.h"
/*----------------------------------------------*
 *  宏定义                                      *
 *----------------------------------------------*/
#ifdef RT_USING_I2C0
#define I2C0_SDA_PIN		    GPIO_PIN_7      //GPIO_PIN_9
#define I2C0_SDA_PIN_SOURCE     GPIO_AF_4
#define I2C0_SCL_PIN		    GPIO_PIN_6      //GPIO_PIN_8
#define I2C0_SCL_PIN_SOURCE     GPIO_AF_4
#define I2C0_SDA_GPIO			GPIOB
#define I2C0_SCL_GPIO			GPIOB
#define I2C0_SDA_GPIO_RCC       RCU_GPIOB
#define I2C0_SCL_GPIO_RCC       RCU_GPIOB
#define RCC_I2C0	            RCU_I2C0
#endif /*RT_USING_I2C0*/
    
    
#ifdef RT_USING_I2C1
#define I2C1_SDA_PIN	        GPIO_PIN_11
#define I2C1_SDA_PIN_SOURCE     GPIO_AF_4
#define I2C1_SCL_PIN	        GPIO_PIN_10
#define I2C1_SCL_PIN_SOURCE     GPIO_AF_4
#define I2C1_SDA_GPIO	    	GPIOB
#define I2C1_SCL_GPIO	    	GPIOB
#define I2C1_SDA_GPIO_RCC   	RCU_GPIOB
#define I2C1_SCL_GPIO_RCC   	RCU_GPIOB
#define RCC_I2C1	    RCU_I2C1
#endif /*RT_USING_I2C1*/
    
    
#ifdef RT_USING_I2C2
#define I2C2_SDA_PIN		    GPIO_PIN_9
#define I2C2_SDA_PIN_SOURCE     GPIO_AF_4
#define I2C2_SCL_PIN		    GPIO_PIN_8
#define I2C2_SCL_PIN_SOURCE     GPIO_AF_4
#define I2C2_SDA_GPIO			GPIOC
#define I2C2_SCL_GPIO			GPIOA
#define I2C2_SDA_GPIO_RCC   	RCU_GPIOC
#define I2C2_SCL_GPIO_RCC   	RCU_GPIOA
#define RCC_I2C2	            RCU_I2C2
#endif /*RT_USING_I2C2*/

/*----------------------------------------------*
 *  数据类型定义                                *
 *----------------------------------------------*/

/*----------------------------------------------*
 *  常量定义                                    *
 *----------------------------------------------*/

/*----------------------------------------------*
 *  全局变量定义                                *
 *----------------------------------------------*/
#define DBG_TAG "IIC"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include "rtthread.h"

#define SOFT_I2C_PRINT          LOG_D
/*----------------------------------------------*
 *  函数声明                                    *
 *----------------------------------------------*/

/*----------------------------------------------*
 *  函数实现                                    *
 *----------------------------------------------*/
static void soft_I2C_RCC_Configuration(void)
{

}

/******************************************硬件层抽象封装*********************************************/
/*I2C软件延时函数*/
static void soft_i2c_us_delay(I2C_Struct *i2c)
{
    extern void rt_hw_us_delay(rt_uint32_t us);
    rt_hw_us_delay(i2c->I2C_Speed);
}

/*将SDA线设置成输出模式*/
void soft_I2C_SDA_OUT(I2C_Struct *i2c)
{
    gpio_init_output_od(i2c->IIC_SDA);
}

/*将SDA线设置成输入模式*/
void soft_I2C_SDA_IN(I2C_Struct *i2c)
{
   gpio_init_input(i2c->IIC_SDA);
}

/*读取SDA输入*/
GPIO_PinState soft_i2c_SDA_read(I2C_Struct *i2c)
{
    return gpio_read_input(i2c->IIC_SDA);
}

/*拉高SDA线*/
void soft_i2c_SDA_set(I2C_Struct *i2c)
{
    gpio_write_output(i2c->IIC_SDA, GPIO_PIN_SET);
}

/*拉低SDA线*/
void soft_i2c_SDA_reset(I2C_Struct *i2c)
{
    gpio_write_output(i2c->IIC_SDA, GPIO_PIN_RESET);
}

/*拉高SCL线*/
void soft_i2c_SCL_set(I2C_Struct *i2c)
{
    gpio_write_output(i2c->IIC_SCL, GPIO_PIN_SET);
}


/*拉低SCL线*/
void soft_i2c_SCL_reset(I2C_Struct *i2c)
{
    gpio_write_output(i2c->IIC_SCL, GPIO_PIN_RESET);
}

/*读取时钟线状态*/
uint8_t soft_i2c_SCL_input(I2C_Struct *i2c)
{
    uint8_t Bit = RESET;
//    gpio_init_input(i2c->IIC_SCL);
    Bit = gpio_read_input(i2c->IIC_SCL);
//    gpio_init_output_od(i2c->IIC_SCL);

    return Bit;
}
/**********************************************************************************************/

/************************************软件I2C时序函数*******************************************/
//产生IIC起始信号
static void soft_i2c_start(I2C_Struct *i2c)
{
    uint16_t temp = 0;
    soft_I2C_SDA_OUT(i2c);
    /*恢复初始状态*/
    soft_i2c_SDA_set(i2c);
    soft_i2c_us_delay(i2c);
    soft_i2c_SCL_set(i2c); 
    soft_i2c_us_delay(i2c);

    while(soft_i2c_SCL_input(i2c) == 0)
    {
        if(temp++ > 20000)
            return;
    }
    
    /*当SCL为高时，拉到SDA，表示一个启动信号*/
    soft_i2c_us_delay(i2c);
    soft_i2c_SDA_reset(i2c);
    soft_i2c_us_delay(i2c);
    /*钳住I2C总线，准备发送数据*/
    soft_i2c_SCL_reset(i2c);
}

//产生IIC停止信号
void soft_i2c_stop(I2C_Struct *i2c)
{
    soft_I2C_SDA_OUT(i2c);

    /*准备发送结束信号*/
    soft_i2c_SCL_reset(i2c);
    soft_i2c_SDA_reset(i2c);
    soft_i2c_us_delay(i2c);
    /*发送结束信号*/
    soft_i2c_SCL_set(i2c);
    soft_i2c_us_delay(i2c);
    soft_i2c_SDA_set(i2c);

    /*发送完成，释放总线*/
    soft_i2c_us_delay(i2c);
}

//等待应答信号到来
//返回值：I2C_ACK，接收应答成功
//        I2C_NACK，接收应答失败
I2C_ACKFlag soft_i2c_wait_ack(I2C_Struct * i2c)
{
    uint16_t temp = 0;
    GPIO_PinState read_bit = I2C_NACK;
    /*释放SDA线*/
    soft_i2c_SCL_reset(i2c);
    soft_i2c_SDA_set(i2c);
    /*设置成输入模式*/
    soft_I2C_SDA_IN(i2c);

    /*准备产生一个时钟脉冲读取ACK*/
    soft_i2c_us_delay(i2c);
    soft_i2c_SCL_set(i2c);
    soft_i2c_us_delay(i2c);

    while(soft_i2c_SCL_input(i2c) == 0)
    {
        if(temp++ > 20000)
            return I2C_NACK;
    }

    read_bit = soft_i2c_SDA_read(i2c);
    soft_i2c_us_delay(i2c);
    soft_i2c_SCL_reset(i2c);
    /*读取ACK信号*/

    if(read_bit == GPIO_PIN_SET)
        return I2C_NACK;
    else
        return I2C_ACK;
}

//被控器产生ACK应答
void soft_i2c_ack(I2C_Struct * i2c)
{
    soft_I2C_SDA_OUT(i2c);

    /*SDA: 低电平， ACK*/
    soft_i2c_SCL_reset(i2c);
    soft_i2c_us_delay(i2c);
    
    soft_i2c_SDA_reset(i2c);
    soft_i2c_us_delay(i2c);

    /*发送ACK信号*/
    soft_i2c_SCL_set(i2c);
    soft_i2c_us_delay(i2c);

    /*继续钳住总线*/
    soft_i2c_SCL_reset(i2c);
}

//被控器不产生ACK应答，将数据线置高电平，释放总线，产生一个停止信号信号来终止数据传输。
void soft_i2c_nack(I2C_Struct * i2c)
{
    soft_I2C_SDA_OUT(i2c);

    /*SDA: 低电平， ACK*/
    soft_i2c_SCL_reset(i2c);
    soft_i2c_us_delay(i2c);
    
    soft_i2c_SDA_set(i2c);
    soft_i2c_us_delay(i2c);

    /*发送ACK信号*/
    soft_i2c_SCL_set(i2c);
    soft_i2c_us_delay(i2c);

    /*继续钳住总线*/
    soft_i2c_SCL_reset(i2c);
}

/*传输一字节数据*/
void soft_i2c_send_byte(I2C_Struct * i2c, uint8_t data)
{
    uint16_t temp = 0;
    soft_I2C_SDA_OUT(i2c);
    
    /*MSB先传*/
    for(int i = 0; i < 8; i++)
    {
        /*拉低时钟线线开始传送*/
        soft_i2c_SCL_reset(i2c);
        soft_i2c_us_delay(i2c);
        
        /*按位传输数据*/
        if(data & (0x80 >> i))
            soft_i2c_SDA_set(i2c);
        else
            soft_i2c_SDA_reset(i2c);

        /*维持一个delay, 拉高SCL, 开始传输*/
        soft_i2c_us_delay(i2c);
        soft_i2c_SCL_set(i2c);
        soft_i2c_us_delay(i2c);

        while(soft_i2c_SCL_input(i2c) == 0)
        {
            if(temp++ > 20000)
                return;
        }
    }

    soft_i2c_SCL_reset(i2c);
}

/*读取一字节数据*/
uint8_t soft_i2c_read_byte(I2C_Struct * i2c)
{
    uint8_t recv_data = 0;
    uint16_t temp = 0;

    /*释放SDA总线*/
    soft_i2c_SDA_set(i2c);
    /*设置SDA为输入*/
    soft_I2C_SDA_IN(i2c);

    /*从机准备数据*/
    soft_i2c_SCL_reset(i2c);
    /*先读入MSB*/
    for(int i = 0; i < 8; i++)
    {
        /*从机准备数据*/
        soft_i2c_SCL_reset(i2c);
        soft_i2c_us_delay(i2c);

        /*拉高时钟准备读取*/
        soft_i2c_SCL_set(i2c);
        soft_i2c_us_delay(i2c);

        /*等待从设备准备好了数据释放时钟线*/
        while(soft_i2c_SCL_input(i2c) == 0)
        {
            if(temp++ > 20000)
                return 0x00;
        }

        recv_data <<= 1;
        if(soft_i2c_SDA_read(i2c) == GPIO_PIN_SET)
            recv_data |= 0x01;

        soft_i2c_SCL_reset(i2c);
    }
    
	return recv_data;
}

/******************************************软件I2C时序函数 完************************************************/


/************************************************************************************************************/

/*****************************************************************************
*  函 数 名：soft_i2c_write_bytes
*  功能描述：软件I2C发送数据
*  输入参数：I2C_Struct * i2c              I2C总线
*            uint8_t Device_Addr    从设备地址
*            uint8_t Register_Addr  寄存器地址
*            void *data             数据指针
             uint16_t data_len      数据长度
*  输出参数：无
*  返 回 值：uint8_t
*  
*  修改历史：
*         1. 日    期：2022年9月19日
*            作    者：赵茂松
*            修改内容：新生成函数
*  
*****************************************************************************/
uint8_t soft_i2c_write_bytes(I2C_Struct * i2c, uint8_t Device_Addr, uint8_t command, uint8_t Register_Addr, void *data, uint16_t data_len)
{
    uint8_t *SendData = (uint8_t *)data;
    /*开始传输*/
    soft_i2c_start(i2c);

    /*传输器件地址, 写模式*/
    soft_i2c_send_byte(i2c, (Device_Addr & 0xFE));

    /*确认ACK, ACK不对直接返回*/
    if(soft_i2c_wait_ack(i2c) != I2C_ACK)
    {
        SOFT_I2C_PRINT("ADDR ACK Error");
        goto STOP;
    }

    /*传输寄存器地址*/
    soft_i2c_send_byte(i2c, command);

    /*确认ACK, ACK不对直接返回*/
    if(soft_i2c_wait_ack(i2c) != I2C_ACK)
    {
        SOFT_I2C_PRINT("Operation Code Error");
        goto STOP;
    }


    /*传输寄存器地址*/
    soft_i2c_send_byte(i2c, Register_Addr);

    /*确认ACK, ACK不对直接返回*/
    if(soft_i2c_wait_ack(i2c) != I2C_ACK)
    {
        SOFT_I2C_PRINT("ADDR ACK Error");
        goto STOP;
    }

    /*循环传输字节数据*/
    for(int i = 0; i < data_len; i++)
    {
        soft_i2c_send_byte(i2c, *SendData);

        if(soft_i2c_wait_ack(i2c) != I2C_ACK)
        {
            SOFT_I2C_PRINT("Send data[%d] ACK Error", i);
            goto STOP;
        }

        SendData++;
    }

    /*发送结束信号*/
    soft_i2c_stop(i2c);
    return SUCCESS;
    
STOP:
    soft_i2c_stop(i2c);
    return ERROR;
}

/*****************************************************************************
*  函 数 名：soft_i2c_read_bytes
*  功能描述：软件I2C读取数据
*  输入参数：I2C_Struct * i2c       I2C总线
*            uint8_t Device_Addr    设备地址
*            uint8_t Register_Addr  寄存器地址
*            void *data             读取数据buff
*            uint16_t data_len      读取数据长度
*  输出参数：无
*  返 回 值：uint8_t
*  
*  修改历史：
*         1. 日    期：2022年9月19日
*            作    者：赵茂松
*            修改内容：新生成函数
*  
*****************************************************************************/
uint8_t soft_i2c_read_bytes(I2C_Struct * i2c, uint8_t Device_Addr, uint8_t command, uint8_t Register_Addr, void *data, uint16_t data_len)
{
    uint8_t *RecvData = (uint8_t *)data;
    /*开始传输*/
    soft_i2c_start(i2c);

    /*传输器件地址, 写模式*/
    soft_i2c_send_byte(i2c, (Device_Addr & 0xFE));

    /*确认ACK*/
    if(soft_i2c_wait_ack(i2c) != I2C_ACK)
    {
        SOFT_I2C_PRINT("SEND ADDR ACK Error");
        goto STOP;
    }

    /*传输指令操作码*/
    soft_i2c_send_byte(i2c, command);

    /*确认ACK, ACK不对直接返回*/
    if(soft_i2c_wait_ack(i2c) != I2C_ACK)
    {
        SOFT_I2C_PRINT("Operation Code Error");
        goto STOP;
    }

    /*传输寄存器地址*/
    soft_i2c_send_byte(i2c, Register_Addr);

    /*确认ACK, ACK不对直接返回*/
    if(soft_i2c_wait_ack(i2c) != I2C_ACK)
    {
        SOFT_I2C_PRINT("Register ACK Error");
        goto STOP;
    }
    
    /*重新开始传输信号*/
    soft_i2c_start(i2c);
    /*传输器件地址, 读模式*/
    soft_i2c_send_byte(i2c, (Device_Addr | 0x01));

    /*确认ACK*/
    if(soft_i2c_wait_ack(i2c) != I2C_ACK)
    {
        SOFT_I2C_PRINT("READ ADDR ACK Error");
        goto STOP;
    }
    
    /*循环读取字节数据*/
    for(int i = 0; i < data_len; i++)
    {
        *RecvData = soft_i2c_read_byte(i2c);
        //SOFT_I2C_PRINT("%02x\r\n", *RecvData);
        /*发送应答信号*/
        if(i == data_len - 1)
            soft_i2c_nack(i2c);
        else
            soft_i2c_ack(i2c);

        RecvData++;
    }
        /*发送结束信号*/
    soft_i2c_stop(i2c);
    return SUCCESS;
    
STOP:
    soft_i2c_stop(i2c);
    return ERROR;

}


void rt_hw_soft_I2C_init(void)
{
    soft_I2C_RCC_Configuration();

}



