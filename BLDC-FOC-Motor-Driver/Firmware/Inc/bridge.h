/* Ponte: pinos, TIM1, ADCs, comparadores e freio. */
#ifndef BRIDGE_H
#define BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#include "foc.h"

typedef struct {
    uint16_t ia, ib, ic, vbus, temp; /* contagens de 12 bits */
} bridge_raw_t;

/* Primeira coisa após o reset: tudo desligado. */
void bridge_pins_init(void);
void bridge_init(void);
bool bridge_adc_init(uint16_t *supply);  /* devolve a primeira leitura de VREFINT */

/* Liga ou desliga os seis MOSFETs. Só liga sem break pendente. */
bool bridge_enable(bool on);
void bridge_set_duty(abc_t duty);
bridge_raw_t bridge_read(void);          /* dentro da interrupção dos ADCs */
void bridge_adc_acknowledge(void);
uint16_t bridge_supply_next(void);       /* última leitura de VREFINT; já pede a próxima */

bool bridge_break_pending(void);
bool bridge_break_clear(void);           /* false se a causa ainda está presente */
void bridge_break_irq_ack(void);
bool bridge_driver_fault(void);          /* nível de nFAULT */

void bridge_brake(bool on);
void bridge_leds(bool run, bool fault);
/* Desliga tudo sem depender de nada mais; usada em falhas graves. */
void bridge_kill(void);

#endif
