#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* WWDG：PCLK1 = 8 MHz，Prescaler 8 -> 244.14 Hz，1 tick ≈ 4.096 ms
 * Counter=0x7F，Window=0x5F：约 131 ms 后进入窗口，262 ms 超时。 */
#define WWDG_PRESCALER_VAL   WWDG_PRESCALER_8
#define WWDG_WINDOW_VAL      0x5FU
#define WWDG_COUNTER_VAL     0x7FU
#define WDG_FEED_PERIOD_MS   150U

void Error_Handler(void);

#endif /* MAIN_H */
