/* Testes de logica no PC: pio test -e native */
#include <unity.h>
#include <string.h>
#include "cn_config.h"
#include "cn_payload.h"
#include "cn_proto.h"

/* o env native compila o nucleo junto com o teste */
#include "../../src/core/cn_config.c"
#include "../../src/core/cn_payload.c"
#include "../../src/core/cn_proto.c"

void setUp(void) {}
void tearDown(void) {}

static void test_modbus_crc_known(void)
{
    /* pedido classico: 01 03 00 00 00 07 -> CRC 04 08 (LSB primeiro) */
    uint8_t req[8];
    cn_modbus_build_read(1, 0, 7, req);
    uint8_t exp[8] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x07, 0x04, 0x08};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, req, 8);
}

static void test_modbus_parse_ok_and_errors(void)
{
    uint8_t rx[32] = {0x01, 0x03, 0x04, 0x01, 0x2C, 0x00, 0xFA};
    uint16_t crc = cn_modbus_crc16(rx, 7);
    rx[7] = (uint8_t)crc;
    rx[8] = (uint8_t)(crc >> 8);
    uint16_t regs[2];
    TEST_ASSERT_EQUAL_INT(0, cn_modbus_parse_read(rx, 9, 1, 2, regs));
    TEST_ASSERT_EQUAL_UINT16(300, regs[0]);
    TEST_ASSERT_EQUAL_UINT16(250, regs[1]);

    /* lixo 0x00 antes da resposta */
    uint8_t rx2[32] = {0x00};
    memcpy(rx2 + 1, rx, 9);
    TEST_ASSERT_EQUAL_INT(0, cn_modbus_parse_read(rx2, 10, 1, 2, regs));

    TEST_ASSERT_EQUAL_INT(-1, cn_modbus_parse_read(rx, 6, 1, 2, regs)); /* curta */
    rx[8] ^= 0xFF;
    TEST_ASSERT_EQUAL_INT(-2, cn_modbus_parse_read(rx, 9, 1, 2, regs)); /* CRC */

    uint8_t ex[5] = {0x01, 0x83, 0x02};
    crc = cn_modbus_crc16(ex, 3);
    ex[3] = (uint8_t)crc;
    ex[4] = (uint8_t)(crc >> 8);
    TEST_ASSERT_EQUAL_INT(-4, cn_modbus_parse_read(ex, 5, 1, 2, regs)); /* excecao */
}

static void test_sht_crc_and_convert(void)
{
    /* exemplo do datasheet Sensirion: CRC(0xBEEF) = 0x92 */
    uint8_t d[2] = {0xBE, 0xEF};
    TEST_ASSERT_EQUAL_HEX8(0x92, cn_sht_crc8(d, 2));

    /* 25,00 C -> S = (25+45)/175*65535 = 26214 ; 50 % -> S = 56/125*65535 = 29360 */
    uint8_t raw[6] = {26214 >> 8, 26214 & 0xFF, 0, 29360 >> 8, 29360 & 0xFF, 0};
    raw[2] = cn_sht_crc8(raw, 2);
    raw[5] = cn_sht_crc8(raw + 3, 2);
    int16_t t;
    uint16_t rh;
    TEST_ASSERT_TRUE(cn_sht_convert(raw, &t, &rh));
    TEST_ASSERT_INT_WITHIN(1, 2500, t);
    TEST_ASSERT_INT_WITHIN(1, 5000, rh);
    raw[5] ^= 1;
    TEST_ASSERT_FALSE(cn_sht_convert(raw, &t, &rh));
}

static void test_soil_pct(void)
{
    TEST_ASSERT_EQUAL_UINT16(0, cn_soil_pct_x10(2600, 2600, 1100));
    TEST_ASSERT_EQUAL_UINT16(1000, cn_soil_pct_x10(1100, 2600, 1100));
    TEST_ASSERT_EQUAL_UINT16(500, cn_soil_pct_x10(1850, 2600, 1100));
    TEST_ASSERT_EQUAL_UINT16(0, cn_soil_pct_x10(3000, 2600, 1100));   /* acima do seco */
    TEST_ASSERT_EQUAL_UINT16(1000, cn_soil_pct_x10(500, 2600, 1100)); /* abaixo do molhado */
}

