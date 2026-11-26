/**
 * demo-20-sdcard：SPI1 模式 microSD 卡
 *
 * PA4 CS / PA5 SCK / PA6 MISO / PA7 MOSI，SPI Mode 0。
 * 流程：74 个时钟 -> CMD0 -> CMD8 -> ACMD41 -> CMD58 -> CMD9/CMD10
 *       -> CMD17 读扇区 -> CMD24 写回同一扇区 -> CMD17 校验。
 * Wokwi 卡片内容来自 sdcard/ 目录（或 --sdcard 指定的镜像）。
 */
#include "main.h"

#include <stdio.h>

static SPI_HandleTypeDef hspi1;
static UART_HandleTypeDef huart1;

static uint8_t g_sdhc = 0;
static uint32_t g_sector_count = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void SPI1_Init(void);
static void spi_set_speed(uint32_t prescaler);
static uint8_t spi_tx(uint8_t byte);
static uint8_t sd_cmd(uint8_t cmd, uint32_t arg, uint8_t crc);
static uint8_t sd_cmd_cs(uint8_t cmd, uint32_t arg, uint8_t crc);
static uint8_t sd_wait_token(uint8_t token, uint32_t timeout);
static uint8_t sd_init(void);
static uint8_t sd_read_csd(uint8_t *csd);
static uint8_t sd_read_cid(uint8_t *cid);
static uint8_t sd_read_block(uint32_t sector, uint8_t *buf);
static uint8_t sd_write_block(uint32_t sector, const uint8_t *buf);
static uint32_t csd_capacity_kb(const uint8_t *csd);
static void print_hex(const char *tag, const uint8_t *data, uint32_t len);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    SPI1_Init();

    printf("\r\n[demo-20] microSD over SPI1 (PA4-CS, PA5-SCK, PA6-MISO, PA7-MOSI)\r\n");

    uint8_t csd[16];
    uint8_t cid[16];
    uint8_t sector[512];
    uint8_t verify[512];

    for (;;)
    {
        uint8_t err = sd_init();
        if (err != 0)
        {
            printf("[demo-20] init failed, code=%u; retry in 1 s\r\n", (unsigned)err);
            HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
            HAL_Delay(1000);
            continue;
        }

        printf("[demo-20] card type=%s\r\n", g_sdhc ? "SDHC/SDXC (block addr)" : "SDSC (byte addr)");
        printf("[demo-20] sector count=%lu\r\n", (unsigned long)g_sector_count);

        if (sd_read_csd(csd) == 0)
        {
            print_hex("CSD", csd, 16);
            printf("[demo-20] capacity=%lu KB\r\n", (unsigned long)csd_capacity_kb(csd));
        }
        else
        {
            printf("[demo-20] CMD9 CSD read failed\r\n");
        }

        if (sd_read_cid(cid) == 0)
        {
            print_hex("CID", cid, 16);
        }

        if (sd_read_block(0, sector) == 0)
        {
            printf("[demo-20] read sector 0 OK, first bytes: %02X %02X %02X %02X\r\n",
                   sector[0], sector[1], sector[2], sector[3]);

            if (sd_write_block(0, sector) == 0)
            {
                printf("[demo-20] write sector 0 OK\r\n");
            }
            else
            {
                printf("[demo-20] write sector 0 FAILED\r\n");
            }

            if (sd_read_block(0, verify) == 0)
            {
                uint32_t i;
                for (i = 0; i < 512U; i++)
                {
                    if (sector[i] != verify[i])
                    {
                        break;
                    }
                }
                if (i == 512U)
                {
                    printf("[demo-20] read/write verify OK (512 bytes)\r\n");
                }
                else
                {
                    printf("[demo-20] verify FAILED at byte %lu\r\n", (unsigned long)i);
                }
            }
        }
        else
        {
            printf("[demo-20] read sector 0 FAILED\r\n");
        }

        HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_RESET);
        HAL_Delay(5000);
        HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET);
    }
}

/* ---------------- SD SPI 协议 ---------------- */

static uint8_t spi_tx(uint8_t byte)
{
    uint8_t rx = 0xFF;
    HAL_SPI_TransmitReceive(&hspi1, &byte, &rx, 1, 100);
    return rx;
}

static uint8_t sd_cmd(uint8_t cmd, uint32_t arg, uint8_t crc)
{
    uint8_t buf[6];
    buf[0] = (uint8_t)(0x40U | cmd);
    buf[1] = (uint8_t)(arg >> 24);
    buf[2] = (uint8_t)(arg >> 16);
    buf[3] = (uint8_t)(arg >> 8);
    buf[4] = (uint8_t)(arg);
    buf[5] = crc;

    spi_tx(0xFF); /* 命令前至少 8 个时钟 */
    for (uint32_t i = 0; i < 6U; i++)
    {
        spi_tx(buf[i]);
    }

    uint8_t r = 0xFF;
    for (uint32_t i = 0; i < 16U; i++)
    {
        r = spi_tx(0xFF);
        if ((r & 0x80U) == 0U)
        {
            break;
        }
    }
    return r;
}

