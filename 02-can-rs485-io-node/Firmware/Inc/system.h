/* Relógio, base de tempo, watchdog e parada segura. */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdbool.h>
#include <stdint.h>

#define SYSTEM_CLOCK_HZ 64000000UL

/* Leva o núcleo a 64 MHz. Devolve false se o cristal falhou e o HSI assumiu. */
bool system_clock_init(void);
uint32_t system_ms(void);
void system_delay_ms(uint32_t ms);

void system_watchdog_start(void);
void system_watchdog_feed(void);
/* Lê e limpa a causa do reset. */
bool system_reset_by_watchdog(void);

/* Desliga as saídas e reinicia. */
_Noreturn void system_fatal(void);

#endif
