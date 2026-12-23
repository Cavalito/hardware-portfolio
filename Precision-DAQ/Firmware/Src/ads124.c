#include "ads124.h"

#include "board.h"
#include "gpio.h"
#include "system.h"

#define CMD_RESET 0x06U
#define CMD_START 0x08U
#define CMD_RDATA 0x12U
#define CMD_RREG  0x20U
#define CMD_WREG  0x40U

#define REG_ID     0U
#define REG_STATUS 1U
#define ID_MASK    0x07U
#define ID_ADS124S08 0U
#define STATUS_NOT_READY 0x40U

static bool bus_ok;

static uint8_t transfer(uint8_t out)
{
    /* Acesso de 8 bits: o de 32 colocaria dois bytes na fila. */
    volatile uint8_t *const data = (volatile uint8_t *)&SPI1->DR;
    *data = out;
    if (!system_wait(&SPI1->SR, SPI_SR_RXNE, SPI_SR_RXNE)) {
        bus_ok = false;
        return 0U;
    }
    return *data;
}

static void begin(void)
{
    bus_ok = true;
    gpio_write(ADC_PORT, ADC_CS_PIN, 0U);
}

static bool end(void)
{
    gpio_write(ADC_PORT, ADC_CS_PIN, 1U);
    return bus_ok;
}

void ads124_init(void)
{
    gpio_write(ADC_PORT, ADC_CS_PIN, 1U);
    gpio_mode(ADC_PORT, ADC_CS_PIN, GPIO_OUTPUT);
    gpio_alternate(ADC_PORT, ADC_SCK_PIN, ADC_AF);
    gpio_alternate(ADC_PORT, ADC_MISO_PIN, ADC_AF);
    gpio_alternate(ADC_PORT, ADC_MOSI_PIN, ADC_AF);

    RCC->APBENR2 |= RCC_APBENR2_SPI1EN;
    (void)RCC->APBENR2;
    /* Modo 1 (CPOL = 0, CPHA = 1), 16 MHz / 8 = 2 MHz; o conversor aceita 10 MHz. */
    SPI1->CR2 = (7U << SPI_CR2_DS_Pos) | SPI_CR2_FRXTH;
    SPI1->CR1 = SPI_CR1_CPHA | SPI_CR1_MSTR | SPI_CR1_BR_1 | SPI_CR1_SSM | SPI_CR1_SSI;
    SPI1->CR1 |= SPI_CR1_SPE;
}

bool ads124_reset(void)
{
    begin();
    (void)transfer(CMD_RESET);
    return end();
}

bool ads124_check(void)
{
    begin();
    (void)transfer(CMD_RREG | REG_ID);
    (void)transfer(1U);
    const uint8_t id = transfer(0U);
    const uint8_t status = transfer(0U);
    (void)transfer(CMD_WREG | REG_STATUS);
    (void)transfer(0U);
    (void)transfer(0U);
    return end() && ((id & ID_MASK) == ID_ADS124S08) && ((status & STATUS_NOT_READY) == 0U);
}

bool ads124_start(const plan_t *plan)
{
    begin();
    (void)transfer(CMD_WREG | PLAN_FIRST_REG);
    (void)transfer(PLAN_REGS - 1U);
    for (uint32_t i = 0U; i < PLAN_REGS; i++) {
        (void)transfer(plan->reg[i]);
    }
    (void)transfer(CMD_START);
    /* A leitura de volta vem por último: o bit final dela (SENDSTAT) é 1 e deixa o
       pino de dados em 1 até a conversão acabar, como o datasheet pede (p. 71).
       O CS fica em 0 para ver o pino cair. */
    (void)transfer(CMD_RREG | PLAN_FIRST_REG);
    (void)transfer(PLAN_REGS - 1U);
    bool same = true;
    for (uint32_t i = 0U; i < PLAN_REGS; i++) {
        same = (transfer(0U) == plan->reg[i]) && same;
    }
    if (!bus_ok || !same) {
        (void)end();
        return false;
    }
    return true;
}

bool ads124_ready(void)
{
    return gpio_read(ADC_PORT, ADC_MISO_PIN) == 0U;
}

static uint8_t crc8(uint8_t crc, uint8_t byte)
{
    uint32_t c = (uint32_t)crc ^ byte;
    for (uint32_t bit = 0U; bit < 8U; bit++) {
        c = ((c & 0x80U) != 0U) ? ((c << 1) ^ 0x07U) : (c << 1);
    }
    return (uint8_t)c;
}

read_t ads124_read(int32_t *code, uint8_t *status)
{
    uint8_t byte[5];
    uint8_t crc = 0U;
    begin();
    (void)transfer(CMD_RDATA);
    for (uint32_t i = 0U; i < 5U; i++) {
        byte[i] = transfer(0U);
        if (i < 4U) {
            crc = crc8(crc, byte[i]);
        }
    }
    if (!end()) {
        return READ_BUS;
    }
    if (crc != byte[4]) {
        return READ_CRC;
    }
    *status = byte[0];
    const uint32_t raw = ((uint32_t)byte[1] << 16) | ((uint32_t)byte[2] << 8) | byte[3];
    *code = (int32_t)raw - (((raw & 0x800000U) != 0U) ? 0x1000000 : 0);
    return READ_OK;
}

void ads124_release(void)
{
    gpio_write(ADC_PORT, ADC_CS_PIN, 1U);
}
