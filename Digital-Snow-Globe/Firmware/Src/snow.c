#include "snow.h"

#define GRAVITY_GAIN 290L    /* mg para Q16 por passo, depois de >> 10 */
#define DRAG_SHIFT   4U      /* com 1 g a queda estabiliza perto de 3,5 células por segundo */
#define SPEED_MAX    52000L  /* menos de uma célula por passo: ninguém atravessa outro floco */
#define HALF         (SNOW_ONE / 2L)

/* Meia largura de cada linha do círculo: x² + y² <= 41 */
static const int8_t half_width[SNOW_SIZE] = {2, 4, 5, 5, 6, 6, 6, 6, 6, 5, 5, 4, 2};

/* Oito direções, no sentido anti-horário a partir da direita */
static const int8_t dir_x[8] = {1, 1, 0, -1, -1, -1, 0, 1};
static const int8_t dir_y[8] = {0, 1, 1, 1, 0, -1, -1, -1};

bool snow_inside(int32_t x, int32_t y)
{
    if ((y < 0) || (y >= SNOW_SIZE)) {
        return false;
    }
    const int32_t dx = x - (SNOW_SIZE / 2);
    return (dx <= half_width[y]) && (dx >= -half_width[y]);
}

static uint32_t next_random(snow_t *s)
{
    uint32_t r = s->random;
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    s->random = r;
    return r;
}

/* Sorteio entre -range e +range */
static int32_t spread(snow_t *s, int32_t range)
{
    const int32_t r = (int32_t)(next_random(s) >> 16) - 32768;
    return (int32_t)((r * (range >> 4)) >> 11);
}

static int32_t clamp(int32_t v, int32_t limit)
{
    return (v > limit) ? limit : ((v < -limit) ? -limit : v);
}

static int32_t magnitude(int32_t v)
{
    return (v < 0) ? -v : v;
}

static bool is_free(const snow_t *s, int32_t x, int32_t y)
{
    return snow_inside(x, y) && (s->taken[y][x] == 0U);
}

static void occupy(snow_t *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    s->taken[y0][x0] = 0U;
    s->taken[y1][x1] = 1U;
}

void snow_init(snow_t *s, uint32_t seed)
{
    s->random = (seed != 0U) ? seed : 0x5EEDU;
    s->moving = 0U;
    for (int32_t y = 0; y < SNOW_SIZE; y++) {
        for (int32_t x = 0; x < SNOW_SIZE; x++) {
            s->taken[y][x] = 0U;
        }
    }
    for (uint32_t i = 0U; i < SNOW_FLAKES;) {
        const uint32_t r = next_random(s);
        const int32_t x = (int32_t)((r >> 8) % (uint32_t)SNOW_SIZE);
        const int32_t y = (int32_t)((r >> 20) % (uint32_t)SNOW_SIZE);
        if (is_free(s, x, y)) {
            s->taken[y][x] = 1U;
            s->flake[i] = (flake_t){(x * SNOW_ONE) + HALF, (y * SNOW_ONE) + HALF, 0, 0};
            i++;
        }
    }
}

/* Direção da gravidade entre as oito. O sorteio entre as duas mais próximas
   faz a superfície da neve acompanhar qualquer ângulo, e não só múltiplos de 45°. */
static int32_t fall_direction(snow_t *s, int32_t gx, int32_t gy)
{
    const int32_t ax = magnitude(gx);
    const int32_t ay = magnitude(gy);
    const int32_t big = (ax > ay) ? ax : ay;
    const int32_t small = (ax > ay) ? ay : ax;
    if (big < 120) {
        return -1; /* deitado: nada escorrega */
    }
    const bool diagonal = (small * 256) > (big * (int32_t)(next_random(s) >> 24));
    int32_t dx = (gx > 0) ? 1 : -1;
    int32_t dy = (gy > 0) ? 1 : -1;
    if (!diagonal) {
        if (ax > ay) {
            dy = 0;
        } else {
            dx = 0;
        }
    }
    for (int32_t d = 0; d < 8; d++) {
        if ((dir_x[d] == dx) && (dir_y[d] == dy)) {
            return d;
        }
    }
    return -1;
}

static void step_to(snow_t *s, flake_t *f, int32_t cx, int32_t cy, int32_t d)
{
    const int32_t nx = cx + dir_x[d];
    const int32_t ny = cy + dir_y[d];
    occupy(s, cx, cy, nx, ny);
    /* entra na célula nova pelo lado de onde veio, para a luz não saltar */
    f->x = (nx * SNOW_ONE) + HALF - (dir_x[d] * (HALF - 1L));
    f->y = (ny * SNOW_ONE) + HALF - (dir_y[d] * (HALF - 1L));
    f->vx = dir_x[d] * (SNOW_ONE / 8L);
    f->vy = dir_y[d] * (SNOW_ONE / 8L);
}

