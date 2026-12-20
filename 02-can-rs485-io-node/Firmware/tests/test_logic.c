/* Testes da lógica que não depende do hardware. */
#include <string.h>

#include "can_protocol.h"
#include "config.h"
#include "measure.h"
#include "modbus.h"
#include "node.h"

int run_tests(void);
int tests_run;
int first_failed_line;
static int failures;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        tests_run++;                                                                               \
        if (!(cond)) {                                                                             \
            failures++;                                                                            \
            if (first_failed_line == 0) {                                                          \
                first_failed_line = __LINE__;                                                      \
            }                                                                                      \
        }                                                                                          \
    } while (0)

static node_t node;
static uint8_t reply[MODBUS_MAX_FRAME];
static bool valid;

static void ready_node(void)
{
    node_init(&node);
    node_set_vin(&node, true, 24000U);
    node_message_received(&node, 0U);
    node_update(&node, 0U, false, 0U);
}

/* Acrescenta o CRC e entrega o pedido ao endereço 5. */
static size_t ask(const uint8_t *body, size_t length)
{
    uint8_t frame[64];
    (void)memcpy(frame, body, length);
    const uint16_t crc = modbus_crc(frame, length);
    frame[length] = (uint8_t)crc;
    frame[length + 1U] = (uint8_t)(crc >> 8);
    return modbus_handle(&node, 5U, frame, length + 2U, reply, &valid);
}

#define ASK(...) ask((const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static bool is_exception(size_t length, uint8_t function, uint8_t code)
{
    return (length == 5U) && (reply[0] == 5U) && (reply[1] == (function | 0x80U)) &&
           (reply[2] == code);
}

static void test_config(void)
{
    config_t c = config_from_dip(0x00U);
    CHECK(!c.valid);
    c = config_from_dip(0x05U);
    CHECK(c.valid && c.address == 5U && c.protocol == PROTOCOL_MODBUS);
    CHECK(config_bitrate(&c) == 19200U);
    c = config_from_dip(0x7FU);
    CHECK(c.address == 63U && config_bitrate(&c) == 115200U);
    c = config_from_dip(0x81U);
    CHECK(c.address == 1U && c.protocol == PROTOCOL_CAN && config_bitrate(&c) == 250000U);
    c = config_from_dip(0xC1U);
    CHECK(config_bitrate(&c) == 500000U);
}

static void test_measure(void)
{
    /* 24 V / 19 = 1,263 V; com VDDA de 3,3 V, 1567 contagens. */
    const uint32_t v = measure_vin_mv(1567U, 1504U, 1654U);
    CHECK(v > 23900U && v < 24100U);
    /* VDDA 3 % mais baixo muda as duas leituras e não a tensão calculada. */
    const uint32_t low = measure_vin_mv(1616U, 1550U, 1654U);
    CHECK(low > 23900U && low < 24100U);
    CHECK(measure_vin_mv(4095U, 1504U, 1654U) > 62000U);
    CHECK(measure_vin_mv(4095U, 0U, 0xFFFFU) == 62700U);
    CHECK(measure_vin_mv(0U, 1504U, 1654U) == 0U);
}

static void test_inputs(void)
{
    node_init(&node);
    for (int i = 0; i < 4; i++) {
        node_filter_inputs(&node, 0x05U);
    }
    CHECK(node.inputs == 0U);
    node_filter_inputs(&node, 0x05U);
    CHECK(node.inputs == 0x05U);
    /* Um pulso de 4 ms é ignorado e a contagem recomeça. */
    for (int i = 0; i < 4; i++) {
        node_filter_inputs(&node, 0x04U);
    }
    node_filter_inputs(&node, 0x05U);
    for (int i = 0; i < 4; i++) {
        node_filter_inputs(&node, 0x04U);
    }
    CHECK(node.inputs == 0x05U);
    node_filter_inputs(&node, 0x04U);
    CHECK(node.inputs == 0x04U);
}

static void test_outputs(void)
{
    node_init(&node);
    node_update(&node, 0U, false, 0U);
    CHECK(!node.enabled && node.outputs == 0U);
    CHECK(node_flags(&node) == (NODE_FLAG_UNDERVOLTAGE | NODE_FLAG_TIMEOUT));
    CHECK(!node_command(&node, 0x0FU, 0x01U));

    ready_node();
    CHECK(node.enabled && node_flags(&node) == 0U);
    CHECK(node_command(&node, 0x03U, 0x03U));
    CHECK(node_command(&node, 0x05U, 0x04U));
    node_update(&node, 1999U, false, 0U);
    CHECK(node.outputs == 0x06U);

    /* Tempo limite: desliga e não religa só com a volta da comunicação. */
    node_update(&node, 2000U, false, 0U);
    CHECK(node.outputs == 0U && !node.enabled);
    CHECK(node_flags(&node) == NODE_FLAG_TIMEOUT);
    node_message_received(&node, 2100U);
    node_update(&node, 2100U, false, 0U);
    CHECK(node.enabled && node.outputs == 0U);

    /* A contagem de milissegundos pode virar. */
    node_message_received(&node, 0xFFFFFF00U);
    CHECK(node_command(&node, 0x01U, 0x01U));
    node_update(&node, 0x00000010U, false, 0U);
    CHECK(node.outputs == 0x01U);
    node_update(&node, 0x00001000U, false, 0U);
    CHECK(node.outputs == 0U);
}

