#include "convert.h"

#define ADC_FULL_SCALE  4095U
#define VREFINT_CAL_MV  3000U
#define VBUS_DIVIDER    11U

uint32_t convert_vdda_mv(uint32_t vrefint_raw, uint32_t vrefint_cal)
{
    return (vrefint_raw == 0U) ? 0U : (VREFINT_CAL_MV * vrefint_cal) / vrefint_raw;
}

uint32_t convert_adc_mv(uint32_t raw, uint32_t vdda_mv)
{
    return (raw * vdda_mv) / ADC_FULL_SCALE;
}

uint32_t convert_vbus_mv(uint32_t raw, uint32_t vdda_mv)
{
    return (raw * vdda_mv * VBUS_DIVIDER) / ADC_FULL_SCALE;
}

int32_t convert_ina_current_ma(uint16_t shunt_raw)
{
    /* 2,5 uV / 10 mohm = 0,25 mA por bit, com sinal. */
    return (int32_t)(int16_t)shunt_raw / 4;
}

uint32_t convert_ina_bus_mv(uint16_t bus_raw)
{
    return ((uint32_t)bus_raw * 5U) / 4U;
}

uint16_t convert_ina_limit(uint32_t limit_ma)
{
    uint32_t raw = limit_ma * 4U;

    return (uint16_t)(raw > 0x7FFFU ? 0x7FFFU : raw);
}

uint32_t convert_cc_limit_ma(uint32_t cc_mv)
{
    if (cc_mv > 1230U) {
        return 3000U;
    }
    if (cc_mv > 660U) {
        return 1500U;
    }
    /* Abaixo do menor anúncio também se assume o mínimo. */
    return 500U;
}
