#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* 计数观测脚：ISR 翻转 PA2 */
#define ISR_PIN              GPIO_PIN_2
#define ISR_PORT             GPIOA

#define RACE_SECONDS         10U

void Error_Handler(void);

#endif /* MAIN_H */
