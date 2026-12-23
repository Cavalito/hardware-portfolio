#include "config.h"

#define GAIN_TOLERANCE 0.01F
#define CJ_OFFSET_MAX  3.0F

/* Acima disto o problema é de ligação ou de peça, e não de ajuste. */
static const float offset_max[CAL_CHANNELS] = {
    [CH_RTD] = 2.0F, [CH_TC] = 0.2F, [CH_LOOP1] = 0.1F, [CH_LOOP2] = 0.1F};

config_t config_default(void)
{
    config_t c = {.address = 1U, .baud_index = 1U, .rtd = RTD_PT100, .tc = TC_K, .loops = 3U,
                  .average = 1U, .reserved = {0U, 0U}, .cj_offset = 0.0F};
    for (uint32_t i = 0U; i < CAL_CHANNELS; i++) {
        c.cal[i] = (correction_t){.gain = 1.0F, .offset = 0.0F};
    }
    return c;
}

bool config_correction_valid(uint32_t channel, const correction_t *k)
{
    /* Escrito assim para que NaN também seja recusado. */
    return (channel < CAL_CHANNELS) && (k->gain > 1.0F - GAIN_TOLERANCE) &&
           (k->gain < 1.0F + GAIN_TOLERANCE) && (k->offset > -offset_max[channel]) &&
           (k->offset < offset_max[channel]);
}

bool config_valid(const config_t *c)
{
    if ((c->address == 0U) || (c->address > CONFIG_ADDRESS_MAX) ||
        (c->baud_index >= CONFIG_BAUDS) || (c->rtd >= RTD_TYPES) || (c->tc >= TC_TYPES) ||
        (c->loops > 3U) || (c->average == 0U) || (c->average > CONFIG_AVERAGE_MAX)) {
        return false;
    }
    for (uint32_t i = 0U; i < CAL_CHANNELS; i++) {
        if (!config_correction_valid(i, &c->cal[i])) {
            return false;
        }
    }
    return (c->cj_offset >= -CJ_OFFSET_MAX) && (c->cj_offset <= CJ_OFFSET_MAX);
}

uint32_t config_baud(uint32_t index)
{
    static const uint32_t bauds[CONFIG_BAUDS] = {9600U, 19200U, 38400U, 115200U};
    return bauds[(index < CONFIG_BAUDS) ? index : 1U];
}
