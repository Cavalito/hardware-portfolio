#include "encoder.h"

#include "board.h"
#include "gpio.h"
#include "system.h"

/* Comandos de leitura já com o bit de paridade */
#define READ_ANGLE      0xFFFFU /* ANGLECOM, 0x3FFF */
#define READ_DIAGNOSTIC 0xFFFCU /* DIAAGC, 0x3FFC */
#define READ_ERRORS     0x4001U /* ERRFL, 0x0001: a leitura limpa o erro */
#define FRAME_ERROR     0x4000U
#define DATA_MASK       0x3FFFU

#define DIAG_LOOP_READY (1U << 8)
#define DIAG_OVERFLOW   (1U << 9)
#define DIAG_FIELD_LOW  (1U << 11)

#define CS_TIME_CYCLES  62U     /* 350 ns pedidos antes do clock e entre quadros */

static uint32_t cs_high_at;
static bool frame_error;
static bool errors_requested;
static bool started;

bool encoder_frame_ok(uint16_t frame)
{
    uint32_t x = frame;
    x ^= x >> 8;
    x ^= x >> 4;
    x ^= x >> 2;
    x ^= x >> 1;
    return ((x & 1U) == 0U) && ((frame & FRAME_ERROR) == 0U);
}

void encoder_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    (void)RCC->APB2ENR;
    SPI1->CR2 = SPI_CR2_DS_16BIT;
    /* Modo 1, 170 MHz / 32 = 5,3 MHz; o quadro dura 3 us */
    SPI1->CR1 = SPI_CR1_CPHA | SPI_CR1_MSTR | (4UL << SPI_CR1_BR_Pos) | SPI_CR1_SSI | SPI_CR1_SSM | SPI_CR1_SPE;
    gpio_alternate(GPIOA, ENC_SCK_PIN, ENC_AF);
    gpio_pull(GPIOA, ENC_MISO_PIN, GPIO_PULL_UP); /* cabo solto vira quadro inválido */
    gpio_alternate(GPIOA, ENC_MISO_PIN, ENC_AF);
    gpio_alternate(GPIOA, ENC_MOSI_PIN, ENC_AF);
}

void encoder_finish(encoder_t *e, bool control_tick)
{
    gpio_write(ENC_CS_PORT, ENC_CS_PIN, 1U);
    cs_high_at = system_cycles();
    if (!started) {
        return;
    }
    const bool received = (SPI1->SR & SPI_SR_RXNE) != 0U;
    const uint16_t frame = received ? (uint16_t)SPI1->DR : 0xFFFFU;
    const bool ok = encoder_frame_ok(frame);

    if ((frame & FRAME_ERROR) != 0U) {
        frame_error = true;
    }
    if (control_tick) {
        /* Resposta do comando enviado dois períodos atrás. */
        e->angle_ok = ok;
        e->counts = frame & DATA_MASK;
    } else if (errors_requested) {
        errors_requested = false;
    } else {
        e->diagnostic = ok ? (frame & DATA_MASK) : 0U;
        e->magnet_ok = (e->diagnostic & (DIAG_LOOP_READY | DIAG_OVERFLOW | DIAG_FIELD_LOW)) == DIAG_LOOP_READY;
    }
}

void encoder_begin(bool control_tick)
{
    uint16_t command = READ_ANGLE;
    if (!control_tick) {
        command = READ_DIAGNOSTIC;
        if (frame_error) {
            command = READ_ERRORS;
            frame_error = false;
            errors_requested = true;
        }
    }
    system_wait_cycles(cs_high_at, CS_TIME_CYCLES);
    gpio_write(ENC_CS_PORT, ENC_CS_PIN, 0U);
    system_wait_cycles(system_cycles(), CS_TIME_CYCLES);
    SPI1->DR = command;
    started = true;
}
