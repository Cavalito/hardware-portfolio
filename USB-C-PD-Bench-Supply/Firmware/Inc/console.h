/* Console em USART2, 115200 8N1. */
#ifndef CONSOLE_H
#define CONSOLE_H

#include "supply.h"

void console_init(void);
void console_print(const char *s);
/* Executa no máximo uma linha recebida por chamada. */
void console_task(supply_t *s, const supply_input_t *in);
/* Avisa quando o estado muda. Chamar depois de supply_step. */
void console_report(const supply_t *s);

#endif