static uint8_t sd_cmd_cs(uint8_t cmd, uint32_t arg, uint8_t crc)
{
    SD_CS_LOW();
    uint8_t r = sd_cmd(cmd, arg, crc);
    SD_CS_HIGH();
    spi_tx(0xFF);
    return r;
}

static uint8_t sd_wait_token(uint8_t token, uint32_t timeout)
{
    for (uint32_t i = 0; i < timeout; i++)
    {
        uint8_t r = spi_tx(0xFF);
        if (r == token)
        {
            return 0;
        }
        if (r != 0xFF)
        {
            return 1;
        }
    }
    return 1;
}

static uint8_t sd_init(void)
{
    g_sdhc = 0;

    SD_CS_HIGH();
    for (uint32_t i = 0; i < 10U; i++)
    {
        spi_tx(0xFF); /* 74+ 个初始化时钟 */
    }

    /* CMD0：进入 SPI 模式，期望 0x01 */
    uint8_t r = sd_cmd_cs(0, 0, 0x95);
    if (r != 0x01U)
    {
        return 1;
    }

    /* CMD8：电压检查，R7 回显 0x1AA */
    SD_CS_LOW();
    r = sd_cmd(8, 0x1AA, 0x87);
    if (r == 0x01U)
    {
        uint8_t r7[4];
        for (uint32_t i = 0; i < 4U; i++)
        {
            r7[i] = spi_tx(0xFF);
        }
        if (r7[2] != 0x01U || r7[3] != 0xAAU)
        {
            SD_CS_HIGH();
            return 2;
        }
    }
    SD_CS_HIGH();
    spi_tx(0xFF);

    /* ACMD41：等待卡初始化完成 */
    r = 0xFF;
    for (uint32_t i = 0; i < 2000U; i++)
    {
        sd_cmd_cs(55, 0, 0x01);
        r = sd_cmd_cs(41, 0x40000000UL, 0x01);
        if (r == 0x00U)
        {
            break;
        }
        HAL_Delay(1);
    }
    if (r != 0x00U)
    {
        return 3;
    }

    /* CMD58：读 OCR，判断 CCS（SDHC 用块地址） */
    SD_CS_LOW();
    r = sd_cmd(58, 0, 0x01);
    if (r == 0x00U)
    {
        uint8_t ocr[4];
        for (uint32_t i = 0; i < 4U; i++)
        {
            ocr[i] = spi_tx(0xFF);
        }
        g_sdhc = (ocr[0] & 0x40U) ? 1U : 0U;
    }
    SD_CS_HIGH();
    spi_tx(0xFF);

    /* 初始化完成，提速到 2 MHz（8 MHz / 4） */
    spi_set_speed(SPI_BAUDRATEPRESCALER_4);

    /* CMD9 读 CSD，顺便推算容量 */
    uint8_t csd[16];
    if (sd_read_csd(csd) == 0)
    {
        g_sector_count = csd_capacity_kb(csd) * 2U;
    }

    return 0;
}

static uint8_t sd_read_csd(uint8_t *csd)
{
    SD_CS_LOW();
    uint8_t r = sd_cmd(9, 0, 0x01);
    if (r == 0x00U && sd_wait_token(0xFE, 100000U) == 0)
    {
        for (uint32_t i = 0; i < 16U; i++)
        {
            csd[i] = spi_tx(0xFF);
        }
        spi_tx(0xFF);
        spi_tx(0xFF);
    }
    else
    {
        SD_CS_HIGH();
        return 1;
    }
    SD_CS_HIGH();
    spi_tx(0xFF);
    return 0;
}

static uint8_t sd_read_cid(uint8_t *cid)
{
    SD_CS_LOW();
    uint8_t r = sd_cmd(10, 0, 0x01);
    if (r == 0x00U && sd_wait_token(0xFE, 100000U) == 0)
    {
        for (uint32_t i = 0; i < 16U; i++)
        {
            cid[i] = spi_tx(0xFF);
        }
        spi_tx(0xFF);
        spi_tx(0xFF);
    }
    else
    {
        SD_CS_HIGH();
        return 1;
    }
    SD_CS_HIGH();
    spi_tx(0xFF);
    return 0;
}

