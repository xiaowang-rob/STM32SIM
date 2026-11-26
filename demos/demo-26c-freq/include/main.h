#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* TIM2_CH1 输入捕获：PA0 */
#define FREQ_IN_PIN          GPIO_PIN_0
#define FREQ_IN_PORT         GPIOA

#define TIMER_TICK_HZ        1000000U   /* PSC=7 -> 1 MHz */
#define CAP_QUEUE_LEN        16U

void Error_Handler(void);

#endif /* MAIN_H */
