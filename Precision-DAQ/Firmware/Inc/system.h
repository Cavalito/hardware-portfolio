/* Relógio, base de tempo e watchdog. */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdbool.h>
#include <stdint.h>

#define SYSTEM_CLOCK_HZ 16000000UL

void system_init(void);
uint32_t system_ms(void);
void system_delay_ms(uint32_t ms);

/* Espera (reg & mask) == value por um número limitado de voltas. */
bool system_wait(const volatile uint32_t *reg, uint32_t mask, uint32_t value);

void system_watchdog_start(void);
void system_watchdog_feed(void);
/* Lê e limpa a causa do reset. */
bool system_reset_by_watchdog(void);

_Noreturn void system_reset(void);

#endif
