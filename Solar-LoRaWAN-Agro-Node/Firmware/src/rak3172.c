#include "rak3172.h"
#include <string.h>
#include <stdio.h>
#include "board.h"
#include "storage.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_attr.h"

static const char *TAG = "rak3172";
#define RAK_UART UART_NUM_0
#define RAK_LINE_MAX 160

static int s_rssi, s_snr;
static RTC_DATA_ATTR int8_t s_cfm = -1; /* AT+CFM que esta no modulo; -1 = desconhecido */
static cn_rx_t s_pending_rx; /* downlink visto fora de rak_send */
static bool s_has_pending_rx;
static int s_last_evt;      /* evento assincrono visto durante rak_cmd */

bool rak_init(void)
{
    uart_config_t uc = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    if (uart_driver_install(RAK_UART, 1024, 0, 0, NULL, 0) != ESP_OK) return false;
    uart_param_config(RAK_UART, &uc);
    uart_set_pin(RAK_UART, PIN_LORA_TX, PIN_LORA_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_flush_input(RAK_UART);
    /* acorda o modulo (em LPM o primeiro byte so serve para acordar) */
    for (int i = 0; i < 3; i++)
        if (rak_cmd("AT", NULL, 0, 600)) return true;
    ESP_LOGE(TAG, "RAK3172 nao responde");
    return false;
}

/* le uma linha (sem \r\n); devolve o tamanho, -1 em timeout */
static int read_line(char *buf, size_t len, TickType_t deadline)
{
    size_t n = 0;
    while (xTaskGetTickCount() < deadline) {
        uint8_t ch;
        int r = uart_read_bytes(RAK_UART, &ch, 1, pdMS_TO_TICKS(10));
        if (r <= 0) continue;
        if (ch == '\n') {
            buf[n] = 0;
            if (n && buf[n - 1] == '\r') buf[--n] = 0;
            return (int)n;
        }
        if (n + 1 < len) buf[n++] = (char)ch;
    }
    buf[n] = 0;
    return -1;
}

static void note_event(cn_evt_t e, const cn_rx_t *rx)
{
    if (e == CN_EVT_RX || e == CN_EVT_RX_META) {
        s_rssi = rx->rssi;
        s_snr = rx->snr;
    }
    if (e == CN_EVT_RX) {
        s_pending_rx = *rx;
        s_has_pending_rx = true;
    }
    if (e != CN_EVT_NONE && e != CN_EVT_OK && e != CN_EVT_ERROR) s_last_evt = e;
}

static int rak_cmd_once(const char *cmd, char *resp, size_t resp_len, int timeout_ms);

bool rak_cmd(const char *cmd, char *resp, size_t resp_len, int timeout_ms)
{
    /* em LPM o RAK3172 pode perder o inicio do primeiro comando ao acordar: repete uma vez se nao veio nada */
    int r = rak_cmd_once(cmd, resp, resp_len, timeout_ms);
    if (r < 0) r = rak_cmd_once(cmd, resp, resp_len, timeout_ms);
    return r == 1;
}

/* 1 = OK, 0 = ERROR, -1 = sem resposta */
static int rak_cmd_once(const char *cmd, char *resp, size_t resp_len, int timeout_ms)
{
    char line[RAK_LINE_MAX];
    if (resp && resp_len) resp[0] = 0;
    uart_write_bytes(RAK_UART, cmd, strlen(cmd));
    uart_write_bytes(RAK_UART, "\r\n", 2);
    TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(timeout_ms);
    while (1) {
        int n = read_line(line, sizeof(line), deadline);
        if (n < 0) {
            ESP_LOGW(TAG, "%s: sem resposta", cmd);
            return -1;
        }
        if (n == 0) continue;
        cn_rx_t rx = {0};
        rx.rssi = s_rssi;
        rx.snr = s_snr;
        cn_evt_t e = cn_at_classify(line, &rx);
        if (e == CN_EVT_OK) return 1;
        if (e == CN_EVT_ERROR) {
            ESP_LOGW(TAG, "%s -> %s", cmd, line);
            return 0;
        }
        if (e != CN_EVT_NONE) {
            note_event(e, &rx);
            continue;
        }
        if (strcmp(line, cmd) == 0) continue; /* eco */
        if (resp && resp_len) {
            const char *v = line;
            const char *eq = strchr(line, '=');
            if (strncmp(line, "AT+", 3) == 0 && eq) v = eq + 1; /* RUI3 v4: "AT+DEVEUI=..." */
            snprintf(resp, resp_len, "%s", v);
        }
    }
}

bool rak_version(char *out, size_t len) { return rak_cmd("AT+VER=?", out, len, 1000); }

bool rak_get_deveui(uint8_t eui[8])
{
    char r[40];
    return rak_cmd("AT+DEVEUI=?", r, sizeof(r), 1000) && cn_hex_to_bytes(r, eui, 8);
}

static uint32_t lora_hash(const cn_config_t *c, bool join_only)
{
    uint32_t h = 2166136261u;
#define MIX(p, n)                                         \
    for (size_t i = 0; i < (n); i++) {                    \
        h ^= ((const uint8_t *)(p))[i];                   \
        h *= 16777619u;                                   \
    }
    MIX(c->dev_eui, 8);
    MIX(c->join_eui, 8);
    MIX(c->app_key, 16);
    MIX(&c->subband, 1);
    if (join_only) return h ? h : 1;
    MIX(&c->adr, 1);
    MIX(&c->dr, 1);
    MIX(&c->confirmed, 1);
#undef MIX
    return h ? h : 1;
}

bool rak_set_confirmed(bool on)
{
    if (s_cfm == (int8_t)on) return true;
    bool ok = rak_cmd(on ? "AT+CFM=1" : "AT+CFM=0", NULL, 0, 1000);
    s_cfm = ok ? (int8_t)on : -1;
    return ok;
}

int rak_apply_config(const cn_config_t *c, bool force)
{
    uint32_t h = lora_hash(c, false);
    uint32_t hj = lora_hash(c, true);
    if (!force && storage_get_u32("lora_hash", 0) == h) return RAK_CFG_SAME;
    bool rejoin = storage_get_u32("join_hash", 0) != hj; /* chaves ou sub-banda mudaram */
    ESP_LOGI(TAG, "aplicando configuracao LoRaWAN no RAK3172");
    char cmd[80], hex[40];
    bool ok = true;
    ok &= rak_cmd("AT+NWM=1", NULL, 0, 3000); /* LoRaWAN (se mudar, o modulo reinicia) */
    vTaskDelay(pdMS_TO_TICKS(200));
    rak_cmd("AT", NULL, 0, 1000);
    ok &= rak_cmd("AT+BAND=6", NULL, 0, 1000); /* AU915 */
    /* AT+MASK: bit n-1 = sub-banda n (0002 = canais 8-15); 00FF = todos os 72 canais */
    snprintf(cmd, sizeof(cmd), "AT+MASK=%04X", c->subband ? (1u << (c->subband - 1)) : 0x00FFu);
    ok &= rak_cmd(cmd, NULL, 0, 1000);
    ok &= rak_cmd("AT+NJM=1", NULL, 0, 1000); /* OTAA */
    ok &= rak_cmd("AT+CLASS=A", NULL, 0, 1000);
    if (!cn_is_zero(c->dev_eui, 8)) {
        cn_bytes_to_hex(c->dev_eui, 8, hex);
        snprintf(cmd, sizeof(cmd), "AT+DEVEUI=%s", hex);
        ok &= rak_cmd(cmd, NULL, 0, 1000);
    }
    cn_bytes_to_hex(c->join_eui, 8, hex);
    snprintf(cmd, sizeof(cmd), "AT+APPEUI=%s", hex);
    ok &= rak_cmd(cmd, NULL, 0, 1000);
    cn_bytes_to_hex(c->app_key, 16, hex);
    snprintf(cmd, sizeof(cmd), "AT+APPKEY=%s", hex);
    ok &= rak_cmd(cmd, NULL, 0, 1000);
    snprintf(cmd, sizeof(cmd), "AT+ADR=%d", c->adr);
    ok &= rak_cmd(cmd, NULL, 0, 1000);
    snprintf(cmd, sizeof(cmd), "AT+DR=%d", c->dr);
    ok &= rak_cmd(cmd, NULL, 0, 1000);
    s_cfm = -1;
    ok &= rak_set_confirmed(c->confirmed);
    rak_cmd("AT+LPM=1", NULL, 0, 1000); /* sono automatico do modulo entre comandos */
    if (!ok) {
        ESP_LOGE(TAG, "falha ao configurar o RAK3172");
        return RAK_CFG_FAIL;
    }
    storage_set_u32("lora_hash", h);
    storage_set_u32("join_hash", hj);
    return rejoin ? RAK_CFG_REJOIN : RAK_CFG_APPLIED;
}

bool rak_is_joined(void)
{
    char r[16];
    return rak_cmd("AT+NJS=?", r, sizeof(r), 1000) && r[0] == '1';
}

/* espera um dos eventos; devolve o evento ou CN_EVT_NONE em timeout */
static cn_evt_t wait_evt(uint32_t mask, int timeout_ms, cn_rx_t *rx_out)
{
    char line[RAK_LINE_MAX];
    TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(timeout_ms);
    while (1) {
        if (s_last_evt && (mask & (1u << s_last_evt))) {
            cn_evt_t e = (cn_evt_t)s_last_evt;
            s_last_evt = 0;
            return e;
        }
        int n = read_line(line, sizeof(line), deadline);
        if (n < 0) return CN_EVT_NONE;
        if (n == 0) continue;
        ESP_LOGD(TAG, "<- %s", line);
        cn_rx_t rx = {0};
        rx.rssi = s_rssi;
        rx.snr = s_snr;
        cn_evt_t e = cn_at_classify(line, &rx);
        note_event(e, &rx);
        if (e == CN_EVT_RX && rx_out) *rx_out = rx;
        if (e != CN_EVT_NONE && (mask & (1u << e))) {
            s_last_evt = 0;
            return e;
        }
    }
}

bool rak_join(int timeout_ms)
{
    s_last_evt = 0;
    /* JOIN=1 (iniciar) : 0 (sem auto-join) : 8 s entre tentativas : 1 tentativa por chamada */
    if (!rak_cmd("AT+JOIN=1:0:8:1", NULL, 0, 2000)) return false;
    cn_evt_t e = wait_evt((1u << CN_EVT_JOINED) | (1u << CN_EVT_JOIN_FAIL), timeout_ms, NULL);
    ESP_LOGI(TAG, "join: %s", e == CN_EVT_JOINED ? "ok" : "falhou");
    return e == CN_EVT_JOINED;
}

rak_tx_t rak_send(uint8_t port, const uint8_t *data, size_t len, bool confirmed, cn_rx_t *rx, int timeout_ms)
{
    if (rx) memset(rx, 0, sizeof(*rx));
    s_has_pending_rx = false;
    s_last_evt = 0;
    char cmd[16 + 2 * 222];
    char hex[2 * 222 + 1];
    if (len > 222) return RAK_TX_ERROR;
    cn_bytes_to_hex(data, len, hex);
    snprintf(cmd, sizeof(cmd), "AT+SEND=%u:%s", port, hex);
    char r[40];
    if (!rak_cmd(cmd, r, sizeof(r), 3000)) {
        if (!rak_is_joined()) return RAK_TX_NOT_JOINED;
        return RAK_TX_ERROR;
    }
    /* com confirmacao pedida, so TX_DONE nao basta: espera a resposta do servidor */
    uint32_t mask = (1u << CN_EVT_TX_ACK) | (1u << CN_EVT_TX_FAIL);
    if (!confirmed) mask |= 1u << CN_EVT_TX_DONE;
    cn_evt_t e = wait_evt(mask, timeout_ms, rx);
    /* o downlink chega antes do evento final; guarda o que tiver aparecido */
    if (rx && rx->len == 0 && s_has_pending_rx) *rx = s_pending_rx;
    s_has_pending_rx = false;
    if (e == CN_EVT_TX_DONE || e == CN_EVT_TX_ACK) return RAK_TX_OK;
    return confirmed ? RAK_TX_FAIL : (e == CN_EVT_NONE ? RAK_TX_ERROR : RAK_TX_FAIL);
}

void rak_last_link(int *rssi, int *snr)
{
    if (rssi) *rssi = s_rssi;
    if (snr) *snr = s_snr;
}
