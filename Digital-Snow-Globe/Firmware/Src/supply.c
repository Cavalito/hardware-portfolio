#include "supply.h"

/* Célula LiPo com carga leve: tensão em mV para 0, 10, ... 100 % */
static const uint16_t curve[11] = {3450, 3630, 3690, 3730, 3770, 3810, 3860, 3920, 3990, 4070, 4160};

uint32_t supply_percent(uint32_t mv)
{
    if (mv <= curve[0]) {
        return 0U;
    }
    for (uint32_t i = 1U; i < 11U; i++) {
        if (mv < curve[i]) {
            const uint32_t low = curve[i - 1U];
            return ((i - 1U) * 10U) + (((mv - low) * 10U) / (curve[i] - low));
        }
    }
    return 100U;
}

void supply_init(supply_t *s)
{
    *s = (supply_t){.temp = TEMP_OK};
}

/* Margem de volta de cerca de 2 °C */
static temp_t temperature(temp_t before, uint32_t ts_mv)
{
    const uint32_t cold = (before == TEMP_COLD) ? (SUPPLY_TS_COLD_MV - 130U) : SUPPLY_TS_COLD_MV;
    const uint32_t hot = (before == TEMP_HOT) ? (SUPPLY_TS_HOT_MV + 25U) : SUPPLY_TS_HOT_MV;
    if ((ts_mv > SUPPLY_TS_OPEN_MV) || (ts_mv < SUPPLY_TS_SHORT_MV)) {
        return TEMP_SENSOR;
    }
    if (ts_mv > cold) {
        return TEMP_COLD;
    }
    return (ts_mv < hot) ? TEMP_HOT : TEMP_OK;
}

void supply_blind(supply_t *s, bool usb)
{
    if (usb && !s->usb) {
        s->settle = 5U;
    }
    s->usb = usb;
    s->inhibit = true;
    s->charging = false;
    s->full = false;
}

void supply_update(supply_t *s, uint32_t vbat_mv, uint32_t ts_mv, bool usb, bool chg_active)
{
    if (!s->primed) {
        s->filtered = vbat_mv * 16U;
        s->primed = true;
    }
    s->filtered = s->filtered + vbat_mv - (s->filtered / 16U);
    s->mv = s->filtered / 16U;
    s->percent = supply_percent(s->mv);

    bool measured = false;
    /* o carregador só alimenta o termistor com o USB presente */
    if (usb && !s->usb) {
        s->settle = 5U;
    }
    s->usb = usb;
    if (!usb) {
        s->temp = TEMP_OK;
    } else if (s->settle != 0U) {
        s->settle--;
    } else {
        s->temp = temperature(s->temp, ts_mv);
        measured = true;
    }

    s->over = s->over ? (s->mv > (SUPPLY_OVER_MV - 60U)) : (s->mv > SUPPLY_OVER_MV);
    /* só libera a carga depois de medir a temperatura */
    s->inhibit = usb && (!measured || (s->temp != TEMP_OK) || s->over);
    s->charging = usb && chg_active && !s->inhibit;
    s->full = usb && !chg_active && !s->inhibit && (s->mv > 4100U);

    if (usb) {
        s->low = false;
        s->empty = false;
        s->empty_count = 0U;
        return;
    }
    s->low = s->low ? (s->mv < SUPPLY_RECOVER_MV) : (s->mv < SUPPLY_LOW_MV);
    /* um segundo seguido abaixo do limite, para um pico de corrente não desligar */
    if (vbat_mv < SUPPLY_EMPTY_MV) {
        s->empty_count++;
    } else {
        s->empty_count = 0U;
    }
    if (s->empty_count >= 10U) {
        s->empty = true;
        s->low = true;
    } else if (s->mv > SUPPLY_RECOVER_MV) {
        s->empty = false;
    } else {
        /* mantém */
    }
}
