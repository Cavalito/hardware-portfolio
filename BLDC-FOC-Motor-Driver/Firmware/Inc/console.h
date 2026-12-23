/* Console na USART3 (J6), 115200 bit/s, 8N1. */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

void console_init(void);
/* Nunca espera: o que não cabe no buffer é descartado. */
void console_text(const char *text);
void console_number(int32_t value);
/* Imprime value com uma ou duas casas decimais. */
void console_fixed(float value, uint32_t decimals);
/* Linha recebida, sem o fim de linha, ou NULL. Vale até a próxima chamada. */
const char *console_line(void);

#endif
