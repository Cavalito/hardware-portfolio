/* Ciclo de medicao e transmissao */
#include "app.h"
#include <string.h>
#include <stdio.h>
#include "hw.h"
#include "rain.h"
#include "sensors.h"
#include "storage.h"
#include "rak3172.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"

static const char *TAG = "app";
app_state_t g_app = {.last_tx = -1};

void app_measure(cn_measure_t *m)
{
    const cn_config_t *c = &g_app.cfg;
    memset(m, 0, sizeof(*m));

    m->vbat_mv = hw_vbat_mv();
    m->low_batt = m->vbat_mv < c->low_batt_mv;
    m->crit_batt = m->vbat_mv < c->crit_batt_mv;

    m->sht_ok = sht40_read(&m->air_temp_c100, &m->air_rh_c100);

    bool want_probe = c->modbus_en && !m->low_batt;
    if (c->soil_en || want_probe) {
        hw_sens_power(true);
        if (want_probe) hw_boost_power(true);
        vTaskDelay(pdMS_TO_TICKS(want_probe ? c->probe_warmup_ms : 300));
        if (c->soil_en) {
            m->soil_mv = hw_soil_mv();
            /* saida do sensor < 50 mV = desconectado */
            m->soil_ok = m->soil_mv > 50;
            if (m->soil_ok) m->soil_pct_x10 = cn_soil_pct_x10(m->soil_mv, c->soil_dry_mv, c->soil_wet_mv);
        }
        if (want_probe) {
            m->modbus_tried = true;
            m->modbus_preset = c->modbus_preset;
            m->modbus_n = c->modbus_count;
            m->modbus_ok = modbus_read(c->modbus_baud, c->modbus_addr, c->modbus_start, c->modbus_count, m->modbus_regs);
        }
        hw_rs485_hiz();
        hw_boost_power(false);
        hw_sens_power(false);
    }

    if (c->rain_en) {
        m->rain_ok = true;
        m->rain_tips = rain_pending();
        m->rain_um = m->rain_tips * (uint32_t)c->rain_um_per_tip;
    }
    ESP_LOGI(TAG, "bat %u mV | ar %s %.2f C %.2f %% | solo %s %.1f %% (%u mV) | chuva %.2f mm | sonda %s",
             m->vbat_mv, m->sht_ok ? "ok" : "--", m->air_temp_c100 / 100.0, m->air_rh_c100 / 100.0,
             m->soil_ok ? "ok" : "--", m->soil_pct_x10 / 10.0, m->soil_mv, m->rain_um / 1000.0,
             !m->modbus_tried ? "desligada" : (m->modbus_ok ? "ok" : "FALHOU"));
}

void app_apply_lora(bool force)
{
    g_app.request_lora_cfg = false;
    if (!g_app.rak_ok) return;
    if (rak_apply_config(&g_app.cfg, force) == RAK_CFG_REJOIN) g_app.request_join = true;
}

bool app_ensure_joined(int timeout_ms)
{
    if (!g_app.rak_ok) return false;
    if (g_app.request_lora_cfg) app_apply_lora(false);
    bool force = g_app.request_join;
    g_app.request_join = false;
    g_app.joined = !force && rak_is_joined();
    if (!g_app.joined) {
        hw_led(true);
        g_app.joined = rak_join(timeout_ms);
        hw_led(false);
    }
    return g_app.joined;
}

static void send_status(void)
{
    cn_status_t s = {0};
    unsigned a = 0, b = 0, d = 0;
    sscanf(CAMPONODE_FW_VERSION, "%u.%u.%u", &a, &b, &d);
    s.fw[0] = (uint8_t)a;
    s.fw[1] = (uint8_t)b;
    s.fw[2] = (uint8_t)d;
    s.reset_reason = (uint8_t)esp_reset_reason();
    s.interval_min = g_app.cfg.interval_min;
    s.subband = g_app.cfg.subband;
    s.cfg_flags = (g_app.cfg.modbus_en ? 1 : 0) | (g_app.cfg.rain_en ? 2 : 0) | (g_app.cfg.soil_en ? 4 : 0) |
                  (g_app.cfg.adr ? 8 : 0) | (g_app.cfg.confirmed ? 16 : 0);
    uint8_t buf[16];
    size_t n = cn_status_encode(&s, buf, sizeof(buf));
    cn_rx_t rx;
    rak_send(CN_PORT_STATUS, buf, n, false, &rx, 12000);
}

static void handle_downlink(const cn_rx_t *rx)
{
    if (rx->len == 0) return;
    ESP_LOGI(TAG, "downlink porta %d, %u bytes (RSSI %d, SNR %d)", rx->port, (unsigned)rx->len, rx->rssi, rx->snr);
    if (rx->port != CN_PORT_CMD) return;
    unsigned act = cn_downlink_apply(&g_app.cfg, rx->data, rx->len);
    if (act & CN_ACT_ERROR) ESP_LOGW(TAG, "downlink com comando invalido (aplicado ate o erro)");
    if (act & CN_ACT_SAVE) storage_save(&g_app.cfg);
    if (act & CN_ACT_LORA_CFG) app_apply_lora(false);
    if (act & CN_ACT_STATUS) g_app.request_status = true;
    if (act & CN_ACT_REJOIN) {
        g_app.joined = false;
        g_app.request_join = true;
    }
    if (act & CN_ACT_REBOOT) g_app.request_reboot = true;
}

void app_cycle(bool send_status_first)
{
    g_app.busy = true;
    cn_measure_t m;
    app_measure(&m);
    g_app.last = m;

    if (app_ensure_joined(30000)) {
        if (send_status_first || g_app.request_status) {
            g_app.request_status = false;
            send_status();
        }
        uint8_t buf[64];
        size_t n = cn_payload_encode(&m, buf, sizeof(buf));
        cn_rx_t rx;
        /* com chuva a entregar, pede confirmacao mesmo que ela esteja desligada na configuracao */
        bool ack = g_app.cfg.confirmed || m.rain_tips;
        if (!rak_set_confirmed(ack)) ack = false; /* sem garantia: envia, mas guarda a chuva */
        rak_tx_t r = rak_send(g_app.cfg.port, buf, n, ack, &rx, 15000);
        g_app.last_tx = r;
        if (r == RAK_TX_OK) {
            g_app.uplinks++;
            if (ack) rain_commit(m.rain_tips); /* chuva entregue */
            hw_led_blink(1, 40, 0);
        } else if (r == RAK_TX_NOT_JOINED) {
            g_app.joined = false;
        }
        ESP_LOGI(TAG, "uplink %u bytes: %s", (unsigned)n,
                 r == RAK_TX_OK ? "ok" : r == RAK_TX_NOT_JOINED ? "sem rede" : ack ? "sem confirmacao" : "falhou");
        handle_downlink(&rx);
        if (g_app.request_join) app_ensure_joined(30000); /* downlink pediu rejoin */
        if (g_app.request_status && g_app.joined) {
            g_app.request_status = false;
            send_status();
        }
    } else {
        ESP_LOGW(TAG, "sem join; a chuva fica acumulada para o proximo envio");
    }
    g_app.busy = false;
}

void app_config_changed(void)
{
    storage_save(&g_app.cfg);
    g_app.request_lora_cfg = true; /* aplicado no RAK3172 pelo loop principal (so se mudou) */
}

void app_extend_window(int ms)
{
    int64_t until = esp_timer_get_time() + (int64_t)ms * 1000;
    if (until > g_app.window_until_us) g_app.window_until_us = until;
}
