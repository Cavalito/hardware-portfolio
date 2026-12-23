#include "rs485.h"

#include <string.h>

#include "board.h"
#include "gpio.h"
#include "system.h"

#define BITS_PER_CHAR    11U
#define TX_TIMEOUT_MS    500U /* 256 caracteres a 9600 bit/s levam 294 ms */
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

void USART1_IRQHandler(void);

static void start_receive(void)
{
    rx_length = 0U;
    rx_bad = false;
    state = STATE_RECEIVE;
}

void rs485_init(uint32_t baud)
{
    RCC->APBENR2 |= RCC_APBENR2_USART1EN;
    (void)RCC->APBENR2;

    USART1->CR1 = 0U;
    USART1->BRR = (SYSTEM_CLOCK_HZ + baud / 2U) / baud;

    /* Silêncio de 3,5 caracteres; acima de 19200 bit/s a norma usa 1,75 ms. */
    const uint32_t silence_bits =
        (baud <= 19200U) ? (7U * BITS_PER_CHAR + 1U) / 2U : (baud * 7U + 3999U) / 4000U;
    USART1->RTOR = silence_bits;
    USART1->CR2 = USART_CR2_RTOEN;
    USART1->CR3 = USART_CR3_DEM;
    start_receive();

    /* M0 = 1: 9 bits no fio, sendo o último a paridade. */
    USART1->CR1 = USART_CR1_M0 | USART_CR1_PCE | (DRIVER_GUARD << USART_CR1_DEAT_Pos) |
                  (DRIVER_GUARD << USART_CR1_DEDT_Pos) | USART_CR1_TE | USART_CR1_RE |
                  USART_CR1_RXNEIE_RXFNEIE | USART_CR1_RTOIE;
    USART1->CR1 |= USART_CR1_UE;

    gpio_alternate(RS_DE_PORT, RS_DE_PIN, RS_DE_AF);
    gpio_alternate(RS_TX_PORT, RS_TX_PIN, RS_TX_AF);
    /* Com o driver ligado, o receptor solta o pino RX. */
    gpio_pull(RS_RX_PORT, RS_RX_PIN, GPIO_PULL_UP);
    gpio_alternate(RS_RX_PORT, RS_RX_PIN, RS_RX_AF);

    NVIC_SetPriority(USART1_IRQn, 1U);
    NVIC_EnableIRQ(USART1_IRQn);
}

void USART1_IRQHandler(void)
{
    const uint32_t isr = USART1->ISR;

    if ((isr & RX_ERROR_FLAGS) != 0U) {
        USART1->ICR = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_ORECF;
        rx_bad = true;
    }
    if ((isr & USART_ISR_RXNE_RXFNE) != 0U) {
        const uint8_t byte = (uint8_t)USART1->RDR;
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
        USART1->ICR = USART_ICR_RTOCF;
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
            USART1->TDR = tx_data[tx_index];
            tx_index++;
            if (tx_index == tx_length) {
                /* O último caractere: resta esperar o fim da transmissão. */
                USART1->CR1 = (USART1->CR1 & ~USART_CR1_TXEIE_TXFNFIE) | USART_CR1_TCIE;
            }
        } else if (((isr & USART_ISR_TC) != 0U) && (tx_index == tx_length)) {
            USART1->CR1 &= ~USART_CR1_TCIE;
            USART1->ICR = USART_ICR_TCCF;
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
    NVIC_DisableIRQ(USART1_IRQn);
    start_receive();
    NVIC_EnableIRQ(USART1_IRQn);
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

    NVIC_DisableIRQ(USART1_IRQn);
    state = STATE_SEND;
    USART1->ICR = USART_ICR_TCCF;
    USART1->CR1 |= USART_CR1_TXEIE_TXFNFIE;
    NVIC_EnableIRQ(USART1_IRQn);
}

void rs485_poll(uint32_t now_ms)
{
    if ((state == STATE_SEND) && ((now_ms - tx_start_ms) > TX_TIMEOUT_MS)) {
        NVIC_DisableIRQ(USART1_IRQn);
        USART1->CR1 &= ~(USART_CR1_TXEIE_TXFNFIE | USART_CR1_TCIE);
        start_receive();
        NVIC_EnableIRQ(USART1_IRQn);
    }
}

bool rs485_sending(void)
{
    return state == STATE_SEND;
}
