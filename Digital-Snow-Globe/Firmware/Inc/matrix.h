/* Matriz de LEDs pelo driver IS31FL3733. */
#ifndef MATRIX_H
#define MATRIX_H

#include <stdbool.h>
#include <stdint.h>

#include "view.h"

/* Liga e configura. Falso se o driver não responder. */
bool matrix_start(void);
bool matrix_show(const uint8_t pwm[VIEW_PWM_COUNT]);
/* Desliga pelo pino SDB: funciona mesmo com o barramento preso. */
void matrix_off(void);

#endif
