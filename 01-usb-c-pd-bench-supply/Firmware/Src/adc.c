#include "adc.h"
#include "board.h"
#include "convert.h"

#define CH_VBUS    0U
#define CH_CC1     4U
#define CH_CC2     8U
#define CH_VREFINT 13U
#define TIMEOUT_MS 2U

/* Valor de fábrica da referência interna, medido com VDDA = 3,0 V. */
#define VREFINT_CAL (*(const volatile uint16_t *)0x1FFF75AAUL)

static bool ready;

static bool wait_isr(uint32_t flag)
{
    uint32_t start = board_millis();

    while ((ADC1->ISR & flag) == 0U) {
        if (board_millis() - start > TIMEOUT_MS) {
            return false;
        }
    }
    return true;
}

bool adc_init(void)
{
    uint32_t start;

    ready = false;
    gpio_mode(GPIOA, PIN_VBUS_ADC, GPIO_ANALOG);
    gpio_mode(GPIOA, PIN_CC1_ADC, GPIO_ANALOG);
    gpio_mode(GPIOB, PIN_CC2_ADC, GPIO_ANALOG);

    RCC->APBENR2 |= RCC_APBENR2_ADCEN;
    RCC->APBRSTR2 |= RCC_APBRSTR2_ADCRST;
    RCC->APBRSTR2 &= ~RCC_APBRSTR2_ADCRST;

    ADC1->CFGR2 = ADC_CFGR2_CKMODE_0; /* PCLK / 2 = 8 MHz */
    ADC1_COMMON->CCR = ADC_CCR_VREFEN;
    ADC1->CR = ADC_CR_ADVREGEN;
    board_delay_us(50U);

    ADC1->CR |= ADC_CR_ADCAL;
    start = board_millis();
    while (ADC1->CR & ADC_CR_ADCAL) {
        if (board_millis() - start > TIMEOUT_MS) {
            return false;
        }
    }
    board_delay_us(2U);

    /* 160,5 ciclos a 8 MHz = 20 us: cobre os 47 k dos pinos CC. */
    ADC1->SMPR = ADC_SMPR_SMP1;
    ADC1->ISR = ADC_ISR_ADRDY;
    ADC1->CR |= ADC_CR_ADEN;
    ready = wait_isr(ADC_ISR_ADRDY);
    return ready;
}

static bool convert_channel(uint32_t channel, uint32_t *raw)
{
    ADC1->ISR = ADC_ISR_CCRDY | ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR;
    if (ADC1->CHSELR != (1UL << channel)) {
        ADC1->CHSELR = 1UL << channel;
        if (!wait_isr(ADC_ISR_CCRDY)) {
            return false;
        }
    }
    ADC1->CR |= ADC_CR_ADSTART;
    if (!wait_isr(ADC_ISR_EOC)) {
        return false;
    }
    *raw = ADC1->DR;
    return true;
}

bool adc_read(uint32_t *vbus_mv, uint32_t *cc_mv)
{
    uint32_t vref, vbus, cc1, cc2, vdda;

    if (!ready && !adc_init()) {
        return false;
    }
    if (!convert_channel(CH_VREFINT, &vref) || !convert_channel(CH_VBUS, &vbus) ||
        !convert_channel(CH_CC1, &cc1) || !convert_channel(CH_CC2, &cc2)) {
        ready = false;
        return false;
    }
    vdda = convert_vdda_mv(vref, VREFINT_CAL);
    /* Longe dos 3,3 V da placa a própria medida não merece confiança. */
    if (vdda < 2700U || vdda > 3600U) {
        return false;
    }
    *vbus_mv = convert_vbus_mv(vbus, vdda);
    *cc_mv = convert_adc_mv(cc1 > cc2 ? cc1 : cc2, vdda);
    return true;
}
