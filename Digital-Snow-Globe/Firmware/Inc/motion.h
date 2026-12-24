/* Do acelerômetro para a neve: eixos da placa, gravidade e detecção de sacudida. */
#ifndef MOTION_H
#define MOTION_H

#include <stdbool.h>
#include <stdint.h>

#define MOTION_SHAKE_MG 700 /* variação que conta como sacudida */
#define MOTION_TILT_MG  120 /* variação que conta como movimento */

typedef struct {
    int32_t slow[3]; /* média lenta da aceleração, em mg x 16 */
    bool primed;
    uint32_t stir;   /* 0 a 255; sobe ao sacudir e cai sozinho */
    int32_t gx, gy;  /* aceleração sentida pela neve, em mg: direita e cima */
    bool moved;
} motion_t;

void motion_init(motion_t *m);
/* x, y, z: leitura do sensor em mg, nos eixos do componente. */
void motion_update(motion_t *m, int32_t x, int32_t y, int32_t z);
/* Sensor sem resposta: gravidade fixa para baixo, sem sacudida. */
void motion_fallback(motion_t *m);
void motion_kick(motion_t *m);

#endif
