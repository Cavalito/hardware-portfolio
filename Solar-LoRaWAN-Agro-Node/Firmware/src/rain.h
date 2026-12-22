/* Pluviometro de bascula no IO2: conta pulsos acordado (interrupcao) e dormindo (wake por nivel baixo).
 * O contador fica na memoria RTC, sobrevive ao deep-sleep (zera so se faltar energia). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void rain_init(bool woke_by_rain);
uint32_t rain_total(void);
/* basculadas ainda nao confirmadas pelo servidor */
uint32_t rain_pending(void);
/* desconta as basculadas que o servidor confirmou; as que cairam durante o envio continuam pendentes */
void rain_commit(uint32_t tips);
/* prepara o wake por GPIO; false se o contato esta preso em 0 (wake desativado neste ciclo) */
bool rain_arm_wakeup(void);
