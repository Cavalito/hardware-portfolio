/* Texto de diagnóstico na USART1 (J3), 115200 bit/s, 8N1. Só envio. */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

void console_init(void);
/* Nunca espera: o que não cabe no buffer é descartado. */
void console_text(const char *text);
void console_number(uint32_t value);
/* Imprime value/1000 com duas casas. */
void console_milli(uint32_t value);
void console_bits(uint8_t value, uint8_t count);

#endif
