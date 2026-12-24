#include "audio.h"

#include "board.h"
#include "gpio.h"
#include "music.h"
#include "system.h"

static music_t music;
static volatile bool active;

void TIM1_BRK_UP_TRG_COM_IRQHandler(void);

void TIM1_BRK_UP_TRG_COM_IRQHandler(void)
{
    TIM1->SR = ~TIM_SR_UIF;
    TIM1->CCR1 = music_sample(&music);
    if (!music.playing) {
        active = false;
    }
}

void audio_init(void)
{
    music_init(&music);
    RCC->APBENR2 |= RCC_APBENR2_TIM1EN;
    (void)RCC->APBENR2;
    TIM1->PSC = 0U;
    TIM1->ARR = 255U;
    TIM1->RCR = 3U;
    TIM1->CCR1 = MUSIC_MID;
    TIM1->CCMR1 = (6UL << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;
    TIM1->CCER = TIM_CCER_CC1E;
    TIM1->BDTR = TIM_BDTR_MOE;
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0U;
    TIM1->DIER = TIM_DIER_UIE;
    NVIC_SetPriority(TIM1_BRK_UP_TRG_COM_IRQn, 0U);
}

static void output_on(void)
{
    if ((TIM1->CR1 & TIM_CR1_CEN) == 0U) {
        gpio_alternate(GPIOA, AUDIO_PIN, AUDIO_AF);
        TIM1->CCR1 = MUSIC_MID;
        TIM1->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
        /* o capacitor de entrada carrega antes de ligar o amplificador, para não estalar */
        system_delay_ms(20U);
        gpio_write(GPIOB, AMP_EN_PIN, 1U);
    }
}

void audio_play(uint32_t song)
{
    NVIC_DisableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
    music_start(&music, song);
    active = true;
    output_on();
    NVIC_EnableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
}

void audio_beep(void)
{
    NVIC_DisableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
    music_beep(&music);
    active = true;
    output_on();
    NVIC_EnableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
}

void audio_stop(void)
{
    NVIC_DisableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
    music_stop(&music);
    active = false;
    audio_service();
}

bool audio_playing(void)
{
    return active;
}

void audio_service(void)
{
    if (!active && ((TIM1->CR1 & TIM_CR1_CEN) != 0U)) {
        gpio_write(GPIOB, AMP_EN_PIN, 0U);
        NVIC_DisableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
        TIM1->CR1 = 0U;
        gpio_write(GPIOA, AUDIO_PIN, 0U);
        gpio_mode(GPIOA, AUDIO_PIN, GPIO_OUTPUT);
    }
}
