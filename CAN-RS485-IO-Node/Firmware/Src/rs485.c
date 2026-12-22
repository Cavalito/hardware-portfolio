#include "rs485.h"

#include <string.h>

#include "board.h"
#include "gpio.h"
#include "system.h"

#define BITS_PER_CHAR    11U
#define TX_TIMEOUT_MS    500U /* 256 caracteres a 19200 bit/s levam 147 ms */
#define DRIVER_GUARD     16U  /* em 1/16 de bit: 1 bit antes e depois dos dados */
#define RX_ERROR_FLAGS   (USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE)

typedef enum { STATE_RECEIVE, STATE_READY, STATE_SEND } state_t;

static volatile state_t state;
static uint8_t rx_data[RS485_BUFFER];
static volatile size_t rx_length;
static volatile bool rx_bad;
static uint8_t tx_data[RS485_BUFFER];
static size_t tx_length;
static volatile size_t tx_index;
static uint32_t tx_start_ms;

void USART2_LPUART2_IRQHandler(void);

static void start_receive(void)
{
    rx_length = 0U;
    rx_bad = false;
    state = STATE_RECEIVE;
}

void rs485_init(uint32_t baud)
{
    RCC->APBENR1 |= RCC_APBENR1_USART2EN;
    (void)RCC->APBENR1;

    USART2->CR1 = 0U;
    USART2->BRR = (SYSTEM_CLOCK_HZ + baud / 2U) / baud;

    /* Silêncio de 3,5 caracteres; acima de 19200 bit/s a norma usa 1,75 ms. */
    const uint32_t silence_bits =
        (baud <= 19200U) ? (7U * BITS_PER_CHAR + 1U) / 2U : (baud * 7U + 3999U) / 4000U;
    USART2->RTOR = silence_bits;
    USART2->CR2 = USART_CR2_RTOEN;
    USART2->CR3 = USART_CR3_DEM;
    start_receive();

    /* M0 = 1: 9 bits no fio, sendo o último a paridade. */
    USART2->CR1 = USART_CR1_M0 | USART_CR1_PCE | (DRIVER_GUARD << USART_CR1_DEAT_Pos) |
                  (DRIVER_GUARD << USART_CR1_DEDT_Pos) | USART_CR1_TE | USART_CR1_RE |
                  USART_CR1_RXNEIE_RXFNEIE | USART_CR1_RTOIE;
    USART2->CR1 |= USART_CR1_UE;

    gpio_alternate(RS485_PORT, RS485_DE_PIN, RS485_AF);
    gpio_alternate(RS485_PORT, RS485_TX_PIN, RS485_AF);
    /* Com o driver ligado, o receptor solta o pino RX. */
    gpio_pull(RS485_PORT, RS485_RX_PIN, GPIO_PULL_UP);
    gpio_alternate(RS485_PORT, RS485_RX_PIN, RS485_AF);

    NVIC_SetPriority(USART2_LPUART2_IRQn, 1U);
    NVIC_EnableIRQ(USART2_LPUART2_IRQn);
}

void USART2_LPUART2_IRQHandler(void)
{
    const uint32_t isr = USART2->ISR;

    if ((isr & RX_ERROR_FLAGS) != 0U) {
        USART2->ICR = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_ORECF;
        rx_bad = true;
    }
    if ((isr & USART_ISR_RXNE_RXFNE) != 0U) {
        const uint8_t byte = (uint8_t)USART2->RDR;
        if (state == STATE_RECEIVE) {
            if (rx_length < RS485_BUFFER) {
                rx_data[rx_length] = byte;
                rx_length++;
            } else {
                rx_bad = true;
            }
        }
    }
    if ((isr & USART_ISR_RTOF) != 0U) {
        USART2->ICR = USART_ICR_RTOCF;
        if (state == STATE_RECEIVE) {
            if (rx_bad || (rx_length == 0U)) {
                start_receive();
            } else {
                state = STATE_READY;
            }
        }
    }
    if (state == STATE_SEND) {
        if (((isr & USART_ISR_TXE_TXFNF) != 0U) && (tx_index < tx_length)) {
            USART2->TDR = tx_data[tx_index];
            tx_index++;
            if (tx_index == tx_length) {
                /* O último caractere: resta esperar o fim da transmissão. */
                USART2->CR1 = (USART2->CR1 & ~USART_CR1_TXEIE_TXFNFIE) | USART_CR1_TCIE;
            }
        } else if (((isr & USART_ISR_TC) != 0U) && (tx_index == tx_length)) {
            USART2->CR1 &= ~USART_CR1_TCIE;
            USART2->ICR = USART_ICR_TCCF;
            start_receive();
        }
    }
}

const uint8_t *rs485_frame(size_t *length)
{
    if (state != STATE_READY) {
        return NULL;
    }
    *length = rx_length;
    return rx_data;
}

void rs485_release(void)
{
    NVIC_DisableIRQ(USART2_LPUART2_IRQn);
    start_receive();
    NVIC_EnableIRQ(USART2_LPUART2_IRQn);
}

void rs485_send(const uint8_t *data, size_t length, uint32_t now_ms)
{
    if ((length == 0U) || (length > RS485_BUFFER)) {
        rs485_release();
        return;
    }
    (void)memcpy(tx_data, data, length);
    tx_length = length;
    tx_index = 0U;
    tx_start_ms = now_ms;

    NVIC_DisableIRQ(USART2_LPUART2_IRQn);
    state = STATE_SEND;
    USART2->ICR = USART_ICR_TCCF;
    USART2->CR1 |= USART_CR1_TXEIE_TXFNFIE;
    NVIC_EnableIRQ(USART2_LPUART2_IRQn);
}

void rs485_poll(uint32_t now_ms)
{
    if ((state == STATE_SEND) && ((now_ms - tx_start_ms) > TX_TIMEOUT_MS)) {
        NVIC_DisableIRQ(USART2_LPUART2_IRQn);
        USART2->CR1 &= ~(USART_CR1_TXEIE_TXFNFIE | USART_CR1_TCIE);
        start_receive();
        NVIC_EnableIRQ(USART2_LPUART2_IRQn);
    }
}
