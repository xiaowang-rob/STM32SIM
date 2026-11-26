#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* ADC1_IN0：PA0 接电位器滑动端 */
#define ADC_PIN              GPIO_PIN_0
#define ADC_PORT             GPIOA
#define ADC_CHANNEL          ADC_CHANNEL_0

/* 采样节拍：TIM2 1 kHz */
#define SAMPLE_RATE_HZ       1000U

void Error_Handler(void);

#endif /* MAIN_H */
