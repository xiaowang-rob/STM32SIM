#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

#define FAULT_LED_PIN        GPIO_PIN_2
#define FAULT_LED_PORT       GPIOA
#define FAULT_IRQ_PIN        GPIO_PIN_3
#define FAULT_IRQ_PORT       GPIOA

void Error_Handler(void);

#endif /* MAIN_H */
