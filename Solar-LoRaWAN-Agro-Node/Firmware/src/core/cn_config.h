/* CampoNode - configuracao do no (estrutura pura, sem dependencias do ESP-IDF).
 * Gravada na NVS como blob; valores de fabrica em cn_config_defaults(). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define CN_CFG_MAGIC   0x434E4F44u /* 'CNOD' */
#define CN_CFG_VERSION 1

/* presets de sonda Modbus */
enum {
    CN_PRESET_GENERIC = 0, /* registradores crus, sem escala */
    CN_PRESET_SOIL7 = 1,   /* sonda de solo 7 em 1: umid, temp, EC, pH, N, P, K */
};

typedef struct {
    uint32_t magic;
    uint16_t version;

    /* identificacao */
    char name[24];

    /* LoRaWAN (OTAA). dev_eui todo zero = usar o DevEUI gravado no RAK3172 */
    uint8_t dev_eui[8];
    uint8_t join_eui[8];
    uint8_t app_key[16];
    uint8_t subband;    /* AU915: 1..8; 0 = todos os 72 canais */
    uint8_t adr;        /* 1 = ADR ligado */
    uint8_t dr;         /* data rate inicial (AU915 DR2 = SF10/125k) */
    uint8_t confirmed;  /* 1 = uplink confirmado */
    uint8_t port;       /* porta dos dados (status vai na porta 3) */

    /* ciclo */
    uint16_t interval_min; /* intervalo de medicao/transmissao, minutos */

    /* sonda RS-485 (Modbus RTU, alimentada em 12 V pelo boost) */
    uint8_t modbus_en;
    uint8_t modbus_addr;
    uint8_t modbus_preset;
    uint8_t modbus_count;  /* registradores a ler (1..8) */
    uint16_t modbus_start; /* primeiro registrador (funcao 03) */
    uint32_t modbus_baud;
    uint16_t probe_warmup_ms; /* tempo entre ligar o 12 V e ler a sonda */

    /* pluviometro de bascula */
    uint8_t rain_en;
    uint16_t rain_um_per_tip; /* micrometros por basculada (200 = 0,2 mm) */

    /* sensor capacitivo de solo (analogico, J6) */
    uint8_t soil_en;
    uint16_t soil_dry_mv; /* leitura no ar (0 %) */
    uint16_t soil_wet_mv; /* leitura na agua (100 %) */

    /* bateria */
    uint16_t low_batt_mv;  /* abaixo disso nao liga o 12 V da sonda */
    uint16_t crit_batt_mv; /* abaixo disso o intervalo e multiplicado por 4 */

    /* BLE: PIN opcional ("" = sem PIN; a janela BLE so abre com RESET/ligar) */
    char ble_pin[8];
} cn_config_t;

void cn_config_defaults(cn_config_t *c);
/* corrige valores fora da faixa; devolve true se alterou algo */
bool cn_config_sanitize(cn_config_t *c);

/* utilidades hex */
bool cn_hex_to_bytes(const char *hex, uint8_t *out, size_t n);
void cn_bytes_to_hex(const uint8_t *in, size_t n, char *out); /* out: 2n+1 */
bool cn_is_zero(const uint8_t *b, size_t n);
