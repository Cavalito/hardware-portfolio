/* Limites de corrente, freio e temperatura: sem acesso a hardware. */
#ifndef LIMITS_H
#define LIMITS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float heat;        /* integral de i2 acima do valor contínuo, em A2 s */
    bool peak_used;
} current_budget_t;

/* Corrente máxima agora: 20 A por até 2 s, depois 10 A até esfriar. */
float limits_phase_current(current_budget_t *b, float current, float dt);

/* Fator de 0 a 1 para a corrente que freia, conforme o barramento sobe. */
float limits_regen(float vbus);

/* Ajusta, a cada 1 ms, a corrente de fase máxima para a entrada não passar de 8 A.
   Usa a corrente estimada e filtrada: com valores instantâneos a malha oscila. */
float limits_input(float limit, float input_current);

typedef struct {
    float energy;      /* J acumulados no resistor */
    bool on;
    bool blocked;      /* passou da energia; espera esfriar */
} brake_t;
bool limits_brake(brake_t *b, float vbus, float dt);

/* VDDA dividido por 3,3 V, pela leitura de VREFINT e pela calibração de fábrica. */
float limits_supply(float vrefint, uint16_t factory);

float limits_ntc_celsius(uint16_t raw);      /* NTC de 10k com 10k para VDDA */
float limits_temperature(float celsius);     /* fator de 0 a 1 */

#endif
