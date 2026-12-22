/* VBUS e pinos CC pelo ADC. */
#ifndef ADC_H
#define ADC_H

#include <stdbool.h>
#include <stdint.h>

bool adc_init(void);
/* Mede tudo e corrige pela referência interna. Falso se o ADC não responder. */
bool adc_read(uint32_t *vbus_mv, uint32_t *cc_mv);

#endif