static void test_fault(void)
{
    ready_node();
    CHECK(node_command(&node, 0x0FU, 0x0FU));
    node_update(&node, 1U, false, 0U);
    CHECK(node.outputs == 0x0FU);
    /* Disparo registrado na interrupção, com o pino já solto. */
    node_update(&node, 2U, false, 1U);
    CHECK(node.outputs == 0U && !node.enabled && node.fault_latched);
    CHECK(node.fault_count == 1U);
    CHECK(!node_command(&node, 0x0FU, 0x01U));
    node_update(&node, 3U, false, 1U);
    CHECK(node.fault_count == 1U);
    /* Pino ainda em falha: tudo desligado é aceito, mas não rearma. */
    node_update(&node, 4U, true, 1U);
    CHECK(node_command(&node, 0x0FU, 0x00U));
    CHECK(node.fault_latched);
    node_update(&node, 5U, false, 1U);
    CHECK(node_command(&node, 0x0FU, 0x00U));
    CHECK(!node.fault_latched);
    CHECK(node_command(&node, 0x0FU, 0x01U));
    node_update(&node, 6U, false, 1U);
    CHECK(node.outputs == 0x01U);
}

static void test_undervoltage(void)
{
    ready_node();
    CHECK(node_command(&node, 0x01U, 0x01U));
    for (int i = 0; i < 40; i++) {
        node_set_vin(&node, true, 8000U);
    }
    node_update(&node, 1U, true, 1U);
    CHECK(node.outputs == 0U && !node.fault_latched);
    for (int i = 0; i < 40; i++) {
        node_set_vin(&node, true, 8600U);
    }
    CHECK(!node.vin_ok);
    for (int i = 0; i < 40; i++) {
        node_set_vin(&node, true, 9000U);
    }
    CHECK(node.vin_ok);
    node_update(&node, 2U, false, 1U);
    CHECK(node.enabled && node.outputs == 0U);
    node_set_vin(&node, false, 0U);
    CHECK(!node.vin_ok && node.vin_mv == 0U);
}

