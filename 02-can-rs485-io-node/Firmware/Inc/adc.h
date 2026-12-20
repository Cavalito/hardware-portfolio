/* ADC1: tensão de entrada e referência interna. */
#ifndef ADC_H
#define ADC_H

#include <stdbool.h>
#include <stdint.h>

bool adc_init(void);
/* Bloqueia por cerca de 25 us. Devolve false se o ADC não respondeu. */
bool adc_read(uint16_t *vin_raw, uint16_t *vref_raw);
/* Leitura de fábrica da referência interna, com VDDA de 3,0 V. */
uint16_t adc_vref_calibration(void);

#endif
