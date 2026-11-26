#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>

/* USART1：PA9 TX / PA10 RX，115200 8N1 */
void bsp_uart_init(void);
void bsp_uart_write(const uint8_t *data, uint16_t len);

#endif /* BSP_UART_H */
