/* Tela e LEDs. */
#ifndef UI_H
#define UI_H

#include "supply.h"

/* Envia no máximo uma página do display por chamada (cerca de 3 ms). */
void ui_task(const supply_t *s, const supply_input_t *in);

#endif
