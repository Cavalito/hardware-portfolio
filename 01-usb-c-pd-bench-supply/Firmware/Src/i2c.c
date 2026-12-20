#include "i2c.h"
#include "board.h"

#define AF_I2C1    6U
#define TIMEOUT_MS 10U /* a página do display leva cerca de 3 ms */

/* Relógio de 16 MHz, PRESC = 1 (125 ns): SCL baixo 1,375 us, alto 0,875 us,
 * retenção 250 ns e preparação 500 ns. A sincronização interna e a subida do
 * barramento completam o período de 2,5 us. */
#define TIMINGR_400K ((1UL << 28) | (3UL << 20) | (2UL << 16) | (6UL << 8) | 10UL)

static void peripheral_start(void)
{
    RCC->APBRSTR1 |= RCC_APBRSTR1_I2C1RST;
    RCC->APBRSTR1 &= ~RCC_APBRSTR1_I2C1RST;
    I2C1->TIMINGR = TIMINGR_400K;
    I2C1->CR1 = I2C_CR1_PE;
    gpio_af(GPIOB, PIN_I2C_SCL, AF_I2C1);
    gpio_af(GPIOB, PIN_I2C_SDA, AF_I2C1);
}

/* Solta um escravo que ficou segurando SDA no meio de um byte. */
static void bus_recover(void)
{
    GPIOB->BSRR = PIN_HIGH(PIN_I2C_SCL) | PIN_HIGH(PIN_I2C_SDA);
    gpio_mode(GPIOB, PIN_I2C_SDA, GPIO_OUT);
    gpio_mode(GPIOB, PIN_I2C_SCL, GPIO_OUT);
    for (uint32_t i = 0; i < 9U; i++) {
        GPIOB->BSRR = PIN_LOW(PIN_I2C_SCL);
        board_delay_us(5U);
        GPIOB->BSRR = PIN_HIGH(PIN_I2C_SCL);
        board_delay_us(5U);
    }
    /* Condição de parada */
    GPIOB->BSRR = PIN_LOW(PIN_I2C_SCL);
    board_delay_us(5U);
    GPIOB->BSRR = PIN_LOW(PIN_I2C_SDA);
    board_delay_us(5U);
    GPIOB->BSRR = PIN_HIGH(PIN_I2C_SCL);
    board_delay_us(5U);
    GPIOB->BSRR = PIN_HIGH(PIN_I2C_SDA);
    board_delay_us(5U);
    peripheral_start();
}

void i2c_init(void)
{
    RCC->APBENR1 |= RCC_APBENR1_I2C1EN;
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_I2C1SEL) | RCC_CCIPR_I2C1SEL_1; /* HSI16 */
    GPIOB->OTYPER |= (1UL << PIN_I2C_SCL) | (1UL << PIN_I2C_SDA);
    bus_recover();
}

static bool wait_flag(uint32_t flag, uint32_t start)
{
    for (;;) {
        uint32_t isr = I2C1->ISR;

        if (isr & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO)) {
            return false;
        }
        if (isr & flag) {
            return true;
        }
        if (board_millis() - start > TIMEOUT_MS) {
            return false;
        }
    }
}

static bool finish(bool ok, uint32_t start)
{
    if (ok) {
        I2C1->ICR = I2C_ICR_STOPCF;
        return true;
    }
    if (I2C1->ISR & I2C_ISR_NACKF) {
        /* Sem resposta: o próprio periférico gera a parada. */
        I2C1->ICR = I2C_ICR_NACKCF;
        if (wait_flag(I2C_ISR_STOPF, start)) {
            I2C1->ICR = I2C_ICR_STOPCF;
            I2C1->ISR = I2C_ISR_TXE; /* descarta o byte não enviado */
            return false;
        }
    }
    bus_recover();
    return false;
}

static bool bus_ready(uint32_t start)
{
    while (I2C1->ISR & I2C_ISR_BUSY) {
        if (board_millis() - start > TIMEOUT_MS) {
            bus_recover();
            return false;
        }
    }
    return true;
}

bool i2c_write(uint8_t address, uint8_t prefix, const uint8_t *data, size_t length)
{
    uint32_t start = board_millis();
    bool ok;

    if (length > 254U || !bus_ready(start)) {
        return false;
    }
    I2C1->CR2 = ((uint32_t)address << 1) | ((uint32_t)(length + 1U) << I2C_CR2_NBYTES_Pos) |
                I2C_CR2_AUTOEND | I2C_CR2_START;
    ok = wait_flag(I2C_ISR_TXIS, start);
    if (ok) {
        I2C1->TXDR = prefix;
    }
    for (size_t i = 0; ok && i < length; i++) {
        ok = wait_flag(I2C_ISR_TXIS, start);
        if (ok) {
            I2C1->TXDR = data[i];
        }
    }
    ok = ok && wait_flag(I2C_ISR_STOPF, start);
    return finish(ok, start);
}

bool i2c_read_reg(uint8_t address, uint8_t reg, uint8_t *data, size_t length)
{
    uint32_t start = board_millis();
    bool ok;

    if (length == 0U || length > 255U || !bus_ready(start)) {
        return false;
    }
    /* Sem AUTOEND: o registrador e a leitura ficam na mesma transação. */
    I2C1->CR2 = ((uint32_t)address << 1) | (1UL << I2C_CR2_NBYTES_Pos) | I2C_CR2_START;
    ok = wait_flag(I2C_ISR_TXIS, start);
    if (ok) {
        I2C1->TXDR = reg;
        ok = wait_flag(I2C_ISR_TC, start);
    }
    if (ok) {
        I2C1->CR2 = ((uint32_t)address << 1) | I2C_CR2_RD_WRN |
                    ((uint32_t)length << I2C_CR2_NBYTES_Pos) | I2C_CR2_AUTOEND | I2C_CR2_START;
    }
    for (size_t i = 0; ok && i < length; i++) {
        ok = wait_flag(I2C_ISR_RXNE, start);
        if (ok) {
            data[i] = (uint8_t)I2C1->RXDR;
        }
    }
    ok = ok && wait_flag(I2C_ISR_STOPF, start);
    return finish(ok, start);
}
