/* Pedido de tensão ao CH224K pelos pinos CFG1 a CFG3. */
#ifndef PD_H
#define PD_H

#include <stdbool.h>
#include "supply.h"

/* Solta CFG1 (5 V) e prepara a nova tensão. Chamar só com a saída desligada. */
void pd_request(supply_level_t level, uint32_t now_ms);
/* Baixa CFG1 depois que CFG2 e CFG3 assentaram. */
void pd_task(uint32_t now_ms);
/* Indicação do CH224K, só informativa: quem decide é o VBUS medido. */
bool pd_power_good(void);

#endif
