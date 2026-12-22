#include "console.h"
#include "board.h"
#include "pd.h"
#include "text.h"

#define AF_USART2 1U
#define BAUD      115200U
#define TX_SIZE   512U /* potência de 2 */
#define RX_SIZE   64U  /* potência de 2 */
#define LINE_SIZE 32U

static volatile uint8_t tx[TX_SIZE], rx[RX_SIZE];
static volatile uint32_t tx_head, tx_tail, rx_head, rx_tail;
static char line[LINE_SIZE];
static uint32_t line_length;
static bool line_overflow;
static supply_state_t reported_state = SUPPLY_NEGOTIATING;

void console_init(void)
{
    RCC->APBENR1 |= RCC_APBENR1_USART2EN;
    gpio_af(GPIOA, PIN_UART_TX, AF_USART2);
    gpio_af(GPIOA, PIN_UART_RX, AF_USART2);
    /* Evita lixo na entrada com o conector J3 solto. */
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(3UL << (PIN_UART_RX * 2U))) | (1UL << (PIN_UART_RX * 2U));

    USART2->BRR = (BOARD_CLOCK_HZ + BAUD / 2U) / BAUD;
    USART2->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE_RXFNEIE | USART_CR1_UE;
    NVIC_SetPriority(USART2_IRQn, 2);
    NVIC_EnableIRQ(USART2_IRQn);
}

void USART2_IRQHandler(void)
{
    uint32_t isr = USART2->ISR;

    if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) {
        USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;
    }
    if (isr & USART_ISR_RXNE_RXFNE) {
        uint8_t c = (uint8_t)USART2->RDR;

        if (rx_head - rx_tail < RX_SIZE) {
            rx[rx_head % RX_SIZE] = c;
            rx_head++;
        }
    }
    if ((isr & USART_ISR_TXE_TXFNF) && (USART2->CR1 & USART_CR1_TXEIE_TXFNFIE)) {
        if (tx_tail != tx_head) {
            USART2->TDR = tx[tx_tail % TX_SIZE];
            tx_tail++;
        } else {
            USART2->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;
        }
    }
}

void console_print(const char *s)
{
    for (; *s != '\0'; s++) {
        /* Com a fila cheia o texto é cortado: o console nunca segura a fonte. */
        if (tx_head - tx_tail >= TX_SIZE) {
            break;
        }
        tx[tx_head % TX_SIZE] = (uint8_t)*s;
        tx_head++;
    }
    __disable_irq();
    USART2->CR1 |= USART_CR1_TXEIE_TXFNFIE;
    __enable_irq();
}

static void print_status(const supply_t *s, const supply_input_t *in)
{
    char buffer[160];
    text_t t;

    text_init(&t, buffer, sizeof buffer);
    text_str(&t, supply_state_name(s->state));
    if (s->state == SUPPLY_FAULT) {
        text_str(&t, ": ");
        text_str(&t, supply_fault_name(s->fault));
    }
    text_str(&t, "\r\nnivel ");
    text_uint(&t, supply_level_mv(s->level) / 1000U);
    text_str(&t, " V, limite ");
    text_uint(&t, s->limit_ma);
    text_str(&t, " mA, CC ");
    text_uint(&t, in->cc_limit_ma);
    text_str(&t, " mA, PG ");
    text_str(&t, pd_power_good() ? "sim" : "nao");
    text_str(&t, "\r\nVBUS ");
    text_milli(&t, (int32_t)in->vbus_mv, 2U);
    text_str(&t, " V, saida ");
    text_milli(&t, (int32_t)in->vout_mv, 2U);
    text_str(&t, " V, ");
    text_milli(&t, in->iout_ma, 3U);
    text_str(&t, in->meter_ok ? " A\r\n" : " A (medidor sem resposta)\r\n");
    console_print(buffer);
}

static bool equal(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* Se a linha começa com o comando, devolve o número que vem depois. */
static bool command_value(const char *name, uint32_t *value)
{
    const char *p = line;
    uint32_t v = 0;

    while (*name != '\0') {
        if (*p++ != *name++) {
            return false;
        }
    }
    if (*p++ != ' ' || *p < '0' || *p > '9') {
        return false;
    }
    for (; *p >= '0' && *p <= '9'; p++) {
        v = v * 10U + (uint32_t)(*p - '0');
        if (v > 100000U) {
            return false;
        }
    }
    *value = v;
    return *p == '\0';
}

static void execute(supply_t *s, const supply_input_t *in)
{
    uint32_t value;
    bool ok = false;

    if (equal(line, "status")) {
        print_status(s, in);
        return;
    }
    if (equal(line, "ajuda")) {
        console_print("status | tensao 5|9|12|15|20 | limite <mA> | liga | desliga | limpa\r\n");
        return;
    }
    if (equal(line, "liga")) {
        ok = supply_request_on(s, in->now_ms);
    } else if (equal(line, "desliga")) {
        supply_request_off(s, in->now_ms);
        ok = true;
    } else if (equal(line, "limpa")) {
        ok = supply_clear_fault(s, in->now_ms);
    } else if (command_value("limite", &value)) {
        ok = supply_set_limit(s, value);
    } else if (command_value("tensao", &value)) {
        for (uint32_t i = 0; i < LEVEL_COUNT; i++) {
            if (supply_level_mv((supply_level_t)i) == value * 1000U) {
                ok = supply_select(s, (supply_level_t)i, in->now_ms);
            }
        }
    } else {
        console_print("comando desconhecido; use ajuda\r\n");
        return;
    }
    console_print(ok ? "ok\r\n" : "recusado\r\n");
}

void console_task(supply_t *s, const supply_input_t *in)
{
    while (rx_tail != rx_head) {
        char c = (char)rx[rx_tail % RX_SIZE];

        rx_tail++;
        if (c == '\r' || c == '\n') {
            bool run = line_length > 0U && !line_overflow;

            line[line_length] = '\0';
            line_length = 0;
            line_overflow = false;
            if (run) {
                execute(s, in);
                return;
            }
        } else if (line_length < LINE_SIZE - 1U) {
            line[line_length++] = c;
        } else {
            line_overflow = true;
        }
    }
}

void console_report(const supply_t *s)
{
    if (s->state == reported_state) {
        return;
    }
    reported_state = s->state;
    console_print(supply_state_name(s->state));
    if (s->state == SUPPLY_FAULT) {
        console_print(": ");
        console_print(supply_fault_name(s->fault));
    }
    console_print("\r\n");
}