/* Andando em nível a partir de (cx, cy), há perto um lugar livre e mais baixo? */
static bool leads_down(const snow_t *s, int32_t cx, int32_t cy, int32_t side, int32_t down, int32_t gx, int32_t gy)
{
    int32_t x = cx;
    int32_t y = cy;
    for (uint32_t n = 0U; n < 6U; n++) {
        x += dir_x[side];
        y += dir_y[side];
        if (!is_free(s, x, y)) {
            return false;
        }
        for (int32_t k = 7; k <= 9; k++) {
            const int32_t qx = x + dir_x[(down + k) & 7];
            const int32_t qy = y + dir_y[(down + k) & 7];
            if (is_free(s, qx, qy) && ((((qx - cx) * gx) + ((qy - cy) * gy)) > 0)) {
                return true;
            }
        }
    }
    return false;
}

/* Floco apoiado: escorrega para um dos lados se houver lugar mais baixo. */
static bool slide(snow_t *s, flake_t *f, int32_t cx, int32_t cy, int32_t down, int32_t gx, int32_t gy)
{
    if (down < 0) {
        return false;
    }
    const int32_t side = ((next_random(s) & 0x10000U) != 0U) ? 1 : 7;
    const int32_t order[3] = {down, (down + side) & 7, (down + 8 - side) & 7};
    for (uint32_t k = 0U; k < 3U; k++) {
        if (is_free(s, cx + dir_x[order[k]], cy + dir_y[order[k]])) {
            step_to(s, f, cx, cy, order[k]);
            return true;
        }
    }
    /* sem isso, a neve pararia em escada, com até 45 graus de inclinação */
    for (int32_t k = 0; k < 2; k++) {
        const int32_t level = (down + ((k == 0) ? (2 * side) : (16 - (2 * side)))) & 7;
        if (leads_down(s, cx, cy, level, down, gx, gy)) {
            step_to(s, f, cx, cy, level);
            return true;
        }
    }
    return false;
}

/* Floco assentado: fica no centro da célula, com a luz firme, e escorrega sem pressa. */
static void settle(snow_t *s, flake_t *f, int32_t down, int32_t gx, int32_t gy)
{
    const int32_t cx = f->x >> 16;
    const int32_t cy = f->y >> 16;
    if (((next_random(s) & 0x30000U) == 0U) && slide(s, f, cx, cy, down, gx, gy)) {
        s->moving++;
        return;
    }
    f->vx = 0;
    f->vy = 0;
    f->x += ((cx * SNOW_ONE) + HALF - f->x) / 4;
    f->y += ((cy * SNOW_ONE) + HALF - f->y) / 4;
}

static void move(snow_t *s, flake_t *f, int32_t down, bool x_first, int32_t gx, int32_t gy)
{
    const int32_t cx = f->x >> 16;
    const int32_t cy = f->y >> 16;
    const int32_t px = f->x + f->vx;
    const int32_t py = f->y + f->vy;
    const int32_t nx = px >> 16;
    const int32_t ny = py >> 16;

    if ((nx == cx) && (ny == cy)) {
        f->x = px;
        f->y = py;
        return;
    }
    if (is_free(s, nx, ny)) {
        occupy(s, cx, cy, nx, ny);
        f->x = px;
        f->y = py;
        s->moving++;
        return;
    }
    if ((nx != cx) && (ny != cy)) {
        /* na diagonal, tenta um eixo de cada vez */
        for (uint32_t k = 0U; k < 2U; k++) {
            const bool along_x = (k == 0U) == x_first;
            if (along_x && is_free(s, nx, cy)) {
                occupy(s, cx, cy, nx, cy);
                f->x = px;
                f->vy = -(f->vy >> 2);
                s->moving++;
                return;
            }
            if (!along_x && is_free(s, cx, ny)) {
                occupy(s, cx, cy, cx, ny);
                f->y = py;
                f->vx = -(f->vx >> 2);
                s->moving++;
                return;
            }
        }
    }
    if (slide(s, f, cx, cy, down, gx, gy)) {
        s->moving++;
        return;
    }
    /* sem saída: perde velocidade e se acomoda no centro da célula */
    f->vx = -(f->vx >> 2);
    f->vy = -(f->vy >> 2);
    f->x += ((cx * SNOW_ONE) + HALF - f->x) >> 2;
    f->y += ((cy * SNOW_ONE) + HALF - f->y) >> 2;
}

