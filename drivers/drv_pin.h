/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-07     18197       the first version
 */
#ifndef DRIVERS_DRV_PIN_H_
#define DRIVERS_DRV_PIN_H_
#include <rtthread.h>
#include <stm32f1xx_hal.h>

/* STM32 GPIO driver */
struct pin_index
{
    int index;
    GPIO_TypeDef *gpio;
    uint32_t pin;
};

struct pin_irq_map
{
    rt_uint16_t pinbit;
    IRQn_Type irqno;
};

struct rt_pin_irq_hdr
{
    rt_int16_t        pin;
    rt_uint16_t       mode;
    void (*hdr)(void *args);
    void             *args;
};

const struct pin_index *get_pin(uint8_t pin);
uint8_t get_index_by_name(const char* pin_name);
const struct pin_index *get_pin_from_name(const char* pin_name);
void gpio_init_input(const char *name);
void gpio_init_output(const char *name);
void gpio_init_output_od(const char *name);
void gpio_init_exti(const char *name, uint32_t mode);
void gpio_init_exti_falling(const char *name, uint32_t mode);
void gpio_init_analog(const char *name);
void gpio_init_af_in(const char *name);

GPIO_PinState gpio_read_input(const char *name);
GPIO_PinState gpio_read_output(const char *name);
void gpio_write_output_triggle(const char *name);
void gpio_write_output(const char *name, GPIO_PinState PinState);
#endif /* DRIVERS_DRV_PIN_H_ */
