#include "cn_config.h"
#include <string.h>
#include <ctype.h>

void cn_config_defaults(cn_config_t *c)
{
    memset(c, 0, sizeof(*c));
    c->magic = CN_CFG_MAGIC;
    c->version = CN_CFG_VERSION;
    strcpy(c->name, "CampoNode");

    /* dev_eui zero = DevEUI do RAK3172; join_eui zero (padrao TTN);
     * app_key zero = gerada aleatoriamente no primeiro boot (ver main.c) */
    c->subband = 2; /* TTN / maioria dos gateways AU915: canais 8-15 */
    c->adr = 1;
    c->dr = 2;
    c->confirmed = 0;
    c->port = 2;

    c->interval_min = 15;

    c->modbus_en = 1;
    c->modbus_addr = 1;
    c->modbus_preset = CN_PRESET_SOIL7;
    c->modbus_start = 0x0000;
    c->modbus_count = 7;
    c->modbus_baud = 4800;
    c->probe_warmup_ms = 1500;

    c->rain_en = 1;
    c->rain_um_per_tip = 200;

    c->soil_en = 1;
    c->soil_dry_mv = 2400; /* capacitivo v1.2 em 3,3 V no ar (ADC do C3 mede ate ~2,5 V) */
    c->soil_wet_mv = 1000; /* na agua; calibre com "cal dry" e "cal wet" */

    c->low_batt_mv = 3400;
    c->crit_batt_mv = 3200;
}

static uint16_t clamp16(uint16_t v, uint16_t lo, uint16_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool cn_config_sanitize(cn_config_t *c)
{
    cn_config_t o = *c;
    c->magic = CN_CFG_MAGIC;
    c->version = CN_CFG_VERSION;
    c->name[sizeof(c->name) - 1] = 0;
    c->ble_pin[sizeof(c->ble_pin) - 1] = 0;
    if (c->subband > 8) c->subband = 2;
    c->adr = c->adr ? 1 : 0;
    if (c->dr > 6) c->dr = 2;
    c->confirmed = c->confirmed ? 1 : 0;
    if (c->port < 1 || c->port > 223 || c->port == 3 || c->port == 10) c->port = 2;
    c->interval_min = clamp16(c->interval_min, 1, 1440);
    c->modbus_en = c->modbus_en ? 1 : 0;
    if (c->modbus_addr < 1 || c->modbus_addr > 247) c->modbus_addr = 1;
    if (c->modbus_preset > CN_PRESET_SOIL7) c->modbus_preset = CN_PRESET_GENERIC;
    if (c->modbus_count < 1 || c->modbus_count > 8) c->modbus_count = 7;
    if (c->modbus_baud != 2400 && c->modbus_baud != 4800 && c->modbus_baud != 9600 &&
        c->modbus_baud != 19200 && c->modbus_baud != 38400 && c->modbus_baud != 115200)
        c->modbus_baud = 4800;
    c->probe_warmup_ms = clamp16(c->probe_warmup_ms, 100, 10000);
    c->rain_en = c->rain_en ? 1 : 0;
    c->rain_um_per_tip = clamp16(c->rain_um_per_tip, 10, 5000);
    c->soil_en = c->soil_en ? 1 : 0;
    c->soil_dry_mv = clamp16(c->soil_dry_mv, 100, 3300);
    c->soil_wet_mv = clamp16(c->soil_wet_mv, 0, 3300);
    if (c->soil_dry_mv == c->soil_wet_mv) c->soil_wet_mv = c->soil_dry_mv > 1000 ? c->soil_dry_mv - 1000 : 0;
    c->low_batt_mv = clamp16(c->low_batt_mv, 3000, 4200);
    c->crit_batt_mv = clamp16(c->crit_batt_mv, 2900, c->low_batt_mv);
    return memcmp(&o, c, sizeof(o)) != 0;
}

static int hexval(char ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    ch = (char)tolower((unsigned char)ch);
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    return -1;
}

bool cn_hex_to_bytes(const char *hex, uint8_t *out, size_t n)
{
    size_t k = 0;
    int hi = -1;
    for (const char *p = hex; *p; p++) {
        if (*p == ':' || *p == '-' || *p == ' ') continue;
        int v = hexval(*p);
        if (v < 0) return false;
        if (hi < 0) hi = v;
        else {
            if (k >= n) return false;
            out[k++] = (uint8_t)(hi << 4 | v);
            hi = -1;
        }
    }
    return k == n && hi < 0;
}

void cn_bytes_to_hex(const uint8_t *in, size_t n, char *out)
{
    static const char d[] = "0123456789ABCDEF";
    for (size_t i = 0; i < n; i++) {
        out[2 * i] = d[in[i] >> 4];
        out[2 * i + 1] = d[in[i] & 15];
    }
    out[2 * n] = 0;
}

bool cn_is_zero(const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (b[i]) return false;
    return true;
}