static void test_modbus(void)
{
    static const uint8_t known[] = {0x01U, 0x03U, 0x00U, 0x00U, 0x00U, 0x0AU};
    CHECK(modbus_crc(known, sizeof(known)) == 0xCDC5U);

    ready_node();
    node.inputs = 0x0AU;

    /* 05 e 01 */
    CHECK(ASK(5, 5, 0, 1, 0xFF, 0) == 8U);
    CHECK(valid && reply[1] == 5U && reply[3] == 1U && reply[4] == 0xFFU);
    CHECK(modbus_crc(reply, 8U) == 0U);
    CHECK(ASK(5, 1, 0, 0, 0, 4) == 6U);
    CHECK(reply[2] == 1U && reply[3] == 0x02U);
    CHECK(is_exception(ASK(5, 5, 0, 1, 0x12, 0x34), 5, 3) && !valid);
    CHECK(is_exception(ASK(5, 5, 0, 4, 0xFF, 0), 5, 2));
    /* 0F: canais 2 a 4 */
    CHECK(ASK(5, 15, 0, 1, 0, 3, 1, 0x05) == 8U);
    CHECK(node.command == 0x0AU);
    CHECK(is_exception(ASK(5, 15, 0, 2, 0, 3, 1, 0x07), 15, 2));
    CHECK(is_exception(ASK(5, 15, 0, 0, 0, 4, 2, 0x07), 15, 3));
    /* 02: entradas e saídas reais */
    node_update(&node, 1U, false, 0U);
    CHECK(ASK(5, 2, 0, 0, 0, 8) == 6U && reply[3] == 0xAAU);
    CHECK(ASK(5, 2, 0, 1, 0, 3) == 6U && reply[3] == 0x05U);
    /* 04 */
    CHECK(ASK(5, 4, 0, 0, 0, 4) == 13U);
    CHECK(reply[2] == 8U && reply[3] == 0x09U && reply[4] == 0x60U);
    CHECK(reply[6] == 0x0AU && reply[8] == 0x0AU && reply[10] == 0U);
    CHECK(is_exception(ASK(5, 4, 0, 7, 0, 2), 4, 2));
    CHECK(is_exception(ASK(5, 4, 0, 0, 0, 0), 4, 3));
    CHECK(is_exception(ASK(5, 4, 0xFF, 0xFF, 0, 1), 4, 2));
    CHECK(is_exception(ASK(5, 4, 0, 0, 0, 126), 4, 3));
    /* 06, 10 e 03 */
    CHECK(ASK(5, 6, 0, 0, 0, 0x03) == 8U && node.command == 0x03U);
    CHECK(is_exception(ASK(5, 6, 0, 0, 0, 0x10), 6, 3));
    CHECK(is_exception(ASK(5, 6, 0, 1, 0, 99), 6, 3));
    CHECK(ASK(5, 16, 0, 0, 0, 2, 4, 0, 0x01, 0x03, 0xE8) == 8U);
    CHECK(node.command == 0x01U && node.timeout_ms == 1000U);
    CHECK(is_exception(ASK(5, 16, 0, 0, 0, 2, 4, 0, 0x02, 0, 1), 16, 3));
    CHECK(node.command == 0x01U);
    CHECK(ASK(5, 3, 0, 0, 0, 2) == 9U && reply[4] == 1U && reply[5] == 0x03U && reply[6] == 0xE8U);
    /* Função desconhecida, outro endereço, CRC errado e tamanho errado. */
    CHECK(is_exception(ASK(5, 43, 14, 1, 0), 43, 1) && !valid);
    CHECK(ASK(6, 5, 0, 0, 0xFF, 0) == 0U && !valid);
    CHECK(modbus_handle(&node, 5U, known, sizeof(known), reply, &valid) == 0U && !valid);
    CHECK(is_exception(ASK(5, 5, 0, 0, 0xFF), 5, 3));
    CHECK(is_exception(ASK(5, 16, 0, 0), 16, 3));
    /* Broadcast: escreve sem responder; leitura é ignorada. */
    CHECK(ASK(0, 6, 0, 0, 0, 0x0C) == 0U && valid && node.command == 0x0CU);
    CHECK(ASK(0, 4, 0, 0, 0, 1) == 0U && !valid);
    /* Bloqueio por falha devolve a exceção 4. */
    node_update(&node, 2U, false, 1U);
    CHECK(is_exception(ASK(5, 5, 0, 0, 0xFF, 0), 5, 4) && valid);
    CHECK(ASK(5, 6, 0, 0, 0, 0) == 8U && !node.fault_latched);
}

static void test_can(void)
{
    can_frame_t f = {.id = 0x105U, .length = 2U, .data = {0x03U, 0x07U}};
    ready_node();
    CHECK(canp_handle(&node, 5U, &f) && node.command == 0x03U);
    f.id = 0x106U;
    CHECK(!canp_handle(&node, 5U, &f));
    f = (can_frame_t){.id = 0x100U, .length = 2U, .data = {0x08U, 0x08U}};
    CHECK(canp_handle(&node, 5U, &f) && node.command == 0x0BU);
    f.data[1] = 0U;
    f.data[0] = 0U;
    CHECK(canp_handle(&node, 5U, &f) && node.command == 0x0BU);
    f.data[0] = 0x10U;
    CHECK(!canp_handle(&node, 5U, &f));
    f.data[0] = 0U;
    f.length = 1U;
    CHECK(!canp_handle(&node, 5U, &f));

    node.inputs = 0x06U;
    node_update(&node, 1U, false, 0U);
    canp_build_state(&node, 5U, &f);
    CHECK(f.id == 0x185U && f.length == 6U && f.data[0] == 6U && f.data[1] == 0x0BU);
    CHECK(f.data[4] == 0x60U && f.data[5] == 0x09U);
    node.uptime_s = 0x01020304U;
    canp_build_heartbeat(&node, 5U, &f);
    CHECK(f.id == 0x705U && f.data[0] == 1U && f.data[4] == 4U && f.data[7] == 1U);

    canp_schedule_t s = {0};
    CHECK(canp_state_due(&s, &node, 10U));
    canp_state_sent(&s, &node, 10U);
    CHECK(!canp_state_due(&s, &node, 400U));
    CHECK(canp_state_due(&s, &node, 510U));
    node.inputs = 0x07U;
    CHECK(!canp_state_due(&s, &node, 14U));
    CHECK(canp_state_due(&s, &node, 15U));
}

int run_tests(void)
{
    failures = 0;
    tests_run = 0;
    first_failed_line = 0;
    test_config();
    test_measure();
    test_inputs();
    test_outputs();
    test_fault();
    test_undervoltage();
    test_modbus();
    test_can();
    return failures;
}
