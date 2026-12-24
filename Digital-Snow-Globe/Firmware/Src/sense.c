#include "sense.h"

#include "board.h"
#include "system.h"

#define VREFINT_CH   13U
#define VREFINT_CAL  (*(const uint16_t *)0x1FFF75AAUL) /* medido em fábrica com 3,0 V */
#define DIVIDER      2U                                /* 1 Mohm + 1 Mohm */

bool sense_start(void)
{
    RCC->APBENR2 |= RCC_APBENR2_ADCEN;
    (void)RCC->APBENR2;
    ADC1->CR = ADC_CR_ADVREGEN;
    ADC->CCR = ADC_CCR_VREFEN;
    system_delay_ms(1U); /* regulador interno: 20 us; referência: 12 us */
    ADC1->CR |= ADC_CR_ADCAL;
    if (!system_wait(&ADC1->CR, ADC_CR_ADCAL, 0U)) {
        return false;
    }
    ADC1->CFGR2 = 1UL << ADC_CFGR2_CKMODE_Pos; /* PCLK / 2 = 8 MHz */
    ADC1->SMPR = 7U;                          /* 160,5 ciclos = 20 us */
    ADC1->ISR = ADC_ISR_ADRDY | ADC_ISR_CCRDY;
    ADC1->CR |= ADC_CR_ADEN;
    return system_wait(&ADC1->ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY);
}

/* Média de 16 leituras de um canal */
static bool convert(uint32_t channel, uint32_t *out)
{
    uint32_t sum = 0U;
    ADC1->ISR = ADC_ISR_CCRDY;
    ADC1->CHSELR = 1UL << channel;
    if (!system_wait(&ADC1->ISR, ADC_ISR_CCRDY, ADC_ISR_CCRDY)) {
        return false;
    }
    for (uint32_t i = 0U; i < 16U; i++) {
        ADC1->CR |= ADC_CR_ADSTART;
        if (!system_wait(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC)) {
            return false;
        }
        sum += ADC1->DR;
    }
    *out = sum;
    return true;
}

bool sense_read(sense_t *out)
{
    uint32_t reference = 0U;
    uint32_t battery = 0U;
    uint32_t thermistor = 0U;
    if (!convert(VREFINT_CH, &reference) || !convert(VBAT_ADC_CH, &battery) || !convert(TS_ADC_CH, &thermistor)
        || (reference == 0U)) {
        return false;
    }
    /* tensão do pino = 3000 mV x calibração x leitura / (referência x 4095) */
    const uint32_t vdda = (3000U * 16U * (uint32_t)VREFINT_CAL) / reference;
    out->vbat_mv = (vdda * (battery / 16U) * DIVIDER) / 4095U;
    out->ts_mv = (vdda * (thermistor / 16U)) / 4095U;
    return true;
}

void sense_stop(void)
{
    ADC1->CR |= ADC_CR_ADDIS;
    (void)system_wait(&ADC1->CR, ADC_CR_ADEN, 0U);
    ADC->CCR = 0U;
    ADC1->CR = 0U;
    RCC->APBENR2 &= ~RCC_APBENR2_ADCEN;
}
