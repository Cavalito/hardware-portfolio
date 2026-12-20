#include "adc.h"

#include "board.h"
#include "system.h"

#define VREFINT_ADC_CH 13U
#define VREFINT_CAL    (*(const volatile uint16_t *)0x1FFF75AAUL)
#define WAIT_LOOPS     20000UL

static bool ready;

static bool wait_flag(uint32_t flag)
{
    for (uint32_t i = 0U; i < WAIT_LOOPS; i++) {
        if ((ADC1->ISR & flag) != 0U) {
            return true;
        }
    }
    return false;
}

bool adc_init(void)
{
    /* PA0 já sai do reset como analógico. */
    RCC->APBENR2 |= RCC_APBENR2_ADCEN;
    (void)RCC->APBENR2;

    ADC1->CFGR2 = ADC_CFGR2_CKMODE_1; /* PCLK / 4 = 16 MHz; o limite é 35 MHz */
    ADC1->CR = ADC_CR_ADVREGEN;
    ADC1_COMMON->CCR |= ADC_CCR_VREFEN;
    system_delay_ms(1U); /* regulador: 20 us */

    ADC1->CR |= ADC_CR_ADCAL;
    for (uint32_t i = 0U; (ADC1->CR & ADC_CR_ADCAL) != 0U; i++) {
        if (i >= WAIT_LOOPS) {
            return false;
        }
    }
    system_delay_ms(1U);

    ADC1->ISR = ADC_ISR_ADRDY;
    ADC1->CR |= ADC_CR_ADEN;
    if (!wait_flag(ADC_ISR_ADRDY)) {
        return false;
    }

    /* WAIT segura a conversão seguinte até a leitura do resultado. */
    ADC1->CFGR1 = ADC_CFGR1_WAIT;
    ADC1->SMPR = ADC_SMPR_SMP1; /* 160,5 ciclos = 10 us; a referência pede 4 us */
    ADC1->ISR = ADC_ISR_CCRDY;
    ADC1->CHSELR = (1UL << VIN_SENSE_ADC_CH) | (1UL << VREFINT_ADC_CH);
    if (!wait_flag(ADC_ISR_CCRDY)) {
        return false;
    }
    system_delay_ms(1U); /* buffer da referência: 12 us */
    ready = true;
    return true;
}

bool adc_read(uint16_t *vin_raw, uint16_t *vref_raw)
{
    if (!ready) {
        return false;
    }
    ADC1->ISR = ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR;
    ADC1->CR |= ADC_CR_ADSTART;
    if (!wait_flag(ADC_ISR_EOC)) {
        ready = false;
        return false;
    }
    *vin_raw = (uint16_t)ADC1->DR; /* a leitura também limpa EOC */
    if (!wait_flag(ADC_ISR_EOC)) {
        ready = false;
        return false;
    }
    *vref_raw = (uint16_t)ADC1->DR;
    return true;
}

uint16_t adc_vref_calibration(void)
{
    return VREFINT_CAL;
}
