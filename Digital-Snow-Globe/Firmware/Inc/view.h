/* Do desenho de 13 x 13 para os 192 registradores de PWM do driver. */
#ifndef VIEW_H
#define VIEW_H

#include <stdint.h>

#include "snow.h"

#define VIEW_PWM_COUNT 192U

/* Soma máxima de PWM em um quadro. Com 0,98 mA médios por LED em 255
   (corrente global em VIEW_GLOBAL), limita a matriz a 50 mA. */
#define VIEW_GLOBAL   163U
#define VIEW_BUDGET   13000U

typedef uint8_t image_t[SNOW_SIZE][SNOW_SIZE]; /* [y][x], 0 a 255, y para cima */

/* Posição do LED na lista de PWM: linha SW1..SW12, coluna CS1..CS16. */
uint32_t view_index(int32_t x, int32_t y);
/* Aplica brilho (0 a 256), correção de percepção e o limite de corrente. Devolve a soma de PWM. */
uint32_t view_convert(const image_t image, uint32_t brightness, uint8_t pwm[VIEW_PWM_COUNT]);

/* Desenho da bateria; phase anima o enchimento na carga. */
void view_battery(image_t image, uint32_t percent, uint32_t phase, bool charging);
/* Ponto de exclamação: carga bloqueada. */
void view_warning(image_t image);
void view_clear(image_t image);

#endif
