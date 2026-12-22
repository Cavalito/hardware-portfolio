#include "cmd.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "app.h"
#include "storage.h"
#include "sensors.h"
#include "rak3172.h"
#include "hw.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "esp_log.h"

static void put_hex(cJSON *o, const char *k, const uint8_t *b, size_t n)
{
    char h[2 * 16 + 1];
    cn_bytes_to_hex(b, n, h);
    cJSON_AddStringToObject(o, k, h);
}

static void print_json(cJSON *o, char *out, size_t len)
{
    if (!cJSON_PrintPreallocated(o, out, (int)len, false)) snprintf(out, len, "{\"erro\":\"resposta grande demais\"}");
    cJSON_Delete(o);
}

void cmd_config_json(char *out, size_t len, bool show_key)
{
    const cn_config_t *c = &g_app.cfg;
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "name", c->name);
    put_hex(o, "dev_eui", cn_is_zero(c->dev_eui, 8) ? g_app.rak_deveui : c->dev_eui, 8);
    put_hex(o, "join_eui", c->join_eui, 8);
    if (show_key) put_hex(o, "app_key", c->app_key, 16);
    else cJSON_AddStringToObject(o, "app_key", cn_is_zero(c->app_key, 16) ? "" : "********");
    cJSON_AddNumberToObject(o, "subband", c->subband);
    cJSON_AddNumberToObject(o, "adr", c->adr);
    cJSON_AddNumberToObject(o, "dr", c->dr);
    cJSON_AddNumberToObject(o, "confirmed", c->confirmed);
    cJSON_AddNumberToObject(o, "port", c->port);
    cJSON_AddNumberToObject(o, "interval_min", c->interval_min);
    cJSON_AddNumberToObject(o, "modbus_en", c->modbus_en);
    cJSON_AddNumberToObject(o, "modbus_addr", c->modbus_addr);
    cJSON_AddNumberToObject(o, "modbus_preset", c->modbus_preset);
    cJSON_AddNumberToObject(o, "modbus_start", c->modbus_start);
    cJSON_AddNumberToObject(o, "modbus_count", c->modbus_count);
    cJSON_AddNumberToObject(o, "modbus_baud", c->modbus_baud);
    cJSON_AddNumberToObject(o, "probe_warmup_ms", c->probe_warmup_ms);
    cJSON_AddNumberToObject(o, "rain_en", c->rain_en);
    cJSON_AddNumberToObject(o, "rain_mm_per_tip", c->rain_um_per_tip / 1000.0);
    cJSON_AddNumberToObject(o, "soil_en", c->soil_en);
    cJSON_AddNumberToObject(o, "soil_dry_mv", c->soil_dry_mv);
    cJSON_AddNumberToObject(o, "soil_wet_mv", c->soil_wet_mv);
    cJSON_AddNumberToObject(o, "low_batt_mv", c->low_batt_mv);
    cJSON_AddNumberToObject(o, "crit_batt_mv", c->crit_batt_mv);
    cJSON_AddBoolToObject(o, "pin_set", c->ble_pin[0] != 0);
    print_json(o, out, len);
}

void cmd_status_json(char *out, size_t len)
{
    const cn_measure_t *m = &g_app.last;
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "fw", CAMPONODE_FW_VERSION);
    cJSON_AddStringToObject(o, "rak", g_app.rak_ok ? g_app.rak_version : "sem resposta");
    cJSON_AddBoolToObject(o, "joined", g_app.joined);
    cJSON_AddBoolToObject(o, "busy", g_app.busy);
    cJSON_AddNumberToObject(o, "uplinks", g_app.uplinks);
    cJSON_AddNumberToObject(o, "last_tx", g_app.last_tx);
    int rssi, snr;
    rak_last_link(&rssi, &snr);
    cJSON_AddNumberToObject(o, "rssi", rssi);
    cJSON_AddNumberToObject(o, "snr", snr);
    cJSON_AddNumberToObject(o, "vbat_mv", m->vbat_mv);
    if (m->sht_ok) {
        cJSON_AddNumberToObject(o, "air_temp_c", m->air_temp_c100 / 100.0);
        cJSON_AddNumberToObject(o, "air_rh", m->air_rh_c100 / 100.0);
    }
    if (m->soil_ok) {
        cJSON_AddNumberToObject(o, "soil_pct", m->soil_pct_x10 / 10.0);
        cJSON_AddNumberToObject(o, "soil_mv", m->soil_mv);
    }
    if (m->rain_ok) cJSON_AddNumberToObject(o, "rain_mm", m->rain_um / 1000.0);
    if (m->modbus_tried) {
        cJSON_AddBoolToObject(o, "probe_ok", m->modbus_ok);
        if (m->modbus_ok) {
            cJSON *a = cJSON_AddArrayToObject(o, "probe_regs");
            for (int i = 0; i < m->modbus_n; i++) cJSON_AddItemToArray(a, cJSON_CreateNumber(m->modbus_regs[i]));
        }
    }
    print_json(o, out, len);
}