static void test_payload_full(void)
{
    cn_measure_t m = {0};
    m.vbat_mv = 3912;
    m.sht_ok = true;
    m.air_temp_c100 = -512;
    m.air_rh_c100 = 6543;
    m.soil_ok = true;
    m.soil_pct_x10 = 375;
    m.soil_mv = 2010;
    m.rain_ok = true;
    m.rain_um = 1400; /* 7 basculadas de 0,2 mm */
    m.modbus_tried = m.modbus_ok = true;
    m.modbus_preset = CN_PRESET_SOIL7;
    m.modbus_n = 2;
    m.modbus_regs[0] = 0x1234;
    m.modbus_regs[1] = 0xABCD;
    uint8_t b[64];
    size_t n = cn_payload_encode(&m, b, sizeof(b));
    uint8_t exp[] = {1, 0x0F, 0x0F, 0x48, 0xFE, 0x00, 0x19, 0x8F, 0x01, 0x77, 0x07, 0xDA,
                     0x00, 0x8C, 1, 2, 0x12, 0x34, 0xAB, 0xCD};
    TEST_ASSERT_EQUAL_size_t(sizeof(exp), n);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, b, n);
    TEST_ASSERT_EQUAL_size_t(0, cn_payload_encode(&m, b, 10)); /* nao cabe */
}

static void test_payload_minimal_flags(void)
{
    cn_measure_t m = {0};
    m.vbat_mv = 3100;
    m.low_batt = m.crit_batt = true;
    m.modbus_tried = true;
    uint8_t b[16];
    size_t n = cn_payload_encode(&m, b, sizeof(b));
    TEST_ASSERT_EQUAL_size_t(4, n);
    TEST_ASSERT_EQUAL_HEX8(CN_F_MODBUS_FAIL | CN_F_LOW_BATT | CN_F_CRIT_BATT, b[1]);
}

static void test_downlink(void)
{
    cn_config_t c;
    cn_config_defaults(&c);
    uint8_t d1[] = {0x01, 0x00, 0x1E, 0x03, 0x00, 0x05};
    unsigned a = cn_downlink_apply(&c, d1, sizeof(d1));
    TEST_ASSERT_EQUAL_UINT16(30, c.interval_min);
    TEST_ASSERT_EQUAL_UINT8(0, c.modbus_en);
    TEST_ASSERT_TRUE(a & CN_ACT_SAVE);
    TEST_ASSERT_TRUE(a & CN_ACT_STATUS);
    TEST_ASSERT_FALSE(a & CN_ACT_ERROR);

    uint8_t d2[] = {0x09, 0x05, 0x00, 0x00, 0x10, 0x03};
    cn_downlink_apply(&c, d2, sizeof(d2));
    TEST_ASSERT_EQUAL_UINT8(5, c.modbus_addr);
    TEST_ASSERT_EQUAL_UINT8(0, c.modbus_preset);
    TEST_ASSERT_EQUAL_UINT16(0x0010, c.modbus_start);
    TEST_ASSERT_EQUAL_UINT8(3, c.modbus_count);

    uint8_t d3[] = {0x01, 0x00}; /* truncado */
    TEST_ASSERT_TRUE(cn_downlink_apply(&c, d3, sizeof(d3)) & CN_ACT_ERROR);
    uint8_t d4[] = {0x01, 0x00, 0x00}; /* intervalo 0 -> corrigido para 1 */
    cn_downlink_apply(&c, d4, sizeof(d4));
    TEST_ASSERT_EQUAL_UINT16(1, c.interval_min);
    uint8_t d5[] = {0x7F};
    TEST_ASSERT_TRUE(cn_downlink_apply(&c, d5, 1) & CN_ACT_ERROR);
}

static void test_config_sanitize(void)
{
    cn_config_t c;
    cn_config_defaults(&c);
    TEST_ASSERT_FALSE(cn_config_sanitize(&c)); /* fabrica ja e valida */
    c.subband = 9;
    c.port = 10;
    c.modbus_baud = 1234;
    c.crit_batt_mv = 4100;
    TEST_ASSERT_TRUE(cn_config_sanitize(&c));
    TEST_ASSERT_EQUAL_UINT8(2, c.subband);
    TEST_ASSERT_EQUAL_UINT8(2, c.port);
    TEST_ASSERT_EQUAL_UINT32(4800, c.modbus_baud);
    TEST_ASSERT_EQUAL_UINT16(c.low_batt_mv, c.crit_batt_mv);
}

