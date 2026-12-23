#include "console.h"

#include <stdbool.h>
#include <stddef.h>

#include "board.h"
#include "gpio.h"

#define BUFFER_SIZE 512U /* potência de 2 */
#define LINE_SIZE   24U
#define BAUD        115200UL

static uint8_t buffer[BUFFER_SIZE];
static volatile uint32_t head;
static volatile uint32_t tail;
static char line[LINE_SIZE];
static volatile uint32_t line_length;
static volatile bool line_ready;
static bool line_taken;

void USART3_IRQHandler(void);

void console_init(void)
{
    RCC->APB1ENR1 |= RCC_APB1ENR1_USART3EN;
    (void)RCC->APB1ENR1;
    USART3->BRR = (SYSTEM_CLOCK_HZ + BAUD / 2U) / BAUD;
    USART3->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;
    gpio_alternate(CONSOLE_PORT, CONSOLE_TX_PIN, CONSOLE_AF);
    gpio_pull(CONSOLE_PORT, CONSOLE_RX_PIN, GPIO_PULL_UP);
    gpio_alternate(CONSOLE_PORT, CONSOLE_RX_PIN, CONSOLE_AF);
    NVIC_SetPriority(USART3_IRQn, 3U);
    NVIC_EnableIRQ(USART3_IRQn);
}

static void receive(char c)
{
    if (line_ready) {
        return; /* a linha anterior ainda não foi lida */
    }
    if ((c == '\r') || (c == '\n')) {
        if (line_length > 0U) {
            line[line_length] = '\0';
            line_ready = true;
        }
    } else if (line_length < (LINE_SIZE - 1U)) {
        line[line_length] = c;
        line_length++;
    }
}

void USART3_IRQHandler(void)
{
    const uint32_t status = USART3->ISR;
    if ((status & USART_ISR_ORE) != 0U) {
        USART3->ICR = USART_ISR_ORE;
    }
    if ((status & USART_ISR_RXNE) != 0U) {
        receive((char)USART3->RDR);
    }
    if (((USART3->CR1 & USART_CR1_TXEIE) != 0U) && ((status & USART_ISR_TXE) != 0U)) {
        if (tail == head) {
            USART3->CR1 &= ~USART_CR1_TXEIE;
        } else {
            USART3->TDR = buffer[tail % BUFFER_SIZE];
            tail++;
        }
    }
}

const char *console_line(void)
{
    if (line_taken) {
        line_taken = false;
        line_length = 0U;
        line_ready = false;
    }
    if (!line_ready) {
        return NULL;
    }
    line_taken = true;
    return line;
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
    NVIC_DisableIRQ(USART3_IRQn);
    USART3->CR1 |= USART_CR1_TXEIE;
    NVIC_EnableIRQ(USART3_IRQn);
}

void console_text(const char *text)
{
    while (*text != '\0') {
        put(*text);
        text++;
    }
    flush();
}

void console_number(int32_t value)
{
    char digits[10];
    uint32_t count = 0U;
    uint32_t left = (uint32_t)value;
    if (value < 0) {
        put('-');
        left = 0U - left;
    }
    do {
        digits[count] = (char)('0' + (left % 10U));
        count++;
        left /= 10U;
    } while (left != 0U);
    while (count > 0U) {
        count--;
        put(digits[count]);
    }
    flush();
}

void console_fixed(float value, uint32_t decimals)
{
    const int32_t scale = (decimals == 1U) ? 10 : 100;
    int32_t scaled = (int32_t)(value * (float)scale + ((value < 0.0f) ? -0.5f : 0.5f));
    if (scaled < 0) {
        put('-');
        scaled = -scaled;
    }
    console_number(scaled / scale);
    put(',');
    if (scale == 100) {
        put((char)('0' + (scaled / 10) % 10));
    }
    put((char)('0' + scaled % 10));
    flush();
}
