/* Estado global do no e ciclo de medicao */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cn_config.h"
#include "cn_payload.h"

#ifndef CAMPONODE_FW_VERSION
#define CAMPONODE_FW_VERSION "1.0.1"
#endif

typedef struct {
    cn_config_t cfg;
    uint8_t rak_deveui[8];
    char rak_version[48];
    bool rak_ok;
    bool joined;
    cn_measure_t last;      /* ultima medicao */
    int last_tx;            /* rak_tx_t da ultima transmissao, -1 = nenhuma */
    uint32_t uplinks;       /* uplinks desde que ligou */
    volatile bool busy;     /* ciclo de medicao em andamento */
    volatile bool request_measure, request_send, request_join, request_status, request_reboot, request_lora_cfg;
    volatile int64_t window_until_us; /* janela de configuracao (BLE/USB) aberta ate */
} app_state_t;

extern app_state_t g_app;

/* mede tudo e preenche m (liga/desliga a alimentacao dos sensores) */
void app_measure(cn_measure_t *m);
/* mede, transmite e trata o downlink */
void app_cycle(bool send_status);
/* aplica a config LoRaWAN no RAK3172 (so se mudou); agenda rejoin se mudaram chaves/sub-banda */
void app_apply_lora(bool force);
/* garante o join (uma tentativa; refaz se request_join); true se conectado */
bool app_ensure_joined(int timeout_ms);
/* grava a config, reaplica no RAK3172 se preciso */
void app_config_changed(void);
/* mantem a janela de configuracao aberta por mais ms */
void app_extend_window(int ms);