static bool get_num(cJSON *o, const char *k, double lo, double hi, double *v, char *msg, size_t ml)
{
    cJSON *it = cJSON_GetObjectItemCaseSensitive(o, k);
    if (!it) return false;
    if (!cJSON_IsNumber(it) || it->valuedouble < lo || it->valuedouble > hi) {
        snprintf(msg, ml, "%s fora da faixa (%g..%g)", k, lo, hi);
        return false;
    }
    *v = it->valuedouble;
    return true;
}

static bool get_hex(cJSON *o, const char *k, uint8_t *dst, size_t n, char *msg, size_t ml, bool *bad)
{
    cJSON *it = cJSON_GetObjectItemCaseSensitive(o, k);
    if (!it) return false;
    if (cJSON_IsString(it) && strcmp(it->valuestring, "********") == 0) return false; /* mascara: sem mudanca */
    uint8_t tmp[16];
    if (!cJSON_IsString(it) || !cn_hex_to_bytes(it->valuestring, tmp, n)) {
        snprintf(msg, ml, "%s precisa de %u bytes em hexadecimal", k, (unsigned)n);
        *bad = true;
        return false;
    }
    memcpy(dst, tmp, n);
    return true;
}

bool cmd_config_apply_json(const char *json, char *msg, size_t ml)
{
    cJSON *o = cJSON_Parse(json);
    if (!o || !cJSON_IsObject(o)) {
        snprintf(msg, ml, "JSON invalido");
        cJSON_Delete(o);
        return false;
    }
    cn_config_t c = g_app.cfg;
    double v;
    bool bad = false;
    msg[0] = 0;
    cJSON *it = cJSON_GetObjectItemCaseSensitive(o, "name");
    if (cJSON_IsString(it)) snprintf(c.name, sizeof(c.name), "%s", it->valuestring);
    it = cJSON_GetObjectItemCaseSensitive(o, "ble_pin");
    if (cJSON_IsString(it)) snprintf(c.ble_pin, sizeof(c.ble_pin), "%s", it->valuestring);
    get_hex(o, "dev_eui", c.dev_eui, 8, msg, ml, &bad);
    get_hex(o, "join_eui", c.join_eui, 8, msg, ml, &bad);
    get_hex(o, "app_key", c.app_key, 16, msg, ml, &bad);
#define NUM(key, lo, hi, field)                                     \
    if (get_num(o, key, lo, hi, &v, msg, ml)) c.field = (typeof(c.field))v; \
    else if (msg[0]) bad = true;
    NUM("subband", 0, 8, subband);
    NUM("adr", 0, 1, adr);
    NUM("dr", 0, 6, dr);
    NUM("confirmed", 0, 1, confirmed);
    NUM("port", 1, 223, port);
    NUM("interval_min", 1, 1440, interval_min);
    NUM("modbus_en", 0, 1, modbus_en);
    NUM("modbus_addr", 1, 247, modbus_addr);
    NUM("modbus_preset", 0, 1, modbus_preset);
    NUM("modbus_start", 0, 65535, modbus_start);
    NUM("modbus_count", 1, 8, modbus_count);
    NUM("modbus_baud", 1200, 115200, modbus_baud);
    NUM("probe_warmup_ms", 100, 10000, probe_warmup_ms);
    NUM("rain_en", 0, 1, rain_en);
    NUM("soil_en", 0, 1, soil_en);
    NUM("soil_dry_mv", 0, 3300, soil_dry_mv);
    NUM("soil_wet_mv", 0, 3300, soil_wet_mv);
    NUM("low_batt_mv", 3000, 4200, low_batt_mv);
    NUM("crit_batt_mv", 2900, 4200, crit_batt_mv);
#undef NUM
    if (get_num(o, "rain_mm_per_tip", 0.01, 5.0, &v, msg, ml)) c.rain_um_per_tip = (uint16_t)(v * 1000.0 + 0.5);
    else if (msg[0]) bad = true;
    cJSON_Delete(o);
    if (bad) return false;
    cn_config_sanitize(&c);
    g_app.cfg = c;
    app_config_changed();
    snprintf(msg, ml, "ok");
    return true;
}

