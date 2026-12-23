#include "drv8323.h"

#include "board.h"
#include "gpio.h"
#include "system.h"

#define READ         0x8000U
#define DATA_MASK    0x07FFU
#define NO_REPLY     0xFFFFU

/* Endereço e valor de cada registrador de configuração (datasheet, seção 8.6.2) */
static const struct {
    uint8_t address;
    uint16_t value;
} config[] = {
    {0x02U, 0x0000U}, /* seis entradas de PWM; falhas de gate e de bomba de carga ativas */
    {0x03U, 0x0322U}, /* superior: 60 mA e 120 mA */
    {0x04U, 0x0522U}, /* inferior: 60 mA e 120 mA; corrente de pico por 1 us */
    {0x05U, 0x0113U}, /* falha travada, 100 ns de tempo morto, 4 us de filtro, VDS de 0,26 V */
    {0x06U, 0x0240U}, /* VREF/2, 10 V/V, limite de 0,25 V no shunt */
};
#define CONFIG_COUNT (sizeof config / sizeof config[0])

void drv_init(void)
{
    RCC->APB1ENR1 |= RCC_APB1ENR1_SPI3EN;
    (void)RCC->APB1ENR1;
    SPI3->CR2 = SPI_CR2_DS_16BIT;
    /* Modo 1, 170 MHz / 64 = 2,7 MHz */
    SPI3->CR1 = SPI_CR1_CPHA | SPI_CR1_MSTR | (5UL << SPI_CR1_BR_Pos) | SPI_CR1_SSI | SPI_CR1_SSM | SPI_CR1_SPE;
    gpio_alternate(GPIOB, DRV_SCK_PIN, DRV_AF);
    gpio_pull(GPIOB, DRV_MISO_PIN, GPIO_PULL_UP);
    gpio_alternate(GPIOB, DRV_MISO_PIN, DRV_AF);
    gpio_alternate(GPIOB, DRV_MOSI_PIN, DRV_AF);
}

static uint16_t transfer(uint16_t word)
{
    const uint32_t start = system_cycles();
    gpio_write(DRV_CS_PORT, DRV_CS_PIN, 0U);
    system_wait_cycles(start, 40U);
    SPI3->DR = word;
    const bool ok = system_wait_bits(&SPI3->SR, SPI_SR_RXNE, SPI_SR_RXNE);
    const uint16_t reply = ok ? (uint16_t)SPI3->DR : NO_REPLY;
    system_wait_cycles(system_cycles(), 40U);
    gpio_write(DRV_CS_PORT, DRV_CS_PIN, 1U);
    system_wait_cycles(system_cycles(), 100U); /* mínimo de 400 ns entre quadros */
    return reply;
}

static uint16_t read_register(uint32_t address)
{
    return transfer((uint16_t)(READ | (address << 11))) & DATA_MASK;
}

bool drv_setup(void)
{
    gpio_write(DRV_EN_PORT, DRV_EN_PIN, 0U);
    system_delay_ms(1U);
    gpio_write(DRV_EN_PORT, DRV_EN_PIN, 1U);
    system_delay_ms(2U);

    for (uint32_t i = 0U; i < CONFIG_COUNT; i++) {
        (void)transfer((uint16_t)(((uint32_t)config[i].address << 11) | config[i].value));
    }
    for (uint32_t i = 0U; i < CONFIG_COUNT; i++) {
        if (read_register(config[i].address) != config[i].value) {
            return false;
        }
    }
    return true;
}

void drv_calibrate(bool on)
{
    gpio_write(DRV_CAL_PORT, DRV_CAL_PIN, on ? 1U : 0U);
}

uint32_t drv_read_faults(void)
{
    return ((uint32_t)read_register(0U) << 16) | read_register(1U);
}
