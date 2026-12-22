#include "storage.h"
#include <string.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "storage";
#define NS "camponode"

esp_err_t storage_init(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS reformatada");
        nvs_flash_erase();
        e = nvs_flash_init();
    }
    return e;
}

bool storage_load(cn_config_t *c)
{
    cn_config_defaults(c);
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return false;
    cn_config_t tmp;
    size_t len = sizeof(tmp);
    esp_err_t e = nvs_get_blob(h, "cfg", &tmp, &len);
    nvs_close(h);
    if (e != ESP_OK || len != sizeof(tmp) || tmp.magic != CN_CFG_MAGIC || tmp.version != CN_CFG_VERSION) {
        ESP_LOGW(TAG, "sem configuracao valida, usando a de fabrica");
        return false;
    }
    *c = tmp;
    cn_config_sanitize(c);
    return true;
}

esp_err_t storage_save(const cn_config_t *c)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_blob(h, "cfg", c, sizeof(*c));
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    ESP_LOGI(TAG, "configuracao gravada (%s)", esp_err_to_name(e));
    return e;
}

esp_err_t storage_factory_reset(void)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    nvs_erase_all(h);
    e = nvs_commit(h);
    nvs_close(h);
    return e;
}

uint32_t storage_get_u32(const char *key, uint32_t def)
{
    nvs_handle_t h;
    uint32_t v = def;
    if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_u32(h, key, &v) != ESP_OK) v = def;
        nvs_close(h);
    }
    return v;
}

void storage_set_u32(const char *key, uint32_t v)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, key, v);
        nvs_commit(h);
        nvs_close(h);
    }
}
