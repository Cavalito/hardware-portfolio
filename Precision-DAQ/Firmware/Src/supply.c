#include "supply.h"

#include "board.h"
#include "system.h"

#define VREFINT_CH   13U
#define VREFINT_CAL  (*(const volatile uint16_t *)0x1FFF75AAUL)
#define CAL_MV       3000UL /* tensão em que a ST gravou VREFINT_CAL */
#define DIVIDER      11UL   /* 100 k / 10 k */
#define FULL_SCALE   4095UL

static bool ready;

void supply_init(void)
{
    /* PA0 já sai do reset como analógico. */
    RCC->APBENR2 |= RCC_APBENR2_ADCEN;
    (void)RCC->APBENR2;

    ADC1->CFGR2 = ADC_CFGR2_CKMODE_0; /* PCLK / 2 = 8 MHz */
    ADC1->CR = ADC_CR_ADVREGEN;
    ADC1_COMMON->CCR |= ADC_CCR_VREFEN;
    system_delay_ms(1U); /* regulador: 20 us */

    ADC1->CR |= ADC_CR_ADCAL;
    if (!system_wait(&ADC1->CR, ADC_CR_ADCAL, 0U)) {
        return;
    }
    system_delay_ms(1U);

    ADC1->ISR = ADC_ISR_ADRDY;
    ADC1->CR |= ADC_CR_ADEN;
    if (!system_wait(&ADC1->ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY)) {
        return;
    }

    /* WAIT segura a conversão seguinte até a leitura do resultado. */
    ADC1->CFGR1 = ADC_CFGR1_WAIT;
    ADC1->SMPR = ADC_SMPR_SMP1; /* 160,5 ciclos = 20 us; a referência pede 4 us */
    ADC1->ISR = ADC_ISR_CCRDY;
    ADC1->CHSELR = (1UL << VIN_SENSE_ADC_CH) | (1UL << VREFINT_CH);
    if (!system_wait(&ADC1->ISR, ADC_ISR_CCRDY, ADC_ISR_CCRDY)) {
        return;
    }
    system_delay_ms(1U); /* buffer da referência: 12 us */
    ready = true;
}

bool supply_read_mv(uint32_t *vin_mv)
{
    uint32_t raw[2];
    if (!ready) {
        return false;
    }
    ADC1->ISR = ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR;
    ADC1->CR |= ADC_CR_ADSTART;
    for (uint32_t i = 0U; i < 2U; i++) {
        if (!system_wait(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC)) {
            ready = false;
            return false;
        }
        raw[i] = ADC1->DR; /* a leitura também limpa EOC */
    }
    if (raw[1] == 0U) {
        return false;
    }
    /* A alimentação sai de VREFINT; assim o erro dos 3,3 V não entra na medida. */
    const uint32_t vdda_mv = CAL_MV * VREFINT_CAL / raw[1];
    *vin_mv = raw[0] * vdda_mv * DIVIDER / FULL_SCALE;
    return true;
}
