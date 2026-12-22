#include "ble.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "app.h"
#include "console.h"

static const char *TAG = "ble";

/* 6e43000X-7a6d-4c4e-8f2b-43616d706f4e (bytes em ordem little-endian) */
#define CN_UUID(x) BLE_UUID128_INIT(0x4e, 0x6f, 0x70, 0x6d, 0x61, 0x43, 0x2b, 0x8f, 0x4e, 0x4c, 0x6d, 0x7a, x, 0x00, 0x43, 0x6e)
static const ble_uuid128_t UUID_SVC = CN_UUID(0x01);
static const ble_uuid128_t UUID_CMD = CN_UUID(0x02);
static const ble_uuid128_t UUID_RESP = CN_UUID(0x03);
static const ble_uuid128_t UUID_OTA_CTL = CN_UUID(0x04);
static const ble_uuid128_t UUID_OTA_DAT = CN_UUID(0x05);

enum { CH_CMD = 1, CH_RESP, CH_OTA_CTL, CH_OTA_DAT };

static uint16_t s_resp_handle;
static uint16_t s_conn = BLE_HS_CONN_HANDLE_NONE;
static bool s_started, s_authed;
static uint8_t s_addr_type;
static char s_name[24];
static char s_last_resp[256];

static esp_ota_handle_t s_ota;
static const esp_partition_t *s_ota_part;
static size_t s_ota_size, s_ota_got;
static bool s_ota_active;

static void advertise(void);

static void notify_text(const char *text)
{
    snprintf(s_last_resp, sizeof(s_last_resp), "%s", text);
    if (s_conn == BLE_HS_CONN_HANDLE_NONE) return;
    size_t len = strlen(text);
    int mtu = ble_att_mtu(s_conn);
    size_t chunk = mtu > 23 ? (size_t)(mtu - 3) : 20;
    /* manda o texto + '\n' final em pedacos do tamanho do MTU */
    size_t total = len + 1, off = 0;
    while (off < total) {
        size_t n = total - off < chunk ? total - off : chunk;
        char buf[512];
        if (n > sizeof(buf)) n = sizeof(buf);
        for (size_t i = 0; i < n; i++) buf[i] = off + i < len ? text[off + i] : '\n';
        struct os_mbuf *om = ble_hs_mbuf_from_flat(buf, (uint16_t)n);
        int rc = om ? ble_gatts_notify_custom(s_conn, s_resp_handle, om) : BLE_HS_ENOMEM;
        if (rc == BLE_HS_ENOMEM) { /* fila cheia: espera e tenta de novo */
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        off += n;
    }
}

static void ota_reply(const char *t)
{
    ESP_LOGI(TAG, "OTA: %s", t);
    notify_text(t);
}

static void ota_abort(void)
{
    if (s_ota_active) esp_ota_abort(s_ota);
    s_ota_active = false;
}

static void ota_ctl(const char *cmd)
{
    char msg[96];
    if (g_app.cfg.ble_pin[0] && !s_authed) {
        ota_reply("ota erro: envie 'auth <pin>' primeiro");
        return;
    }
    if (!strncmp(cmd, "begin", 5)) {
        ota_abort();
        s_ota_size = (size_t)strtoul(cmd + 5, NULL, 10);
        s_ota_part = esp_ota_get_next_update_partition(NULL);
        if (!s_ota_part || s_ota_size == 0 || s_ota_size > s_ota_part->size) {
            ota_reply("ota erro: tamanho invalido");
            return;
        }
        esp_err_t e = esp_ota_begin(s_ota_part, OTA_WITH_SEQUENTIAL_WRITES, &s_ota);
        if (e != ESP_OK) {
            snprintf(msg, sizeof(msg), "ota erro: %s", esp_err_to_name(e));
            ota_reply(msg);
            return;
        }
        s_ota_got = 0;
        s_ota_active = true;
        app_extend_window(10 * 60 * 1000);
        snprintf(msg, sizeof(msg), "ota pronto %u", (unsigned)s_ota_size);
        ota_reply(msg);
    } else if (!strncmp(cmd, "end", 3)) {
        if (!s_ota_active || s_ota_got != s_ota_size) {
            snprintf(msg, sizeof(msg), "ota erro: recebido %u de %u", (unsigned)s_ota_got, (unsigned)s_ota_size);
            ota_abort();
            ota_reply(msg);
            return;
        }
        s_ota_active = false;
        esp_err_t e = esp_ota_end(s_ota);
        if (e == ESP_OK) e = esp_ota_set_boot_partition(s_ota_part);
        if (e != ESP_OK) {
            snprintf(msg, sizeof(msg), "ota erro: %s", esp_err_to_name(e));
            ota_reply(msg);
            return;
        }
        ota_reply("ota ok, reiniciando");
        g_app.request_reboot = true;
    } else {
        ota_abort();
        ota_reply("ota cancelado");
    }
}

static void ble_reply(const char *text) { notify_text(text); }

static int gatt_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    int ch = (int)(intptr_t)arg;
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        int rc = os_mbuf_append(ctxt->om, s_last_resp, strlen(s_last_resp));
        return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;

    static uint8_t buf[520];
    uint16_t len = 0;
    if (ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof(buf) - 1, &len) != 0) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    switch (ch) {
    case CH_CMD:
        buf[len] = 0;
        app_extend_window(5 * 60 * 1000);
        if (!cmd_queue((const char *)buf, ble_reply, &s_authed)) notify_text("ocupado, tente de novo");
        return 0;
    case CH_OTA_CTL:
        buf[len] = 0;
        ota_ctl((const char *)buf);
        return 0;
    case CH_OTA_DAT:
        if (!s_ota_active) return BLE_ATT_ERR_UNLIKELY;
        if (s_ota_got + len > s_ota_size || esp_ota_write(s_ota, buf, len) != ESP_OK) {
            ota_abort();
            ota_reply("ota erro: escrita");
            return BLE_ATT_ERR_UNLIKELY;
        }
        s_ota_got += len;
        app_extend_window(2 * 60 * 1000);
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def s_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &UUID_SVC.u,
        .characteristics =
            (struct ble_gatt_chr_def[]){
                {.uuid = &UUID_CMD.u, .access_cb = gatt_access, .arg = (void *)CH_CMD, .flags = BLE_GATT_CHR_F_WRITE},
                {.uuid = &UUID_RESP.u,
                 .access_cb = gatt_access,
                 .arg = (void *)CH_RESP,
                 .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
                 .val_handle = &s_resp_handle},
                {.uuid = &UUID_OTA_CTL.u, .access_cb = gatt_access, .arg = (void *)CH_OTA_CTL, .flags = BLE_GATT_CHR_F_WRITE},
                {.uuid = &UUID_OTA_DAT.u,
                 .access_cb = gatt_access,
                 .arg = (void *)CH_OTA_DAT,
                 .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP},
                {0},
            },
    },
    {0},
};

