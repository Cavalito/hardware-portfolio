#include "cn_proto.h"
#include "cn_config.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* ---------- Modbus RTU ---------- */
uint16_t cn_modbus_crc16(const uint8_t *d, size_t n)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) crc = (crc & 1) ? (uint16_t)((crc >> 1) ^ 0xA001) : (uint16_t)(crc >> 1);
    }
    return crc;
}

size_t cn_modbus_build_read(uint8_t addr, uint16_t start, uint16_t count, uint8_t out[8])
{
    out[0] = addr;
    out[1] = 0x03;
    out[2] = (uint8_t)(start >> 8);
    out[3] = (uint8_t)start;
    out[4] = (uint8_t)(count >> 8);
    out[5] = (uint8_t)count;
    uint16_t crc = cn_modbus_crc16(out, 6);
    out[6] = (uint8_t)crc; /* CRC vai LSB primeiro */
    out[7] = (uint8_t)(crc >> 8);
    return 8;
}

size_t cn_modbus_resp_len(uint16_t count) { return 5 + 2 * (size_t)count; }

int cn_modbus_parse_read(const uint8_t *rx, size_t n, uint8_t addr, uint16_t count, uint16_t *regs)
{
    /* algumas sondas mandam um 0x00 de lixo ao ligar o transceptor: pula ate achar o endereco */
    while (n > 0 && rx[0] != addr) {
        rx++;
        n--;
    }
    if (n >= 5 && rx[1] == (0x80 | 0x03)) {
        uint16_t crc = cn_modbus_crc16(rx, 3);
        if (rx[3] != (uint8_t)crc || rx[4] != (uint8_t)(crc >> 8)) return -2;
        return -4;
    }
    size_t need = cn_modbus_resp_len(count);
    if (n < need) return -1;
    if (rx[1] != 0x03 || rx[2] != 2 * count) return -3;
    uint16_t crc = cn_modbus_crc16(rx, need - 2);
    if (rx[need - 2] != (uint8_t)crc || rx[need - 1] != (uint8_t)(crc >> 8)) return -2;
    for (uint16_t i = 0; i < count; i++) regs[i] = (uint16_t)(rx[3 + 2 * i] << 8 | rx[4 + 2 * i]);
    return 0;
}

/* ---------- SHT40 ---------- */
uint8_t cn_sht_crc8(const uint8_t *d, size_t n)
{
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

bool cn_sht_convert(const uint8_t raw[6], int16_t *t_c100, uint16_t *rh_c100)
{
    if (cn_sht_crc8(raw, 2) != raw[2] || cn_sht_crc8(raw + 3, 2) != raw[5]) return false;
    uint32_t st = (uint32_t)raw[0] << 8 | raw[1];
    uint32_t srh = (uint32_t)raw[3] << 8 | raw[4];
    /* T = -45 + 175*S/65535 ; RH = -6 + 125*S/65535 (datasheet SHT4x) */
    int32_t t = -4500 + (int32_t)((17500u * st + 32767u) / 65535u);
    int32_t rh = -600 + (int32_t)((12500u * srh + 32767u) / 65535u);
    if (rh < 0) rh = 0;
    if (rh > 10000) rh = 10000;
    *t_c100 = (int16_t)t;
    *rh_c100 = (uint16_t)rh;
    return true;
}

/* ---------- RAK3172 / RUI3 ---------- */
static bool starts(const char *s, const char *p) { return strncmp(s, p, strlen(p)) == 0; }

/* "<porta>:<hex>" -> rx; true se valido */
static bool parse_port_hex(const char *s, cn_rx_t *rx)
{
    char *end;
    long port = strtol(s, &end, 10);
    if (end == s || *end != ':' || port < 0 || port > 255) return false;
    const char *hex = end + 1;
    size_t hl = 0;
    while (isxdigit((unsigned char)hex[hl])) hl++;
    if (hl % 2 || hl / 2 > sizeof(rx->data)) return false;
    char tmp[2 * sizeof(rx->data) + 1];
    memcpy(tmp, hex, hl);
    tmp[hl] = 0;
    rx->len = hl / 2;
    if (rx->len && !cn_hex_to_bytes(tmp, rx->data, rx->len)) return false;
    rx->port = (int)port;
    return true;
}

cn_evt_t cn_at_classify(const char *line, cn_rx_t *rx)
{
    while (*line == ' ' || *line == '\r' || *line == '\n') line++;
    if (!*line) return CN_EVT_NONE;
    if (strcmp(line, "OK") == 0) return CN_EVT_OK;
    if (starts(line, "AT_") && strstr(line, "ERROR")) return CN_EVT_ERROR;
    if (strstr(line, "AT_ERROR") || strstr(line, "AT_PARAM_ERROR") || strstr(line, "AT_BUSY_ERROR") ||
        strstr(line, "AT_NO_NETWORK_JOINED"))
        return CN_EVT_ERROR;
    if (!starts(line, "+EVT:")) return CN_EVT_NONE;
    const char *e = line + 5;
    if (starts(e, "JOINED")) return CN_EVT_JOINED;
    if (starts(e, "JOIN_FAILED") || starts(e, "JOIN FAILED")) return CN_EVT_JOIN_FAIL;
    if (starts(e, "TX_DONE")) return CN_EVT_TX_DONE;
    if (starts(e, "SEND_CONFIRMED_OK")) return CN_EVT_TX_ACK;
    if (starts(e, "SEND_CONFIRMED_FAILED")) return CN_EVT_TX_FAIL;
    if (starts(e, "RX_1") || starts(e, "RX_2") || starts(e, "RX_B") || starts(e, "RX_C")) {
        /* formato novo: RX_1:<rssi>:<snr>:UNICAST:<porta>:<hex> */
        const char *u = strstr(e, "CAST:");
        if (rx) {
            memset(rx, 0, sizeof(*rx));
            const char *p = strchr(e, ':');
            if (p) {
                rx->rssi = atoi(p + 1);
                const char *q = strchr(p + 1, ':');
                if (q) rx->snr = atoi(q + 1);
            } else {
                const char *r = strstr(e, "RSSI");
                const char *s = strstr(e, "SNR");
                if (r) rx->rssi = atoi(r + 4);
                if (s) rx->snr = atoi(s + 3);
            }
        }
        if (u && rx) {
            int rssi = rx->rssi, snr = rx->snr;
            if (parse_port_hex(u + 5, rx)) {
                rx->rssi = rssi;
                rx->snr = snr;
                return CN_EVT_RX;
            }
        }
        return CN_EVT_RX_META;
    }
    /* formato antigo: "+EVT:<porta>:<hex>" */
    if (isdigit((unsigned char)*e) && rx) {
        cn_rx_t tmp;
        memset(&tmp, 0, sizeof(tmp));
        if (parse_port_hex(e, &tmp)) {
            tmp.rssi = rx->rssi;
            tmp.snr = rx->snr;
            *rx = tmp;
            return CN_EVT_RX;
        }
    }
    return CN_EVT_NONE;
}
