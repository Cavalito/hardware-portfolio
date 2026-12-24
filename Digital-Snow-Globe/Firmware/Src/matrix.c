#include "matrix.h"

#include "board.h"
#include "gpio.h"
#include "i2c.h"
#include "system.h"

enum { PAGE_SELECT = 0xFD, PAGE_UNLOCK = 0xFE, UNLOCK_KEY = 0xC5 };
enum { PAGE_SWITCH = 0, PAGE_PWM = 1, PAGE_FUNCTION = 3 };
enum { CONFIGURATION = 0x00, GLOBAL_CURRENT = 0x01, SW_PULL_UP = 0x0F, CS_PULL_DOWN = 0x10, SOFT_RESET = 0x11 };

static bool page(uint8_t number)
{
    return i2c_write_byte(ADDR_MATRIX, (uint8_t)PAGE_UNLOCK, (uint8_t)UNLOCK_KEY)
        && i2c_write_byte(ADDR_MATRIX, (uint8_t)PAGE_SELECT, number);
}

bool matrix_start(void)
{
    static const uint8_t dark[VIEW_PWM_COUNT];
    uint8_t enable[24] = {0U};
    uint8_t dummy = 0U;

    for (int32_t y = 0; y < SNOW_SIZE; y++) {
        for (int32_t x = 0; x < SNOW_SIZE; x++) {
            if (snow_inside(x, y)) {
                const uint32_t i = view_index(x, y);
                enable[i >> 3] = (uint8_t)(enable[i >> 3] | (1U << (i & 7U)));
            }
        }
    }
    gpio_write(GPIOB, LED_SDB_PIN, 1U);
    system_delay_ms(1U);
    return page((uint8_t)PAGE_FUNCTION)
        && i2c_read(ADDR_MATRIX, (uint8_t)SOFT_RESET, &dummy, 1U) /* ler este registrador reinicia o driver */
        && page((uint8_t)PAGE_SWITCH) && i2c_write(ADDR_MATRIX, 0U, enable, sizeof enable)
        && page((uint8_t)PAGE_PWM) && i2c_write(ADDR_MATRIX, 0U, dark, sizeof dark)
        && page((uint8_t)PAGE_FUNCTION)
        && i2c_write_byte(ADDR_MATRIX, (uint8_t)SW_PULL_UP, 7U)   /* 32 kohm: apaga o rastro entre linhas */
        && i2c_write_byte(ADDR_MATRIX, (uint8_t)CS_PULL_DOWN, 7U)
        && i2c_write_byte(ADDR_MATRIX, (uint8_t)GLOBAL_CURRENT, (uint8_t)VIEW_GLOBAL)
        && i2c_write_byte(ADDR_MATRIX, (uint8_t)CONFIGURATION, 1U)
        && page((uint8_t)PAGE_PWM);
}

bool matrix_show(const uint8_t pwm[VIEW_PWM_COUNT])
{
    return i2c_write(ADDR_MATRIX, 0U, pwm, VIEW_PWM_COUNT);
}

void matrix_off(void)
{
    gpio_write(GPIOB, LED_SDB_PIN, 0U);
}
