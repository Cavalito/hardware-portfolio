#include "ina226.h"
#include "board.h"
#include "convert.h"
#include "i2c.h"

#define ADDRESS        0x40U

#define REG_CONFIG     0x00U
#define REG_SHUNT      0x01U
#define REG_BUS        0x02U
#define REG_MASK       0x06U
#define REG_LIMIT      0x07U
#define REG_MAKER_ID   0xFEU
#define REG_DIE_ID     0xFFU

/* Média de 4, 332 us por conversão, contínuo: um resultado a cada 2,7 ms. */
#define CONFIG_VALUE   0x4297U
#define MASK_SOL       0x8000U
#define MASK_LEN       0x0001U
#define MASK_SETTINGS  0xFC03U /* sem os bits de estado */

static uint16_t programmed_limit;

static bool reg_write(uint8_t reg, uint16_t value)
{
    const uint8_t data[2] = { (uint8_t)(value >> 8), (uint8_t)value };

    return i2c_write(ADDRESS, reg, data, sizeof data);
}

static bool reg_read(uint8_t reg, uint16_t *value)
{
    uint8_t data[2];

    if (!i2c_read_reg(ADDRESS, reg, data, sizeof data)) {
        return false;
    }
    *value = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
    return true;
}

bool ina226_arm(uint32_t trip_ma)
{
    uint16_t maker, die, mask;

    if (!reg_read(REG_MAKER_ID, &maker) || !reg_read(REG_DIE_ID, &die)) {
        return false;
    }
    /* O datasheet atual prevê 2260h e 2261h, conforme a fábrica. */
    if (maker != 0x5449U || (die != 0x2260U && die != 0x2261U)) {
        return false;
    }
    programmed_limit = convert_ina_limit(trip_ma);
    if (programmed_limit == 0U || !reg_write(REG_LIMIT, programmed_limit) ||
        !reg_write(REG_MASK, MASK_SOL | MASK_LEN) || !reg_write(REG_CONFIG, CONFIG_VALUE)) {
        return false;
    }
    /* Esta leitura também solta uma trava antiga. */
    if (!reg_read(REG_MASK, &mask) || (mask & MASK_SETTINGS) != (MASK_SOL | MASK_LEN)) {
        return false;
    }
    board_delay_us(10U);
    return ina226_verify() && board_alert_clear();
}

bool ina226_verify(void)
{
    uint16_t config, limit;

    /* O registrador Mask/Enable fica de fora: lê-lo soltaria a trava. */
    return reg_read(REG_CONFIG, &config) && reg_read(REG_LIMIT, &limit) &&
           config == CONFIG_VALUE && limit == programmed_limit;
}

bool ina226_read(uint32_t *bus_mv, int32_t *current_ma)
{
    uint16_t bus, shunt;

    if (!reg_read(REG_SHUNT, &shunt) || !reg_read(REG_BUS, &bus)) {
        return false;
    }
    *bus_mv = convert_ina_bus_mv(bus);
    *current_ma = convert_ina_current_ma(shunt);
    return true;
}

bool ina226_release_alert(void)
{
    uint16_t mask;

    return reg_read(REG_MASK, &mask);
}
