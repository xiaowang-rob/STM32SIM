#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* TIM2 低优先级 ISR 观测脚 */
#define LOW_ISR_PIN          GPIO_PIN_2
#define LOW_ISR_PORT         GPIOA

/* TIM3 高优先级 ISR 观测脚 */
#define HIGH_ISR_PIN         GPIO_PIN_3
#define HIGH_ISR_PORT        GPIOA

void Error_Handler(void);

#endif /* MAIN_H */
