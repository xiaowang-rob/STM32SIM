#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* 主循环拉高 / ISR 第一行拉低，便于逻辑分析仪观察 */
#define PROBE_PIN            GPIO_PIN_1
#define PROBE_PORT           GPIOA
#define ISR_TOGGLE_PIN       GPIO_PIN_2
#define ISR_TOGGLE_PORT      GPIOA

#define MEASURE_ROUNDS       100U
#define CPU_HZ               8000000UL

void Error_Handler(void);

#endif /* MAIN_H */
