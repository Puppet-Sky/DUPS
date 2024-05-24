/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-17     18197       the first version
 */
#include "ads7142.h"
#include "rtthread.h"
#include "soft_iic.h"

#include "stm32f1xx_hal.h"

#define DBG_TAG "ADS7142"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

uint8_t I2C1_Read_Byte(i2c_struct_t port, uint8_t device_addr, uint8_t reg_addr, void *data, uint8_t data_length)
{
    uint8_t res = ERROR;
    res = soft_i2c_read_bytes(port, device_addr, SINGLE_REG_READ, reg_addr, data, data_length);
    return res;
}


uint8_t I2C1_Write_Byte(i2c_struct_t port, uint8_t device_addr, uint8_t reg_addr, uint8_t data)
{
    uint8_t res = ERROR;

    res = soft_i2c_write_bytes(port, device_addr, SINGLE_REG_WRITE, reg_addr, &data, 1);

    return res;
}

/**
  * @brief  ads7142 register read
  * @param  reg_addr ->the register address
  *         buf      ->data store address
  *         length   ->read length
  * @retval 1 or 0
  */
uint8_t ads7142_register_single_read(i2c_struct_t port, uint8_t reg_addr, uint8_t *buf, uint8_t length)
{
    uint8_t res = 0;

    res = I2C1_Read_Byte(port, ADS7142_I2C_ADDRESS, reg_addr, buf, length);
    if(res == ERROR)
    {
        //LOG_D("reg_addr(%02x) ads7142 read error\r\n",reg_addr);
    }
    return res;
}


/**
  * @brief  ads7142 register write
  * @param  reg_addr ->the register address
  *         data     ->write data
  * @retval 1 or 0
  */
uint8_t ads7142_register_single_write(i2c_struct_t port, uint8_t reg_addr, uint8_t data)
{
    uint8_t res = ERROR;

    res = I2C1_Write_Byte(port,ADS7142_I2C_ADDRESS,reg_addr, data);
    if(res == ERROR)
    {
        //LOG_D("reg_addr(%02x) ads7142 write error\r\n",reg_addr);
    }

    return res;
}


int ADS7142Calibrate(i2c_struct_t port )
{
    uint8_t res = 0;

    //This function aborts the present conversion sequence and triggers offset calibration
    //此功能中止当前转换序列并触发偏移校准
    //Abort the present sequence终止当前序列 写1f
    res |= ads7142_register_single_write(port, ADS7142_REG_ABORT_SEQUENCE, ADS7142_VAL_ABORT_SEQUENCE);

    //Perform Offset Calibration执行偏移校准 写15
    res |= ads7142_register_single_write(port, ADS7142_REG_OFFSET_CAL, ADS7142_VAL_TRIG_OFFCAL);

    //Return no errors
    return res;
}



int ads7142_init(i2c_struct_t port)
{
    uint8_t data = 0;
    uint8_t res = 0;
    //Calibrate the offset out of ADS7142
    res |= ADS7142Calibrate(port);

    //Let's put the ADS7142 into High Precision Mode with both channels enabled in Single-Ended Configuration
    //Select the channel input configuration  写0x24
    res |= ads7142_register_single_write(port, ADS7142_REG_CHANNEL_INPUT_CFG, ADS7142_VAL_CHANNEL_INPUT_CFG_2_CHANNEL_SINGLE_ENDED);
    //Select the operation mode of the device 读0x24
    res |= ads7142_register_single_read(port, ADS7142_REG_CHANNEL_INPUT_CFG, &data,1);
    LOG_D("set 0x24 = %02x\r\n", data);

    if(data != ADS7142_VAL_CHANNEL_INPUT_CFG_2_CHANNEL_SINGLE_ENDED)
        return ERROR;

    //Select the operation mode of the device 写0x1C
    res |= ads7142_register_single_write(port, ADS7142_REG_OPMODE_SEL, ADS7142_VAL_OPMODE_SEL_HIGH_PRECISION_MODE);
    //Confirm the operation mode selection 读0x1C
    res |= ads7142_register_single_read(port, ADS7142_REG_OPMODE_SEL, &data,1);
    LOG_D("set 0x1C = %02x\r\n", data);

    if(data != ADS7142_VAL_OPMODE_SEL_HIGH_PRECISION_MODE)
        return ERROR;

    //ads7142_register_read(ADS7142_REG_OPMODE_I2CMODE_STATUS, &tmp, 1);

    //Auto Sequence both channels 0 and 1 写0x20
    res |= ads7142_register_single_write(port, ADS7142_REG_AUTO_SEQ_CHEN, ADS7142_VAL_AUTO_SEQ_CHENAUTO_SEQ_CH0_CH1);          //ADS7142_VAL_AUTO_SEQ_CHENAUTO_SEQ_CH1);//
    //Confirm Auto Sequencing is enabled 读0x20
    res |= ads7142_register_single_read(port,ADS7142_REG_AUTO_SEQ_CHEN, &data,1);
    LOG_D("set 0x20 = %02x\r\n", data);

    if(data != ADS7142_VAL_AUTO_SEQ_CHENAUTO_SEQ_CH0_CH1)
        return ERROR;

    //Select the Low Power Oscillator or high speed oscillator
    res |= ads7142_register_single_write(port, ADS7142_REG_OSC_SEL, ADS7142_VAL_OSC_SEL_HSZ_HSO);
    //Confirm the oscillator selection
    res |= ads7142_register_single_read(port, ADS7142_REG_OSC_SEL, &data,1);
    LOG_D("set 0x18 = %02x\r\n", data);

    if(data != ADS7142_VAL_OSC_SEL_HSZ_HSO)
        return ERROR;

    //Set the minimum nCLK value for one conversion to maximize sampling speed
    res |= ads7142_register_single_write(port, ADS7142_REG_nCLK_SEL, 21);

    //Confirm the nCLK selection
    res |= ads7142_register_single_read(port, ADS7142_REG_nCLK_SEL, &data,1);
    LOG_D("set 0x19 = %02x\r\n", data);

    if(data != 21)
        return ERROR;

    //Enable the accumulator 0x30
    res |= ads7142_register_single_write(port, ADS7142_REG_ACC_EN, ADS7142_VAL_ACC_EN);

    //Set SEQ_START Bit to start the sampling sequence 0x1E
    res |= ads7142_register_single_write(port, ADS7142_REG_START_SEQUENCE, ADS7142_VAL_START_SEQUENCE);

    return res;
}





