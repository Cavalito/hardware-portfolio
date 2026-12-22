#include "cn_payload.h"
#include <string.h>

typedef struct {
    uint8_t *b;
    size_t cap, n;
    bool ovf;
} wr_t;

static void put8(wr_t *w, uint8_t v)
{
    if (w->n < w->cap) w->b[w->n++] = v;
    else w->ovf = true;
}
static void put16(wr_t *w, uint16_t v)
{
    put8(w, (uint8_t)(v >> 8));
    put8(w, (uint8_t)v);
}

size_t cn_payload_encode(const cn_measure_t *m, uint8_t *buf, size_t cap)
{
    wr_t w = {buf, cap, 0, false};
    uint8_t f = 0;
    if (m->sht_ok) f |= CN_F_SHT;
    if (m->soil_ok) f |= CN_F_SOIL;
    if (m->rain_ok) f |= CN_F_RAIN;
    if (m->modbus_ok) f |= CN_F_MODBUS;
    if (m->modbus_tried && !m->modbus_ok) f |= CN_F_MODBUS_FAIL;
    if (m->low_batt) f |= CN_F_LOW_BATT;
    if (m->crit_batt) f |= CN_F_CRIT_BATT;

    put8(&w, CN_PAYLOAD_VERSION);
    put8(&w, f);
    put16(&w, m->vbat_mv);
    if (m->sht_ok) {
        put16(&w, (uint16_t)m->air_temp_c100);
        put16(&w, m->air_rh_c100);
    }
    if (m->soil_ok) {
        put16(&w, m->soil_pct_x10);
        put16(&w, m->soil_mv);
    }
    if (m->rain_ok) {
        uint32_t r = m->rain_um / 10; /* 0,01 mm */
        put16(&w, r > 0xFFFF ? 0xFFFF : (uint16_t)r);
    }
    if (m->modbus_ok) {
        uint8_t n = m->modbus_n > 8 ? 8 : m->modbus_n;
        put8(&w, m->modbus_preset);
        put8(&w, n);
        for (uint8_t i = 0; i < n; i++) put16(&w, m->modbus_regs[i]);
    }
    return w.ovf ? 0 : w.n;
}

size_t cn_status_encode(const cn_status_t *s, uint8_t *buf, size_t cap)
{
    wr_t w = {buf, cap, 0, false};
    put8(&w, s->fw[0]);
    put8(&w, s->fw[1]);
    put8(&w, s->fw[2]);
    put8(&w, s->reset_reason);
    put16(&w, s->interval_min);
    put8(&w, s->subband);
    put8(&w, s->cfg_flags);
    put8(&w, CN_PAYLOAD_VERSION);
    return w.ovf ? 0 : w.n;
}

uint16_t cn_soil_pct_x10(uint16_t mv, uint16_t dry_mv, uint16_t wet_mv)
{
    /* o sensor capacitivo cai de tensao quando molha: dry > wet normalmente */
    int32_t span = (int32_t)dry_mv - (int32_t)wet_mv;
    if (span == 0) return 0;
    int32_t p = ((int32_t)dry_mv - (int32_t)mv) * 1000 / span;
    if (p < 0) p = 0;
    if (p > 1000) p = 1000;
    return (uint16_t)p;
}

static uint16_t rd16(const uint8_t *d) { return (uint16_t)(d[0] << 8 | d[1]); }

unsigned cn_downlink_apply(cn_config_t *c, const uint8_t *d, size_t n)
{
    unsigned act = 0;
    size_t i = 0;
    while (i < n) {
        uint8_t op = d[i++];
        size_t left = n - i;
        switch (op) {
        case 0x01:
            if (left < 2) return act | CN_ACT_ERROR;
            c->interval_min = rd16(d + i);
            i += 2;
            act |= CN_ACT_SAVE;
            break;
        case 0x02:
            act |= CN_ACT_REBOOT;
            break;
        case 0x03:
            if (left < 1) return act | CN_ACT_ERROR;
            c->modbus_en = d[i++] ? 1 : 0;
            act |= CN_ACT_SAVE;
            break;
        case 0x04:
            if (left < 2) return act | CN_ACT_ERROR;
            c->rain_um_per_tip = rd16(d + i);
            i += 2;
            act |= CN_ACT_SAVE;
            break;
        case 0x05:
            act |= CN_ACT_STATUS;
            break;
        case 0x06:
            act |= CN_ACT_REJOIN;
            break;
        case 0x07:
            if (left < 1) return act | CN_ACT_ERROR;
            c->confirmed = d[i++] ? 1 : 0;
            act |= CN_ACT_SAVE | CN_ACT_LORA_CFG;
            break;
        case 0x08:
            if (left < 1) return act | CN_ACT_ERROR;
            c->adr = d[i++] ? 1 : 0;
            act |= CN_ACT_SAVE | CN_ACT_LORA_CFG;
            break;
        case 0x09:
            if (left < 5) return act | CN_ACT_ERROR;
            c->modbus_addr = d[i];
            c->modbus_preset = d[i + 1];
            c->modbus_start = rd16(d + i + 2);
            c->modbus_count = d[i + 4];
            i += 5;
            act |= CN_ACT_SAVE;
            break;
        case 0x0A:
            if (left < 2) return act | CN_ACT_ERROR;
            c->probe_warmup_ms = rd16(d + i);
            i += 2;
            act |= CN_ACT_SAVE;
            break;
        default:
            return act | CN_ACT_ERROR;
        }
    }
    if (act & CN_ACT_SAVE) cn_config_sanitize(c);
    return act;
}
