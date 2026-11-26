#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* 外部 LED / ISR 观测脚：PA2，高电平点亮 */
#define EXT_LED_PIN          GPIO_PIN_2
#define EXT_LED_PORT         GPIOA

/* EXTI 按键：PA3 -> GND，内部上拉，下降沿触发 */
#define BTN_PIN              GPIO_PIN_3
#define BTN_PORT             GPIOA

void Error_Handler(void);

#endif /* MAIN_H */