static uint8_t sd_read_block(uint32_t sector, uint8_t *buf)
{
    uint32_t arg = g_sdhc ? sector : (sector * 512U);

    SD_CS_LOW();
    uint8_t r = sd_cmd(17, arg, 0x01);
    if (r != 0x00U)
    {
        SD_CS_HIGH();
        return 1;
    }
    if (sd_wait_token(0xFE, 200000U) != 0)
    {
        SD_CS_HIGH();
        return 2;
    }
    for (uint32_t i = 0; i < 512U; i++)
    {
        buf[i] = spi_tx(0xFF);
    }
    spi_tx(0xFF);
    spi_tx(0xFF);
    SD_CS_HIGH();
    spi_tx(0xFF);
    return 0;
}

static uint8_t sd_write_block(uint32_t sector, const uint8_t *buf)
{
    uint32_t arg = g_sdhc ? sector : (sector * 512U);

    SD_CS_LOW();
    uint8_t r = sd_cmd(24, arg, 0x01);
    if (r != 0x00U)
    {
        SD_CS_HIGH();
        return 1;
    }

    spi_tx(0xFF);
    spi_tx(0xFE); /* 数据起始 token */
    for (uint32_t i = 0; i < 512U; i++)
    {
        spi_tx(buf[i]);
    }
    spi_tx(0xFF);
    spi_tx(0xFF); /* 2 字节 CRC，SPI 模式卡通常忽略 */

    uint8_t resp = spi_tx(0xFF);
    if ((resp & 0x1FU) != 0x05U)
    {
        SD_CS_HIGH();
        return 2;
    }

    /* 等待写完成（DO 从 0 变 1） */
    for (uint32_t i = 0; i < 200000U; i++)
    {
        if (spi_tx(0xFF) != 0x00U)
        {
            SD_CS_HIGH();
            spi_tx(0xFF);
            return 0;
        }
    }
    SD_CS_HIGH();
    return 3;
}

static uint32_t csd_capacity_kb(const uint8_t *csd)
{
    uint8_t version = (uint8_t)(csd[0] >> 6);
    if (version == 1U)
    {
        uint32_t c_size = ((uint32_t)(csd[7] & 0x3FU) << 16) |
                          ((uint32_t)csd[8] << 8) | csd[9];
        return (c_size + 1U) * 512U; /* KB */
    }
    else
    {
        uint32_t c_size = ((uint32_t)(csd[6] & 0x03U) << 10) |
                          ((uint32_t)csd[7] << 2) | (csd[8] >> 6);
        uint32_t c_size_mult = ((uint32_t)(csd[9] & 0x03U) << 1) | (csd[10] >> 7);
        uint32_t read_bl_len = csd[5] & 0x0FU;
        uint32_t blocks = (c_size + 1U) * (1UL << (c_size_mult + 2U));
        return (blocks * (1UL << read_bl_len)) / 1024U;
    }
}

static void print_hex(const char *tag, const uint8_t *data, uint32_t len)
{
    printf("[demo-20] %s:", tag);
    for (uint32_t i = 0; i < len; i++)
    {
        printf(" %02X", data[i]);
    }
    printf("\r\n");
}

/* ---------------- 底层外设 ---------------- */

static void SPI1_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_SPI1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = SD_CS_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(SD_GPIO_PORT, &gpio);
    SD_CS_HIGH();

    gpio.Pin   = SD_SCK_PIN | SD_MOSI_PIN;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(SD_GPIO_PORT, &gpio);

    gpio.Pin  = SD_MISO_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(SD_GPIO_PORT, &gpio);

    hspi1.Instance               = SPI1;
    hspi1.Init.Mode              = SPI_MODE_MASTER;
    hspi1.Init.Direction         = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize          = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity       = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase          = SPI_PHASE_1EDGE;
    hspi1.Init.NSS               = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_256;
    hspi1.Init.FirstBit          = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode            = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial     = 7;
    if (HAL_SPI_Init(&hspi1) != HAL_OK)
    {
        Error_Handler();
    }
    __HAL_SPI_ENABLE(&hspi1);
}

static void spi_set_speed(uint32_t prescaler)
{
    __HAL_SPI_DISABLE(&hspi1);
    hspi1.Init.BaudRatePrescaler = prescaler;
    if (HAL_SPI_Init(&hspi1) != HAL_OK)
    {
        Error_Handler();
    }
    __HAL_SPI_ENABLE(&hspi1);
}

static void GPIO_Init(void)
{
    LED_GPIO_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = LED_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET);
}

static void USART1_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_9;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin  = GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart1.Instance          = USART1;
    huart1.Init.BaudRate     = 115200;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK)
    {
        Error_Handler();
    }
}

int _write(int file, char *ptr, int len)
{
    (void)file;
    HAL_UART_Transmit(&huart1, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY);
    return len;
}

static void SystemClock_Config(void)
{
    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI) {}

    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    SystemCoreClock = 8000000;
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}