void snow_step(snow_t *s, int32_t gx, int32_t gy, uint32_t stir)
{
    /* a água em redemoinho sustenta a neve: agitada, ela pesa menos */
    const int32_t gain = (GRAVITY_GAIN * (320L - (int32_t)stir)) / 320L;
    const int32_t ax = (clamp(gx, 4000) * gain) >> 10;
    const int32_t ay = (clamp(gy, 4000) * gain) >> 10;
    const bool x_first = magnitude(gx) > magnitude(gy);
    const int32_t kick = (int32_t)stir * 120L;
    const uint32_t start = next_random(s) % SNOW_FLAKES;

    s->moving = 0U;
    for (uint32_t n = 0U; n < SNOW_FLAKES; n++) {
        /* começa por um floco sorteado para nenhum ter sempre a preferência */
        const uint32_t i = ((start + n) < SNOW_FLAKES) ? (start + n) : (start + n - SNOW_FLAKES);
        flake_t *f = &s->flake[i];
        const int32_t down = fall_direction(s, gx, gy);
        /* vento leve só para quem está no ar */
        const bool airborne = (down >= 0) && is_free(s, (f->x >> 16) + dir_x[down], (f->y >> 16) + dir_y[down]);
        if (!airborne && (down >= 0) && (stir < 20U)) {
            settle(s, f, down, gx, gy);
            continue;
        }
        const int32_t noise = kick + (airborne ? 700L : 0L);

        f->vx = clamp(f->vx + ax + spread(s, noise) - (f->vx >> DRAG_SHIFT), SPEED_MAX);
        f->vy = clamp(f->vy + ay + spread(s, noise) - (f->vy >> DRAG_SHIFT), SPEED_MAX);
        /* agitada, quem bate em outro floco volta em vez de escorregar para baixo */
        const bool calm = (next_random(s) >> 24) >= stir;
        move(s, f, calm ? down : -1, x_first, gx, gy);
    }
}

void snow_draw(const snow_t *s, uint8_t out[SNOW_SIZE][SNOW_SIZE])
{
    uint16_t sum[SNOW_SIZE][SNOW_SIZE] = {{0U}};
    for (uint32_t i = 0U; i < SNOW_FLAKES; i++) {
        const flake_t *f = &s->flake[i];
        const int32_t cx = f->x >> 16;
        const int32_t cy = f->y >> 16;
        const int32_t ox = (f->x & 0xFFFF) - HALF; /* desvio do centro da célula */
        const int32_t oy = (f->y & 0xFFFF) - HALF;
        const int32_t sx = (ox < 0) ? -1 : 1;
        const int32_t sy = (oy < 0) ? -1 : 1;
        uint32_t wx = (uint32_t)magnitude(ox) >> 8; /* 0 a 128 */
        uint32_t wy = (uint32_t)magnitude(oy) >> 8;
        /* na borda, a luz que cairia fora fica na própria célula */
        if (!snow_inside(cx + sx, cy)) {
            wx = 0U;
        }
        if (!snow_inside(cx, cy + sy)) {
            wy = 0U;
        }
        const uint32_t w_corner = snow_inside(cx + sx, cy + sy) ? ((wx * wy) >> 8) : 0U;
        const uint32_t w_x = ((wx * 256U) >> 8) - w_corner;
        const uint32_t w_y = ((wy * 256U) >> 8) - w_corner;
        const uint32_t w_c = 256U - w_x - w_y - w_corner;
        sum[cy][cx] = (uint16_t)(sum[cy][cx] + w_c);
        if (w_x != 0U) {
            sum[cy][cx + sx] = (uint16_t)(sum[cy][cx + sx] + w_x);
        }
        if (w_y != 0U) {
            sum[cy + sy][cx] = (uint16_t)(sum[cy + sy][cx] + w_y);
        }
        if (w_corner != 0U) {
            sum[cy + sy][cx + sx] = (uint16_t)(sum[cy + sy][cx + sx] + w_corner);
        }
    }
    for (uint32_t y = 0U; y < (uint32_t)SNOW_SIZE; y++) {
        for (uint32_t x = 0U; x < (uint32_t)SNOW_SIZE; x++) {
            out[y][x] = (sum[y][x] > 255U) ? 255U : (uint8_t)sum[y][x];
        }
    }
}
