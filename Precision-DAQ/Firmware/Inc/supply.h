/* Medida da tensão de entrada, corrigida pela referência interna. */
#ifndef SUPPLY_H
#define SUPPLY_H

#include <stdbool.h>
#include <stdint.h>

void supply_init(void);

/* Tensão de entrada em mV. Devolve false se o conversor não responde. */
bool supply_read_mv(uint32_t *vin_mv);

#endif
