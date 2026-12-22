/* CampoNode - formato dos uplinks e downlinks (documentado em docs/payload.md).
 *
 * Uplink de dados (porta cfg.port, padrao 2):
 *   [0]    versao do formato (1)
 *   [1]    flags: b0 SHT40, b1 solo analogico, b2 chuva, b3 Modbus ok,
 *                 b4 Modbus falhou, b5 bateria baixa, b6 bateria critica
 *   [2..3] bateria, mV (u16)
 *   se b0: temperatura do ar, 0,01 C (i16) + umidade do ar, 0,01 % (u16)
 *   se b1: umidade do solo, 0,1 % (u16) + leitura crua, mV (u16)
 *   se b2: chuva no intervalo, 0,01 mm (u16)
 *   se b3: preset (u8) + n (u8) + n registradores (u16)
 * Inteiros em big-endian.
 *
 * Uplink de status (porta 3): versao fw (3 bytes), motivo do reset (u8),
 *   intervalo (u16 min), sub-banda (u8), flags de config (u8), versao do payload.
 *
 * Downlink (porta 10): sequencia de comandos, ver cn_downlink_apply(). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "cn_config.h"

#define CN_PAYLOAD_VERSION 1
#define CN_PORT_STATUS 3
#define CN_PORT_CMD 10

enum {
    CN_F_SHT = 1 << 0,
    CN_F_SOIL = 1 << 1,
    CN_F_RAIN = 1 << 2,
    CN_F_MODBUS = 1 << 3,
    CN_F_MODBUS_FAIL = 1 << 4,
    CN_F_LOW_BATT = 1 << 5,
    CN_F_CRIT_BATT = 1 << 6,
};

typedef struct {
    uint16_t vbat_mv;
    bool low_batt, crit_batt;

    bool sht_ok;
    int16_t air_temp_c100;
    uint16_t air_rh_c100;

    bool soil_ok;
    uint16_t soil_pct_x10;
    uint16_t soil_mv;

    bool rain_ok;
    uint32_t rain_um; /* micrometros no intervalo */
    uint32_t rain_tips; /* basculadas que formam rain_um */

    bool modbus_tried, modbus_ok;
    uint8_t modbus_preset;
    uint8_t modbus_n;
    uint16_t modbus_regs[8];
} cn_measure_t;

/* devolve o tamanho (0 se nao coube) */
size_t cn_payload_encode(const cn_measure_t *m, uint8_t *buf, size_t cap);

typedef struct {
    uint8_t fw[3];
    uint8_t reset_reason;
    uint16_t interval_min;
    uint8_t subband;
    uint8_t cfg_flags; /* b0 modbus_en, b1 rain_en, b2 soil_en, b3 adr, b4 confirmed */
} cn_status_t;
size_t cn_status_encode(const cn_status_t *s, uint8_t *buf, size_t cap);

/* umidade do solo a partir do mV e da calibracao (0..1000 = 0..100,0 %) */
uint16_t cn_soil_pct_x10(uint16_t mv, uint16_t dry_mv, uint16_t wet_mv);

/* Comandos de downlink (porta 10). Cada comando: opcode + argumentos.
 *   0x01 u16  intervalo em minutos
 *   0x02      reiniciar
 *   0x03 u8   Modbus liga(1)/desliga(0)
 *   0x04 u16  chuva por basculada, micrometros
 *   0x05      pedir uplink de status
 *   0x06      refazer o join
 *   0x07 u8   uplink confirmado liga/desliga
 *   0x08 u8   ADR liga/desliga
 *   0x09 u8 u8 u16 u8  Modbus: endereco, preset, registrador inicial, quantidade
 *   0x0A u16  aquecimento da sonda (ms) */
enum {
    CN_ACT_SAVE = 1 << 0,
    CN_ACT_REBOOT = 1 << 1,
    CN_ACT_STATUS = 1 << 2,
    CN_ACT_REJOIN = 1 << 3,
    CN_ACT_LORA_CFG = 1 << 4, /* reaplicar config no RAK3172 */
    CN_ACT_ERROR = 1 << 7,    /* comando desconhecido ou truncado */
};
unsigned cn_downlink_apply(cn_config_t *cfg, const uint8_t *d, size_t n);
