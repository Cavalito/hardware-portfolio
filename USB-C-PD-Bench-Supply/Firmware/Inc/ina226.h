/* Medidor de corrente e corte rápido por ALERT. */
#ifndef INA226_H
#define INA226_H

#include <stdbool.h>
#include <stdint.h>

/* Programa o corte com trava e confere por leitura. Só depois disso a saída pode ligar. */
bool ina226_arm(uint32_t trip_ma);
/* Confere se o INA226 ainda tem a programação feita em ina226_arm. */
bool ina226_verify(void);
bool ina226_read(uint32_t *bus_mv, int32_t *current_ma);
/* Lê o registrador que solta a trava do ALERT. Chamar só com a saída desligada. */
bool ina226_release_alert(void);

#endif
