#include "i2c.h"

#include "board.h"
#include "gpio.h"
#include "system.h"

/* RM0444, tabela 173: 400 kHz com 16 MHz */
#define TIMING ((1UL << 28) | (3UL << 20) | (2UL << 16) | (3UL << 8) | 9UL)
#define WAIT_LOOPS 2000UL /* um byte a 400 kHz leva 23 us; aqui passam de 1 ms */

void i2c_init(void)
{
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_I2C1SEL); /* PCLK, 16 MHz */
    RCC->APBENR1 |= RCC_APBENR1_I2C1EN;
    (void)RCC->APBENR1;
    GPIOB->OTYPER |= (1UL << I2C_SCL_PIN) | (1UL << I2C_SDA_PIN);
    gpio_alternate(GPIOB, I2C_SCL_PIN, I2C_AF);
    gpio_alternate(GPIOB, I2C_SDA_PIN, I2C_AF);
    I2C1->CR1 = 0U;
    I2C1->TIMINGR = TIMING;
    I2C1->CR1 = I2C_CR1_PE;
}

/* Espera uma bandeira. Falha se o escravo recusar, se houver erro no barramento ou por tempo. */
static bool wait_flag(uint32_t flag)
{
    for (uint32_t i = 0U; i < WAIT_LOOPS; i++) {
        const uint32_t isr = I2C1->ISR;
        if ((isr & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO)) != 0U) {
            return false;
        }
        if ((isr & flag) != 0U) {
            return true;
        }
    }
    return false;
}

static bool finish(bool ok)
{
    const bool stopped = system_wait(&I2C1->ISR, I2C_ISR_STOPF, I2C_ISR_STOPF);
    I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF | I2C_ICR_BERRCF | I2C_ICR_ARLOCF;
    I2C1->ISR = I2C_ISR_TXE; /* descarta byte que não saiu */
    if (!stopped) {
        i2c_recover();
    }
    return ok && stopped;
}

static bool idle(void)
{
    if (system_wait(&I2C1->ISR, I2C_ISR_BUSY, 0U)) {
        return true;
    }
    i2c_recover();
    return (I2C1->ISR & I2C_ISR_BUSY) == 0U;
}

static bool abort_transfer(void)
{
    /* com NACK o STOP sai sozinho; nos outros casos é preciso pedir */
    if ((I2C1->ISR & (I2C_ISR_NACKF | I2C_ISR_STOPF)) == 0U) {
        I2C1->CR2 |= I2C_CR2_STOP;
    }
    return finish(false);
}

bool i2c_write(uint32_t address, uint8_t reg, const uint8_t *data, uint32_t count)
{
    if (!idle()) {
        return false;
    }
    I2C1->CR2 = (address << 1) | ((count + 1U) << I2C_CR2_NBYTES_Pos) | I2C_CR2_AUTOEND | I2C_CR2_START;
    if (!wait_flag(I2C_ISR_TXIS)) {
        return abort_transfer();
    }
    I2C1->TXDR = reg;
    for (uint32_t i = 0U; i < count; i++) {
        if (!wait_flag(I2C_ISR_TXIS)) {
            return abort_transfer();
        }
        I2C1->TXDR = data[i];
    }
    return finish(wait_flag(I2C_ISR_STOPF));
}

bool i2c_write_byte(uint32_t address, uint8_t reg, uint8_t value)
{
    return i2c_write(address, reg, &value, 1U);
}

bool i2c_read(uint32_t address, uint8_t reg, uint8_t *data, uint32_t count)
{
    if (!idle()) {
        return false;
    }
    I2C1->CR2 = (address << 1) | (1UL << I2C_CR2_NBYTES_Pos) | I2C_CR2_START;
    if (!wait_flag(I2C_ISR_TXIS)) {
        return abort_transfer();
    }
    I2C1->TXDR = reg;
    if (!wait_flag(I2C_ISR_TC)) {
        return abort_transfer();
    }
    I2C1->CR2 = (address << 1) | (count << I2C_CR2_NBYTES_Pos) | I2C_CR2_RD_WRN | I2C_CR2_AUTOEND | I2C_CR2_START;
    for (uint32_t i = 0U; i < count; i++) {
        if (!wait_flag(I2C_ISR_RXNE)) {
            return abort_transfer();
        }
        data[i] = (uint8_t)I2C1->RXDR;
    }
    return finish(true);
}

static void half_bit(void)
{
    for (volatile uint32_t i = 0U; i < 10U; i++) {
    }
}

void i2c_recover(void)
{
    I2C1->CR1 = 0U;
    /* até nove pulsos de SCL soltam o SDA */
    gpio_write(GPIOB, I2C_SDA_PIN, 1U);
    gpio_write(GPIOB, I2C_SCL_PIN, 1U);
    gpio_mode(GPIOB, I2C_SDA_PIN, GPIO_OUTPUT);
    gpio_mode(GPIOB, I2C_SCL_PIN, GPIO_OUTPUT);
    for (uint32_t i = 0U; (i < 9U) && (gpio_read(GPIOB, I2C_SDA_PIN) == 0U); i++) {
        gpio_write(GPIOB, I2C_SCL_PIN, 0U);
        half_bit();
        gpio_write(GPIOB, I2C_SCL_PIN, 1U);
        half_bit();
    }
    /* condição de STOP */
    gpio_write(GPIOB, I2C_SCL_PIN, 0U);
    half_bit();
    gpio_write(GPIOB, I2C_SDA_PIN, 0U);
    half_bit();
    gpio_write(GPIOB, I2C_SCL_PIN, 1U);
    half_bit();
    gpio_write(GPIOB, I2C_SDA_PIN, 1U);
    half_bit();
    gpio_mode(GPIOB, I2C_SCL_PIN, GPIO_ALTERNATE);
    gpio_mode(GPIOB, I2C_SDA_PIN, GPIO_ALTERNATE);
    I2C1->CR1 = I2C_CR1_PE;
}
