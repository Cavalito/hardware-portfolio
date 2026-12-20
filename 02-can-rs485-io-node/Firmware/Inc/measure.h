/* Conversão das leituras do ADC. Sem acesso a hardware. */
#ifndef MEASURE_H
#define MEASURE_H

#include <stdint.h>

/* Tensão de entrada em mV. vref_cal é a leitura de fábrica com 3,0 V. */
uint32_t measure_vin_mv(uint16_t vin_raw, uint16_t vref_raw, uint16_t vref_cal);

#endif
