#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

/* 板载 LED：PC13，低电平点亮 */
#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* 外部 LED：PA2 -> 220Ω -> LED -> GND，高电平点亮 */
#define EXT_LED_PIN          GPIO_PIN_2
#define EXT_LED_PORT         GPIOA

/* 按键：PA1 -> GND，内部上拉，按下为低 */
#define BTN_PIN              GPIO_PIN_1
#define BTN_PORT             GPIOA

void Error_Handler(void);

#endif /* MAIN_H */
