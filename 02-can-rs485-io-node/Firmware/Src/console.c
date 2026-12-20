#include "console.h"

#include "board.h"
#include "gpio.h"
#include "system.h"

#define BUFFER_SIZE 256U /* potência de 2 */
#define BAUD        115200UL

static uint8_t buffer[BUFFER_SIZE];
static volatile uint32_t head;
static volatile uint32_t tail;

void USART1_IRQHandler(void);

void console_init(void)
{
    RCC->APBENR2 |= RCC_APBENR2_USART1EN;
    (void)RCC->APBENR2;
    USART1->BRR = (SYSTEM_CLOCK_HZ + BAUD / 2U) / BAUD;
    USART1->CR1 = USART_CR1_TE | USART_CR1_UE;
    gpio_alternate(DBG_PORT, DBG_TX_PIN, DBG_AF);
    gpio_pull(DBG_PORT, DBG_RX_PIN, GPIO_PULL_UP);
    gpio_alternate(DBG_PORT, DBG_RX_PIN, DBG_AF);
    NVIC_SetPriority(USART1_IRQn, 3U);
    NVIC_EnableIRQ(USART1_IRQn);
}

void USART1_IRQHandler(void)
{
    if (tail == head) {
        USART1->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;
    } else if ((USART1->ISR & USART_ISR_TXE_TXFNF) != 0U) {
        USART1->TDR = buffer[tail % BUFFER_SIZE];
        tail++;
    }
}

static void put(char c)
{
    if ((head - tail) < BUFFER_SIZE) {
        buffer[head % BUFFER_SIZE] = (uint8_t)c;
        head++;
    }
}

static void flush(void)
{
    NVIC_DisableIRQ(USART1_IRQn);
    USART1->CR1 |= USART_CR1_TXEIE_TXFNFIE;
    NVIC_EnableIRQ(USART1_IRQn);
}

void console_text(const char *text)
{
    while (*text != '\0') {
        put(*text);
        text++;
    }
    flush();
}

void console_number(uint32_t value)
{
    char digits[10];
    uint32_t count = 0U;
    do {
        digits[count] = (char)('0' + (value % 10U));
        count++;
        value /= 10U;
    } while (value != 0U);
    while (count > 0U) {
        count--;
        put(digits[count]);
    }
    flush();
}

void console_milli(uint32_t value)
{
    console_number(value / 1000U);
    put(',');
    put((char)('0' + (value / 100U) % 10U));
    put((char)('0' + (value / 10U) % 10U));
    flush();
}

void console_bits(uint8_t value, uint8_t count)
{
    while (count > 0U) {
        count--;
        put((((uint32_t)value >> count) & 1U) ? '1' : '0');
    }
    flush();
}