static const char *HELP =
    "status | config | set {json} | measure | send | join | keys | cal dry|wet | i2c | reboot | factory | auth <pin>";

bool cmd_exec(const char *line, char *out, size_t len, bool *authed)
{
    while (*line == ' ') line++;
    char word[16] = {0};
    sscanf(line, "%15s", word);
    const char *arg = line + strlen(word);
    while (*arg == ' ') arg++;
    bool need_auth = g_app.cfg.ble_pin[0] && !*authed;

    if (!strcmp(word, "help") || !word[0]) {
        snprintf(out, len, "%s", HELP);
        return true;
    }
    if (!strcmp(word, "auth")) {
        *authed = !g_app.cfg.ble_pin[0] || strcmp(arg, g_app.cfg.ble_pin) == 0;
        snprintf(out, len, *authed ? "ok" : "PIN errado");
        return *authed;
    }
    if (!strcmp(word, "status")) {
        cmd_status_json(out, len);
        return true;
    }
    if (!strcmp(word, "config")) {
        cmd_config_json(out, len, false);
        return true;
    }
    if (need_auth) {
        snprintf(out, len, "envie 'auth <pin>' primeiro");
        return false;
    }
    app_extend_window(5 * 60 * 1000);
    if (!strcmp(word, "set")) return cmd_config_apply_json(arg, out, len);
    if (!strcmp(word, "keys")) {
        cmd_config_json(out, len, true);
        return true;
    }
    if (!strcmp(word, "measure")) {
        g_app.request_measure = true;
        snprintf(out, len, "medindo (veja 'status' em alguns segundos)");
        return true;
    }
    if (!strcmp(word, "send")) {
        g_app.request_send = true; /* o loop principal faz join (se preciso), mede e transmite */
        snprintf(out, len, "medindo e transmitindo");
        return true;
    }
    if (!strcmp(word, "join")) {
        g_app.request_join = true;
        snprintf(out, len, "join agendado");
        return true;
    }
    if (!strcmp(word, "cal")) { /* cal dry | cal wet : grava a leitura atual do sensor de solo */
        bool dry = !strcmp(arg, "dry") || !strcmp(arg, "seco");
        bool wet = !strcmp(arg, "wet") || !strcmp(arg, "molhado");
        if (!dry && !wet) {
            snprintf(out, len, "use: cal dry (sensor no ar) | cal wet (sensor na agua)");
            return false;
        }
        hw_sens_power(true);
        vTaskDelay(pdMS_TO_TICKS(500));
        uint16_t mv = hw_soil_mv();
        hw_sens_power(false);
        if (dry) g_app.cfg.soil_dry_mv = mv;
        else g_app.cfg.soil_wet_mv = mv;
        cn_config_sanitize(&g_app.cfg);
        app_config_changed();
        snprintf(out, len, "solo %s = %u mV gravado", dry ? "seco" : "molhado", mv);
        return true;
    }
    if (!strcmp(word, "i2c")) {
        uint8_t a[16];
        int n = i2c_scan(a, 16);
        int k = snprintf(out, len, "%d dispositivo(s):", n);
        for (int i = 0; i < n && k < (int)len; i++) k += snprintf(out + k, len - k, " 0x%02X", a[i]);
        return true;
    }
    if (!strcmp(word, "reboot")) {
        g_app.request_reboot = true;
        snprintf(out, len, "reiniciando");
        return true;
    }
    if (!strcmp(word, "factory")) {
        storage_factory_reset();
        g_app.request_reboot = true;
        snprintf(out, len, "configuracao de fabrica restaurada, reiniciando");
        return true;
    }
    snprintf(out, len, "comando desconhecido. %s", HELP);
    return false;
}
