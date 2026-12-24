#include "accel.h"

#include "board.h"
#include "i2c.h"

enum {
    WHO_AM_I = 0x0F, CTRL_REG1 = 0x20, CTRL_REG2 = 0x21, CTRL_REG3 = 0x22, CTRL_REG4 = 0x23,
    REFERENCE = 0x26, OUT_X_L = 0x28, INT1_CFG = 0x30, INT1_THS = 0x32, INT1_DURATION = 0x33,
    AUTO_INCREMENT = 0x80
};

#define DEVICE_ID 0x33U

static bool set(uint8_t reg, uint8_t value)
{
    return i2c_write_byte(ADDR_ACCEL, reg, value);
}

static bool present(void)
{
    uint8_t id = 0U;
    return i2c_read(ADDR_ACCEL, (uint8_t)WHO_AM_I, &id, 1U) && (id == DEVICE_ID);
}

bool accel_start(void)
{
    return present() && set((uint8_t)CTRL_REG3, 0x00U) /* INT1 desligado */
        && set((uint8_t)CTRL_REG2, 0x00U)
        && set((uint8_t)CTRL_REG4, 0x90U)              /* BDU, +-4 g */
        && set((uint8_t)CTRL_REG1, 0x57U);             /* 100 Hz, três eixos */
}

bool accel_read(int32_t mg[3])
{
    uint8_t raw[6];
    if (!i2c_read(ADDR_ACCEL, (uint8_t)OUT_X_L | (uint8_t)AUTO_INCREMENT, raw, 6U)) {
        return false;
    }
    for (uint32_t i = 0U; i < 3U; i++) {
        /* 10 bits alinhados à esquerda, 8 mg por unidade */
        const int16_t v = (int16_t)(uint16_t)(raw[2U * i] | ((uint32_t)raw[(2U * i) + 1U] << 8));
        mg[i] = (v / 64) * 8;
    }
    return true;
}

bool accel_sleep(bool wake_by_motion)
{
    if (!wake_by_motion) {
        return set((uint8_t)CTRL_REG3, 0x00U) && set((uint8_t)CTRL_REG1, 0x00U);
    }
    uint8_t dummy = 0U;
    return present() && set((uint8_t)CTRL_REG1, 0x3FU) /* 25 Hz, 8 bits */
        && set((uint8_t)CTRL_REG2, 0x01U)              /* tira a gravidade antes de comparar */
        && set((uint8_t)CTRL_REG4, 0x90U)
        && set((uint8_t)INT1_THS, 11U)                 /* 11 x 32 mg */
        && set((uint8_t)INT1_DURATION, 0U)
        && i2c_read(ADDR_ACCEL, (uint8_t)REFERENCE, &dummy, 1U)
        && set((uint8_t)INT1_CFG, 0x2AU)               /* X, Y ou Z acima do limite */
        && set((uint8_t)CTRL_REG3, 0x40U);
}
