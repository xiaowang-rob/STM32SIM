#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* USART1：PA9 TX / PA10 RX，回环用于产生 100 帧/秒的接收流 */
#define LOOP_TX_PIN          GPIO_PIN_9
#define LOOP_RX_PIN          GPIO_PIN_10

/* USART2：PA2 TX，调试串口 -> Wokwi 串口监视器 */
#define DBG_TX_PIN           GPIO_PIN_2

#define FRAME_PAYLOAD_LEN    4U
#define FRAME_TOTAL_LEN      10U
#define TX_FRAMES            6000U   /* 100 帧/秒 × 60 秒 */

void Error_Handler(void);

#endif /* MAIN_H */
