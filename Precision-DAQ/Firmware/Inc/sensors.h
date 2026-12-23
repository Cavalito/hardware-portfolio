/* Conversão entre grandeza elétrica e temperatura. Sem acesso a hardware. */
#ifndef SENSORS_H
#define SENSORS_H

#include <stdbool.h>

#include "config.h"

#define RTD_MIN_C (-200.0)
#define RTD_MAX_C 850.0

/* IEC 60751: relação entre a resistência e a resistência a 0 °C. */
double rtd_ratio(double celsius);
/* Falso fora de -200 a 850 °C. */
bool rtd_celsius(double ratio, double *celsius);

/* ITS-90: tensão em mV com a junta de referência a 0 °C. */
double tc_millivolts(tc_type_t type, double celsius);
double tc_min_c(tc_type_t type);
double tc_max_c(tc_type_t type);
/* Falso fora da faixa do tipo. */
bool tc_celsius(tc_type_t type, double millivolts, double *celsius);

#endif
