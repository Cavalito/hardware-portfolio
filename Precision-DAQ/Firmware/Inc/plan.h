/* Sequência de medidas e registradores do ADS124S08 em cada uma. Sem acesso a hardware. */
#ifndef PLAN_H
#define PLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

typedef enum {
    STEP_CJ,
    STEP_TC,
    STEP_TC_DIAG,
    STEP_RTD,
    STEP_RTD_DIAG,
    STEP_LOOP1,
    STEP_LOOP2,
    STEP_AVDD,
    STEP_DVDD,
    STEP_TEMP,
    STEP_COUNT
} step_t;

#define PLAN_FIRST_REG 2U /* INPMUX */
#define PLAN_REGS      8U /* de INPMUX a SYS */

typedef struct {
    uint8_t reg[PLAN_REGS];
    uint8_t time_ms; /* duração nominal, sem a espera programável */
} plan_t;

/* Falso quando a configuração dispensa a medida. */
bool plan_step(step_t step, const config_t *c, plan_t *plan);

/* Ganho da medida principal do RTD. */
uint32_t plan_rtd_gain(uint32_t type);

#endif
