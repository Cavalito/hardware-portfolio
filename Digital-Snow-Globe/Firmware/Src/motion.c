#include "motion.h"

/* O sensor fica no verso, com o eixo X para baixo e o Y para a esquerda de quem
   olha a frente. Parado, ele lê +1 g no sentido contrário ao da gravidade. A
   neve sente o oposto da leitura:
     direita = -(-Y) = +Y      cima = -(-X) = +X
   Globo em pé: X = -1000 mg, logo a neve sente -1000 mg em "cima", ou seja, cai. */

static int32_t magnitude(int32_t v)
{
    return (v < 0) ? -v : v;
}

void motion_init(motion_t *m)
{
    *m = (motion_t){.gy = -1000};
}

static void decay(motion_t *m)
{
    m->stir = (m->stir > 6U) ? (m->stir - 1U - (m->stir >> 6)) : 0U;
}

void motion_update(motion_t *m, int32_t x, int32_t y, int32_t z)
{
    const int32_t a[3] = {x, y, z};
    int32_t change = 0;
    for (uint32_t i = 0U; i < 3U; i++) {
        if (!m->primed) {
            m->slow[i] = a[i] * 16;
        }
        change += magnitude(a[i] - (m->slow[i] / 16));
        m->slow[i] += a[i] - (m->slow[i] / 16);
    }
    m->primed = true;
    decay(m);
    if (change > MOTION_SHAKE_MG) {
        const uint32_t up = m->stir + ((uint32_t)(change - MOTION_SHAKE_MG) >> 5) + 8U;
        m->stir = (up > 255U) ? 255U : up;
    }
    m->moved = change > MOTION_TILT_MG;
    m->gx = y;
    m->gy = x;
}

void motion_fallback(motion_t *m)
{
    decay(m);
    m->primed = false;
    m->moved = false;
    m->gx = 0;
    m->gy = -1000;
}

void motion_kick(motion_t *m)
{
    m->stir = 255U;
}