uint8_t ads7142_sample(i2c_struct_t port, uint16_t *Voltage, uint16_t *Current)
{
    uint8_t accch0MSB, accch0LSB, accch1MSB, accch1LSB, ACC_Count;
    uint16_t ch0_convert, ch1_convert;
    rt_err_t error = 0;

    //Begin High Precision Mode Scanning Ch0 and Ch1 continuously

//    while (BUSY_read);  // Low -> ready

    //Read the MSB of Ch0 Accumulated Data after 16 accumulations are complete
    error |= ads7142_register_single_read(port, ADS7142_REG_ACC_CH0_MSB, &accch0MSB,sizeof(accch0MSB));
    //Read the LSB of Ch0 Accumulated Data after 16 accumulations are complete
    error |= ads7142_register_single_read(port, ADS7142_REG_ACC_CH0_LSB, &accch0LSB,sizeof(accch0LSB));
    //Read the MSB of Ch1 Accumulated Data after 16 accumulations are complete
    error |= ads7142_register_single_read(port, ADS7142_REG_ACC_CH1_MSB, &accch1MSB,sizeof(accch1MSB));
    //Read the LSB of Ch1 Accumulated Data after 16 accumulations are complete
    error |= ads7142_register_single_read(port, ADS7142_REG_ACC_CH1_LSB, &accch1LSB,sizeof(accch1LSB));
    //Read the Number of accumulation completed till last finished conversion.
    error |= ads7142_register_single_read(port, ADS7142_REG_ACCUMULATOR_STATUS, &ACC_Count,sizeof(ACC_Count));
    //Set the SEQ_START Bit again
    error |= ads7142_register_single_write(port, ADS7142_REG_START_SEQUENCE, ADS7142_VAL_START_SEQUENCE);
    ch0_convert = (uint16_t)(accch0MSB << 8) | accch0LSB;   //高8位左移8位后 或 低8位，合并为16位表示的数
    ch1_convert = (uint16_t)(accch1MSB << 8) | accch1LSB;
    LOG_D("ads_ch0_convert = %d  ads_ch1_convert = %d",ch0_convert,ch1_convert);
    LOG_D("ACC COUNT = %d", ACC_Count);

    if(ACC_Count == 0)
        return ERROR;

    ch0_convert = Voltage_calculate(ch0_convert, ACC_Count);
    ch1_convert = Current_calculate(ch1_convert, ACC_Count);
    LOG_D("Voltage = %dmV  Current = %dmA",ch0_convert,ch1_convert);

    if(error == ERROR)
        return ERROR;


    *Voltage = ch0_convert;
    *Current = ch1_convert;

    return SUCCESS;


    //LOG_D("ads_port%d_Voltage = %u mV\r\n",port, Voltage_calculate(ch0_convert, ACC_Count));
    //LOG_D("ads_Voltage1 = %d mV\r\n",Voltage_calculate1(ch0_convert));

    //LOG_D("ads_port%d_Current = %d mA\r\n",port,Current_calculate(ch1_convert, ACC_Count));

}

uint16_t Voltage_calculate(uint16_t data, uint8_t count)
{
    uint16_t V;
    float Vx;

    Vx = data/count*3300/4096;
    V = (uint16_t)(Vx*21);

    return V;
}


uint16_t Current_calculate(uint16_t data,uint8_t count)
{
    uint16_t I;
    float Ix;

    Ix = data/count*3300/4096;
    I = (uint16_t)(Ix/0.2);

    return I;
}