static int gap_event(struct ble_gap_event *ev, void *arg)
{
    switch (ev->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (ev->connect.status == 0) {
            s_conn = ev->connect.conn_handle;
            s_authed = g_app.cfg.ble_pin[0] == 0;
            app_extend_window(5 * 60 * 1000);
            ESP_LOGI(TAG, "conectado");
        } else {
            advertise();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "desconectado");
        s_conn = BLE_HS_CONN_HANDLE_NONE;
        s_authed = false;
        ota_abort();
        if (s_started) advertise();
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        if (s_started && s_conn == BLE_HS_CONN_HANDLE_NONE) advertise();
        break;
    default:
        break;
    }
    return 0;
}

static void advertise(void)
{
    struct ble_hs_adv_fields f = {0};
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.name = (uint8_t *)s_name;
    f.name_len = (uint8_t)strlen(s_name);
    f.name_is_complete = 1;
    ble_gap_adv_set_fields(&f);
    struct ble_hs_adv_fields rsp = {0};
    rsp.uuids128 = (ble_uuid128_t *)&UUID_SVC;
    rsp.num_uuids128 = 1;
    rsp.uuids128_is_complete = 1;
    ble_gap_adv_rsp_set_fields(&rsp);
    struct ble_gap_adv_params p = {0};
    p.conn_mode = BLE_GAP_CONN_MODE_UND;
    p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    p.itvl_min = BLE_GAP_ADV_ITVL_MS(200);
    p.itvl_max = BLE_GAP_ADV_ITVL_MS(300);
    int rc = ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &p, gap_event, NULL);
    if (rc && rc != BLE_HS_EALREADY) ESP_LOGW(TAG, "anuncio falhou: %d", rc);
}

static void on_sync(void)
{
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &s_addr_type);
    advertise();
    ESP_LOGI(TAG, "anunciando como \"%s\"", s_name);
}

static void host_task(void *param)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void ble_start(const char *name)
{
    if (s_started) return;
    /* nome: "<nome>-XXXX" com os 2 ultimos bytes do DevEUI, para achar o no certo no celular */
    snprintf(s_name, sizeof(s_name), "%.14s-%02X%02X", name, g_app.rak_deveui[6], g_app.rak_deveui[7]);
    if (nimble_port_init() != ESP_OK) {
        ESP_LOGE(TAG, "falha ao iniciar o NimBLE");
        return;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_gatts_count_cfg(s_svcs);
    ble_gatts_add_svcs(s_svcs);
    ble_svc_gap_device_name_set(s_name);
    s_started = true;
    nimble_port_freertos_init(host_task);
}

void ble_stop(void)
{
    if (!s_started) return;
    s_started = false;
    ble_gap_adv_stop();
    nimble_port_stop();
    nimble_port_deinit();
}

bool ble_connected(void) { return s_conn != BLE_HS_CONN_HANDLE_NONE; }
