#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

/* Blue Pill 板载 LED: PC13，低电平点亮 */
#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

void Error_Handler(void);

#endif /* MAIN_H */