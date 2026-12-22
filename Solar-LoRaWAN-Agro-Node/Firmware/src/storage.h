#pragma once
#include "esp_err.h"
#include "cn_config.h"

esp_err_t storage_init(void);
/* carrega a configuracao (ou os valores de fabrica); true se veio da NVS */
bool storage_load(cn_config_t *c);
esp_err_t storage_save(const cn_config_t *c);
esp_err_t storage_factory_reset(void);

/* pequenos valores soltos (ex.: hash da config ja aplicada no RAK3172) */
uint32_t storage_get_u32(const char *key, uint32_t def);
void storage_set_u32(const char *key, uint32_t v);
