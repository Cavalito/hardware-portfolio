/* Relógio, base de tempo, watchdog e parada segura. */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdbool.h>
#include <stdint.h>

/* Leva o núcleo a 170 MHz. Devolve false se o cristal falhou e o HSI assumiu. */
bool system_clock_init(void);
uint32_t system_ms(void);
void system_delay_ms(uint32_t ms);      /* alimenta o watchdog */
void system_wait_cycles(uint32_t from, uint32_t cycles);
uint32_t system_cycles(void);
bool system_wait_bits(const volatile uint32_t *reg, uint32_t mask, uint32_t value);

void system_watchdog_start(void);
void system_watchdog_feed(void);
bool system_reset_by_watchdog(void);    /* lê e limpa a causa do reset */

/* Desliga a ponte e reinicia. */
_Noreturn void system_fatal(void);

#endif
