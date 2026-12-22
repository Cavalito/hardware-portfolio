#include "measure.h"

#define ADC_MAX         4095UL
#define VDDA_NOMINAL_MV 3300UL
#define VDDA_CAL_MV     3000UL
#define DIVIDER         19UL /* (180 k + 10 k) / 10 k */

uint32_t measure_vin_mv(uint16_t vin_raw, uint16_t vref_raw, uint16_t vref_cal)
{
    uint32_t vdda = VDDA_NOMINAL_MV;
    /* 1,182 V a 1,232 V em 3,0 V dão de 1614 a 1682. Fora disso, ou com
       VDDA absurdo, a calibração não é usada. */
    if ((vref_cal >= 1600U) && (vref_cal <= 1700U) && (vref_raw != 0U)) {
        const uint32_t measured = (VDDA_CAL_MV * vref_cal) / vref_raw;
        if ((measured >= 3000U) && (measured <= 3600U)) {
            vdda = measured;
        }
    }
    return (vin_raw * vdda * DIVIDER) / ADC_MAX;
}
