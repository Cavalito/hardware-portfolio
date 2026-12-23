/* Percorre as medidas do plano sem travar o laço principal e religa a parte
   isolada quando o conversor para de responder. */
#ifndef SCAN_H
#define SCAN_H

#include <stdint.h>

#include "daq.h"

void scan_init(void);
void scan_poll(daq_t *d, uint32_t now_ms);

#endif
