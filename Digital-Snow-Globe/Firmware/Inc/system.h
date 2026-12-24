/* Relógio, base de tempo, watchdog e modo de baixo consumo. */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdbool.h>
#include <stdint.h>

#define SYSTEM_CLOCK_HZ 16000000UL

void system_init(void);
uint32_t system_ms(void);
void system_delay_ms(uint32_t ms);
/* Dorme até a próxima interrupção. */
void system_idle(void);

/* Espera (reg & mask) == value por um número limitado de voltas. */
bool system_wait(const volatile uint32_t *reg, uint32_t mask, uint32_t value);

void system_watchdog_start(void);
void system_watchdog_feed(void);

/* Stop 1 até um dos pinos pedir ou passarem cerca de 16 s.
   Devolve os pinos da porta A que acordaram, um bit por pino; 0 se foi o tempo. */
uint32_t system_stop(bool button_held);

_Noreturn void system_reset(void);

#endif
