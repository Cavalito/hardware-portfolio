/* Conversões de unidades. Sem acesso a hardware. */
#ifndef CONVERT_H
#define CONVERT_H

#include <stdint.h>

/* VDDA real, a partir da referência interna calibrada de fábrica a 3,0 V. */
uint32_t convert_vdda_mv(uint32_t vrefint_raw, uint32_t vrefint_cal);
uint32_t convert_adc_mv(uint32_t raw, uint32_t vdda_mv);
/* VBUS chega ao ADC por 100 k / 10 k. */
uint32_t convert_vbus_mv(uint32_t raw, uint32_t vdda_mv);

/* INA226: 2,5 uV e 1,25 mV por bit; shunt de 10 mohm. */
int32_t convert_ina_current_ma(uint16_t shunt_raw);
uint32_t convert_ina_bus_mv(uint16_t bus_raw);
uint16_t convert_ina_limit(uint32_t limit_ma);

/* Corrente anunciada pela fonte no pino CC em 5 V. */
uint32_t convert_cc_limit_ma(uint32_t cc_mv);

#endif
