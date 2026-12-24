/* Física da neve: cada floco ocupa uma célula da matriz e nenhum aparece nem some. */
#ifndef SNOW_H
#define SNOW_H

#include <stdbool.h>
#include <stdint.h>

#define SNOW_SIZE   13  /* matriz de 13 x 13 com os cantos cortados */
#define SNOW_FLAKES 48U
#define SNOW_CELLS  137U
#define SNOW_ONE    65536L /* uma célula, em Q16 */

typedef struct {
    int32_t x, y;   /* posição em Q16; x para a direita, y para cima */
    int32_t vx, vy; /* velocidade em Q16 por passo */
} flake_t;

typedef struct {
    flake_t flake[SNOW_FLAKES];
    uint8_t taken[SNOW_SIZE][SNOW_SIZE]; /* [y][x]: 1 se há floco */
    uint32_t random;
    uint32_t moving; /* flocos que trocaram de célula no último passo */
} snow_t;

bool snow_inside(int32_t x, int32_t y);
void snow_init(snow_t *s, uint32_t seed);
/* Um passo de 20 ms. gx, gy: aceleração sentida pela neve, em mg. stir: 0 a 255, quanto o globo foi agitado. */
void snow_step(snow_t *s, int32_t gx, int32_t gy, uint32_t stir);
/* Brilho de cada célula, 0 a 255. Um floco em movimento divide a luz entre as células vizinhas. */
void snow_draw(const snow_t *s, uint8_t out[SNOW_SIZE][SNOW_SIZE]);

#endif
