#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* 未映射地址：访问会触发 BusFault -> HardFault（0x20000000 是合法 SRAM！） */
#define FAULT_ADDR           0x30000000UL

void Error_Handler(void);

#endif /* MAIN_H */