static void test_hex(void)
{
    uint8_t b[4];
    TEST_ASSERT_TRUE(cn_hex_to_bytes("de:AD-be ef", b, 4));
    TEST_ASSERT_EQUAL_HEX8(0xEF, b[3]);
    TEST_ASSERT_FALSE(cn_hex_to_bytes("DEADBE", b, 4));
    TEST_ASSERT_FALSE(cn_hex_to_bytes("DEADBEEF00", b, 4));
    TEST_ASSERT_FALSE(cn_hex_to_bytes("DEADBEEG", b, 4));
    char s[9];
    cn_bytes_to_hex(b, 4, s);
    TEST_ASSERT_EQUAL_STRING("DEADBEEF", s);
}

static void test_at_events(void)
{
    cn_rx_t rx = {0};
    TEST_ASSERT_EQUAL_INT(CN_EVT_OK, cn_at_classify("OK", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_ERROR, cn_at_classify("AT_PARAM_ERROR", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_ERROR, cn_at_classify("AT_BUSY_ERROR", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_JOINED, cn_at_classify("+EVT:JOINED", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_JOIN_FAIL, cn_at_classify("+EVT:JOIN_FAILED_RX_TIMEOUT", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_TX_DONE, cn_at_classify("+EVT:TX_DONE", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_TX_DONE, cn_at_classify("+EVT:SEND_CONFIRMED_OK", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_TX_FAIL, cn_at_classify("+EVT:SEND_CONFIRMED_FAILED(4)", &rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_NONE, cn_at_classify("RUI_4.1.1_RAK3172-E", &rx));

    /* RUI3 novo: tudo numa linha */
    TEST_ASSERT_EQUAL_INT(CN_EVT_RX, cn_at_classify("+EVT:RX_1:-87:6:UNICAST:10:01001E", &rx));
    TEST_ASSERT_EQUAL_INT(10, rx.port);
    TEST_ASSERT_EQUAL_size_t(3, rx.len);
    TEST_ASSERT_EQUAL_HEX8(0x1E, rx.data[2]);
    TEST_ASSERT_EQUAL_INT(-87, rx.rssi);
    TEST_ASSERT_EQUAL_INT(6, rx.snr);

    /* sem dados (so ACK): RX com len 0, ignorado pelo firmware */
    TEST_ASSERT_EQUAL_INT(CN_EVT_RX, cn_at_classify("+EVT:RX_1:-90:-3:UNICAST:0:", &rx));
    TEST_ASSERT_EQUAL_size_t(0, rx.len);

    /* RUI3 antigo: duas linhas */
    memset(&rx, 0, sizeof(rx));
    TEST_ASSERT_EQUAL_INT(CN_EVT_RX_META, cn_at_classify("+EVT:RX_2, RSSI -101, SNR -4", &rx));
    TEST_ASSERT_EQUAL_INT(-101, rx.rssi);
    TEST_ASSERT_EQUAL_INT(-4, rx.snr);
    TEST_ASSERT_EQUAL_INT(CN_EVT_RX, cn_at_classify("+EVT:10:05", &rx));
    TEST_ASSERT_EQUAL_INT(10, rx.port);
    TEST_ASSERT_EQUAL_HEX8(0x05, rx.data[0]);
    TEST_ASSERT_EQUAL_INT(-101, rx.rssi);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_modbus_crc_known);
    RUN_TEST(test_modbus_parse_ok_and_errors);
    RUN_TEST(test_sht_crc_and_convert);
    RUN_TEST(test_soil_pct);
    RUN_TEST(test_payload_full);
    RUN_TEST(test_payload_minimal_flags);
    RUN_TEST(test_downlink);
    RUN_TEST(test_config_sanitize);
    RUN_TEST(test_hex);
    RUN_TEST(test_at_events);
    return UNITY_END();
}
