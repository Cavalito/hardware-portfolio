/* CampoNode - protocolos puros: Modbus RTU, CRC do SHT40 e parser das linhas do RAK3172 (RUI3). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* ---------- Modbus RTU ---------- */
uint16_t cn_modbus_crc16(const uint8_t *d, size_t n);
/* monta pedido "Read Holding Registers" (funcao 03); devolve 8 */
size_t cn_modbus_build_read(uint8_t addr, uint16_t start, uint16_t count, uint8_t out[8]);
/* valida a resposta e extrai os registradores.
 * 0 = ok, -1 = curta/incompleta, -2 = CRC, -3 = endereco/funcao, -4 = excecao Modbus */
int cn_modbus_parse_read(const uint8_t *rx, size_t n, uint8_t addr, uint16_t count, uint16_t *regs);
/* tamanho esperado da resposta normal */
size_t cn_modbus_resp_len(uint16_t count);

/* ---------- SHT40 ---------- */
uint8_t cn_sht_crc8(const uint8_t *d, size_t n);
/* converte os 6 bytes lidos; false se CRC invalido */
bool cn_sht_convert(const uint8_t raw[6], int16_t *t_c100, uint16_t *rh_c100);

/* ---------- RAK3172 / RUI3: eventos assincronos ---------- */
typedef enum {
    CN_EVT_NONE = 0,
    CN_EVT_OK,
    CN_EVT_ERROR,      /* AT_ERROR, AT_PARAM_ERROR, AT_BUSY_ERROR, ... */
    CN_EVT_JOINED,
    CN_EVT_JOIN_FAIL,
    CN_EVT_TX_DONE,    /* +EVT:TX_DONE: transmitido, sem garantia de entrega */
    CN_EVT_TX_FAIL,    /* SEND_CONFIRMED_FAILED */
    CN_EVT_TX_ACK,     /* SEND_CONFIRMED_OK: o servidor confirmou */
    CN_EVT_RX,         /* downlink com dados */
    CN_EVT_RX_META,    /* +EVT:RX_1/RX_2 sem dados (RSSI/SNR) */
} cn_evt_t;

typedef struct {
    int port;
    uint8_t data[64];
    size_t len;
    int rssi, snr;
} cn_rx_t;

/* classifica uma linha recebida do RAK3172. Para CN_EVT_RX preenche rx.
 * Aceita os dois formatos do RUI3:
 *   "+EVT:RX_1:-45:8:UNICAST:10:0102"     (RUI3 >= 4.x)
 *   "+EVT:RX_1, RSSI -45, SNR 8" + "+EVT:10:0102"  (versoes antigas) */
cn_evt_t cn_at_classify(const char *line, cn_rx_t *rx);
