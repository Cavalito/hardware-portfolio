#include "view.h"

uint32_t view_index(int32_t x, int32_t y)
{
    /* Linha de baixo: divide SW12 com a penúltima, em colunas que ela não usa. */
    static const uint8_t bottom[5] = {12, 13, 14, 1, 2};
    uint32_t sw = 12U;
    uint32_t cs;
    if (y == 0) {
        cs = bottom[x - 4];
    } else {
        sw = (uint32_t)(SNOW_SIZE - y);
        cs = (uint32_t)(SNOW_SIZE - x);
    }
    return ((sw - 1U) * 16U) + cs - 1U;
}

uint32_t view_convert(const image_t image, uint32_t brightness, uint8_t pwm[VIEW_PWM_COUNT])
{
    uint32_t total = 0U;
    for (uint32_t i = 0U; i < VIEW_PWM_COUNT; i++) {
        pwm[i] = 0U;
    }
    for (int32_t y = 0; y < SNOW_SIZE; y++) {
        for (int32_t x = 0; x < SNOW_SIZE; x++) {
            if (!snow_inside(x, y)) {
                continue;
            }
            const uint32_t v = image[y][x];
            uint32_t p = (((v * v) + v) >> 8) * brightness;
            p = (p + 255U) >> 8; /* qualquer luz pedida acende */
            pwm[view_index(x, y)] = (uint8_t)((p > 255U) ? 255U : p);
            total += (p > 255U) ? 255U : p;
        }
    }
    if (total > VIEW_BUDGET) {
        const uint32_t scale = (VIEW_BUDGET * 256U) / total;
        total = 0U;
        for (uint32_t i = 0U; i < VIEW_PWM_COUNT; i++) {
            pwm[i] = (uint8_t)((pwm[i] * scale) >> 8);
            total += pwm[i];
        }
    }
    return total;
}

void view_clear(image_t image)
{
    for (uint32_t y = 0U; y < (uint32_t)SNOW_SIZE; y++) {
        for (uint32_t x = 0U; x < (uint32_t)SNOW_SIZE; x++) {
            image[y][x] = 0U;
        }
    }
}

void view_battery(image_t image, uint32_t percent, uint32_t phase, bool charging)
{
    view_clear(image);
    /* contorno: colunas 4 a 8, linhas 1 a 10, e o polo em cima */
    for (uint32_t y = 1U; y <= 10U; y++) {
        image[y][4] = 130U;
        image[y][8] = 130U;
    }
    for (uint32_t x = 5U; x <= 7U; x++) {
        image[1][x] = 130U;
        image[10][x] = 130U;
    }
    image[11][6] = 130U;
    /* oito degraus de nível, linhas 2 a 9 */
    const uint32_t level = (percent >= 96U) ? 8U : (percent / 12U);
    for (uint32_t k = 0U; k < 8U; k++) {
        uint8_t v = (k < level) ? 230U : 0U;
        if (charging && (k >= level) && (k <= (level + (phase % (9U - level))))) {
            v = 90U;
        }
        for (uint32_t x = 5U; x <= 7U; x++) {
            image[k + 2U][x] = v;
        }
    }
}

void view_warning(image_t image)
{
    view_clear(image);
    for (uint32_t y = 5U; y <= 10U; y++) {
        image[y][6] = 230U;
    }
    image[2][6] = 230U;
    image[3][6] = 230U;
}
