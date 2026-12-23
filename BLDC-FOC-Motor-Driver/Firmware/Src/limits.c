#include "limits.h"

#include <math.h>

#include "foc.h"
#include "params.h"

float limits_phase_current(current_budget_t *b, float current, float dt)
{
    const float full = (CURRENT_PEAK_A * CURRENT_PEAK_A - CURRENT_CONT_A * CURRENT_CONT_A) * CURRENT_PEAK_S;
    b->heat = foc_clamp(b->heat + (current * current - CURRENT_CONT_A * CURRENT_CONT_A) * dt, 0.0f, full);
    if (b->heat >= full * 0.98f) {
        b->peak_used = true;
    } else if (b->heat < full * 0.1f) {
        b->peak_used = false;
    }
    /* Um pouco abaixo do contínuo, para o acumulado cair. */
    return b->peak_used ? CURRENT_CONT_A * 0.95f : CURRENT_PEAK_A;
}

float limits_regen(float vbus)
{
    return foc_clamp((REGEN_STOP_V - vbus) / (REGEN_STOP_V - REGEN_START_V), 0.0f, 1.0f);
}

float limits_input(float limit, float input_current)
{
    return foc_clamp(limit + INPUT_GAIN * (INPUT_CURRENT_A - input_current), 0.0f, CURRENT_PEAK_A);
}

bool limits_brake(brake_t *b, float vbus, float dt)
{
    if (vbus > BRAKE_ON_V) {
        b->on = true;
    } else if (vbus < BRAKE_OFF_V) {
        b->on = false;
    }
    const bool out = b->on && !b->blocked;
    const float power = (out ? (vbus * vbus / BRAKE_OHM) : 0.0f) - BRAKE_WATT;
    b->energy = foc_clamp(b->energy + power * dt, 0.0f, BRAKE_JOULE);
    if (b->energy >= BRAKE_JOULE) {
        b->blocked = true;
    } else if (b->energy < (0.5f * BRAKE_JOULE)) {
        b->blocked = false;
    }
    return out && !b->blocked;
}

float limits_supply(float vrefint, uint16_t factory)
{
    /* O datasheet dá de 1614 a 1682 contagens; fora disso não há calibração. */
    if ((factory < 1600U) || (factory > 1700U) || (vrefint < 1.0f)) {
        return 1.0f;
    }
    return foc_clamp((3.0f / 3.3f) * (float)factory / vrefint, 0.93f, 1.07f);
}

float limits_ntc_celsius(uint16_t raw)
{
    if (raw < 8U) {
        return 200.0f;                       /* curto: trata como quente */
    }
    if (raw > 4088U) {
        return -100.0f;                      /* aberto */
    }
    const float ratio = (float)raw / (4096.0f - (float)raw);
    return 1.0f / (1.0f / 298.15f + logf(ratio) * (1.0f / NTC_BETA)) - 273.15f;
}

float limits_temperature(float celsius)
{
    return foc_clamp((TEMP_TRIP_C - celsius) / (TEMP_TRIP_C - TEMP_DERATE_C), 0.0f, 1.0f);
}
