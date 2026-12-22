#include "input.h"
#include "board.h"

#define AF_TIM3           1U
#define COUNTS_PER_DETENT 4  /* 24 pulsos e 24 posições por volta, contagem x4 */
#define DIRECTION         1  /* trocar para -1 se girar ao contrário na placa */
#define DEBOUNCE_MS       20U
#define HOLD_MS           1000U

static uint16_t last_count;
static int32_t remainder_counts;
static bool raw_last, pressed, hold_sent;
static uint32_t raw_since, pressed_since;

void input_init(void)
{
    RCC->APBENR1 |= RCC_APBENR1_TIM3EN;
    gpio_af(GPIOA, PIN_ENC_A, AF_TIM3);
    gpio_af(GPIOA, PIN_ENC_B, AF_TIM3);

    TIM3->CCMR1 = TIM_CCMR1_CC1S_0 | TIM_CCMR1_CC2S_0 | TIM_CCMR1_IC1F | TIM_CCMR1_IC2F;
    TIM3->SMCR = TIM_SMCR_SMS_0 | TIM_SMCR_SMS_1; /* conta nas duas entradas */
    TIM3->ARR = 0xFFFFU;
    TIM3->CR1 = TIM_CR1_CEN;
    last_count = (uint16_t)TIM3->CNT;

    /* Botão já apertado na energização só vale depois de solto. */
    pressed = (GPIOB->IDR & (1UL << PIN_ENC_SW)) == 0U;
    raw_last = pressed;
    hold_sent = true;
}

void input_poll(uint32_t now_ms, input_events_t *events)
{
    uint16_t count = (uint16_t)TIM3->CNT;
    bool raw = (GPIOB->IDR & (1UL << PIN_ENC_SW)) == 0U;

    *events = (input_events_t){ 0 };

    remainder_counts += (int16_t)(uint16_t)(count - last_count);
    last_count = count;
    events->detents = DIRECTION * (remainder_counts / COUNTS_PER_DETENT);
    remainder_counts %= COUNTS_PER_DETENT;

    if (raw != raw_last) {
        raw_last = raw;
        raw_since = now_ms;
    } else if (raw != pressed && now_ms - raw_since >= DEBOUNCE_MS) {
        pressed = raw;
        if (pressed) {
            events->press = true;
            pressed_since = now_ms;
            hold_sent = false;
        } else if (!hold_sent) {
            events->click = true;
        }
    }
    if (pressed && !hold_sent && now_ms - pressed_since >= HOLD_MS) {
        hold_sent = true;
        events->hold = true;
    }
}
