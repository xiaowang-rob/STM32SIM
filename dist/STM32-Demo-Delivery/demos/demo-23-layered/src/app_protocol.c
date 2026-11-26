#include "app_protocol.h"

#include "bsp_uart.h"
#include "stm32f1xx_hal.h"

#include <stdio.h>

static uint32_t s_seq = 0;
static uint32_t s_frames = 0;
static uint32_t s_last_tx = 0;
static uint32_t s_last_print = 0;
static uint16_t s_last_crc = 0;

static uint16_t crc16_modbus(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++)
        {
            crc = (crc & 1U) ? (uint16_t)((crc >> 1) ^ 0xA001U) : (uint16_t)(crc >> 1);
        }
    }
    return crc;
}

void app_protocol_init(void)
{
    s_seq = 0;
    s_frames = 0;
    s_last_tx = HAL_GetTick();
    s_last_print = s_last_tx;
}

void app_protocol_poll(void)
{
    uint32_t now = HAL_GetTick();

    if ((uint32_t)(now - s_last_tx) >= (1000U / APP_PROTOCOL_RATE_HZ))
    {
        s_last_tx = now;

        uint8_t frame[10];
        frame[0] = 0xAA;
        frame[1] = 0x55;
        frame[2] = 4;
        frame[3] = 0x10;
        frame[4] = (uint8_t)(s_seq);
        frame[5] = (uint8_t)(s_seq >> 8);
        frame[6] = (uint8_t)(s_seq >> 16);
        frame[7] = (uint8_t)(s_seq >> 24);
        uint16_t crc = crc16_modbus(&frame[2], 6);
        frame[8] = (uint8_t)(crc & 0xFFU);
        frame[9] = (uint8_t)(crc >> 8);

#ifdef RAW_FRAMES
        /* 可选：输出原始二进制帧（用 demo-18 的 Python 解析器查看） */
        bsp_uart_write(frame, sizeof(frame));
#endif
        s_last_crc = crc;
        s_seq++;
        s_frames++;
    }

    if ((uint32_t)(now - s_last_print) >= 1000U)
    {
        s_last_print = now;
        printf("[demo-23] proto 50 Hz: frames=%lu seq=%lu crc=0x%04X\r\n",
               (unsigned long)s_frames, (unsigned long)s_seq,
               (unsigned)s_last_crc);
    }
}
