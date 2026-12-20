#include "modbus.h"

#include <string.h>

enum { EX_NONE = 0, EX_FUNCTION = 1, EX_ADDRESS = 2, EX_VALUE = 3, EX_DEVICE = 4 };

#define COILS            NODE_CHANNELS
#define DISCRETE_INPUTS  8U /* 0 a 3: entradas; 4 a 7: saídas de fato ligadas */
#define INPUT_REGISTERS  8U
#define HOLDING          2U
#define MAX_READ_BITS    2000U
#define MAX_READ_REGS    125U
#define MAX_WRITE_BITS   1968U
#define MAX_WRITE_REGS   123U

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(((uint32_t)p[0] << 8) | p[1]);
}

static void put16(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

uint16_t modbus_crc(const uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFU;
    for (size_t i = 0U; i < length; i++) {
        crc ^= data[i];
        for (uint32_t bit = 0U; bit < 8U; bit++) {
            crc = ((crc & 1U) != 0U) ? ((crc >> 1) ^ 0xA001U) : (crc >> 1);
        }
    }
    return (uint16_t)crc;
}

static uint16_t input_register(const node_t *node, uint32_t index)
{
    switch (index) {
    case 0U: return (uint16_t)(node->vin_mv / 10U);
    case 1U: return node->inputs;
    case 2U: return node->outputs;
    case 3U: return node_flags(node);
    case 4U: return node->fault_count;
    case 5U: return (uint16_t)(node->uptime_s >> 16);
    case 6U: return (uint16_t)node->uptime_s;
    default: return NODE_VERSION;
    }
}

static uint16_t holding_register(const node_t *node, uint32_t index)
{
    return (index == 0U) ? node->command : node->timeout_ms;
}

static bool holding_value_ok(uint32_t index, uint16_t value)
{
    if (index == 0U) {
        return value <= NODE_CHANNEL_MASK;
    }
    return (value >= NODE_TIMEOUT_MIN_MS) && (value <= NODE_TIMEOUT_MAX_MS);
}

static uint32_t check_range(uint32_t start, uint32_t count, uint32_t max_count, uint32_t size)
{
    if ((count == 0U) || (count > max_count)) {
        return EX_VALUE;
    }
    return ((start + count) > size) ? EX_ADDRESS : EX_NONE;
}

static uint32_t read_bits(uint32_t bits, uint32_t size, const uint8_t *pdu, uint8_t *out,
                          size_t *out_length)
{
    const uint32_t start = get16(&pdu[1]);
    const uint32_t count = get16(&pdu[3]);
    const uint32_t error = check_range(start, count, MAX_READ_BITS, size);
    if (error != EX_NONE) {
        return error;
    }
    /* O mapa tem no máximo 8 bits: a resposta cabe em um byte. */
    out[1] = 1U;
    out[2] = (uint8_t)((bits >> start) & ((1UL << count) - 1U));
    *out_length = 3U;
    return EX_NONE;
}

static uint32_t read_registers(const node_t *node, bool holding, const uint8_t *pdu, uint8_t *out,
                               size_t *out_length)
{
    const uint32_t start = get16(&pdu[1]);
    const uint32_t count = get16(&pdu[3]);
    const uint32_t error =
        check_range(start, count, MAX_READ_REGS, holding ? HOLDING : INPUT_REGISTERS);
    if (error != EX_NONE) {
        return error;
    }
    out[1] = (uint8_t)(2U * count);
    for (uint32_t i = 0U; i < count; i++) {
        put16(&out[2U + 2U * i], holding ? holding_register(node, start + i)
                                         : input_register(node, start + i));
    }
    *out_length = 2U + 2U * count;
    return EX_NONE;
}

static uint32_t write_one(node_t *node, bool coil, const uint8_t *pdu)
{
    const uint32_t index = get16(&pdu[1]);
    const uint16_t value = get16(&pdu[3]);
    if (coil) {
        if ((value != 0x0000U) && (value != 0xFF00U)) {
            return EX_VALUE;
        }
        if (index >= COILS) {
            return EX_ADDRESS;
        }
        const uint8_t bit = (uint8_t)(1UL << index);
        return node_command(node, bit, (value != 0U) ? bit : 0U) ? EX_NONE : EX_DEVICE;
    }
    if (index >= HOLDING) {
        return EX_ADDRESS;
    }
    if (!holding_value_ok(index, value)) {
        return EX_VALUE;
    }
    if (index == 0U) {
        return node_command(node, NODE_CHANNEL_MASK, (uint8_t)value) ? EX_NONE : EX_DEVICE;
    }
    node->timeout_ms = value;
    return EX_NONE;
}

static uint32_t write_coils(node_t *node, const uint8_t *pdu, size_t length)
{
    const uint32_t start = get16(&pdu[1]);
    const uint32_t count = get16(&pdu[3]);
    const uint32_t bytes = pdu[5];
    if ((bytes != (count + 7U) / 8U) || (length != 6U + bytes)) {
        return EX_VALUE;
    }
    const uint32_t error = check_range(start, count, MAX_WRITE_BITS, COILS);
    if (error != EX_NONE) {
        return error;
    }
    const uint32_t mask = ((1UL << count) - 1U) << start;
    const uint32_t value = (uint32_t)pdu[6] << start;
    return node_command(node, (uint8_t)mask, (uint8_t)(value & mask)) ? EX_NONE : EX_DEVICE;
}

static uint32_t write_registers(node_t *node, const uint8_t *pdu, size_t length)
{
    const uint32_t start = get16(&pdu[1]);
    const uint32_t count = get16(&pdu[3]);
    const uint32_t bytes = pdu[5];
    if ((bytes != 2U * count) || (length != 6U + bytes)) {
        return EX_VALUE;
    }
    const uint32_t error = check_range(start, count, MAX_WRITE_REGS, HOLDING);
    if (error != EX_NONE) {
        return error;
    }
    /* Tudo é validado antes, para não escrever pela metade. */
    for (uint32_t i = 0U; i < count; i++) {
        if (!holding_value_ok(start + i, get16(&pdu[6U + 2U * i]))) {
            return EX_VALUE;
        }
    }
    for (uint32_t i = 0U; i < count; i++) {
        const uint16_t value = get16(&pdu[6U + 2U * i]);
        if ((start + i) == 0U) {
            if (!node_command(node, NODE_CHANNEL_MASK, (uint8_t)value)) {
                return EX_DEVICE;
            }
        } else {
            node->timeout_ms = value;
        }
    }
    return EX_NONE;
}

size_t modbus_handle(node_t *node, uint8_t address, const uint8_t *request, size_t length,
                     uint8_t reply[MODBUS_MAX_FRAME], bool *valid)
{
    *valid = false;
    if ((length < 4U) || (length > MODBUS_MAX_FRAME)) {
        return 0U;
    }
    const uint16_t received = (uint16_t)(((uint32_t)request[length - 1U] << 8) |
                                         request[length - 2U]);
    if (modbus_crc(request, length - 2U) != received) {
        return 0U;
    }
    const bool broadcast = request[0] == 0U;
    if (!broadcast && (request[0] != address)) {
        return 0U;
    }

    const uint8_t *pdu = &request[1];
    const size_t pdu_length = length - 3U;
    const uint8_t function = pdu[0];
    const bool is_write = (function == 5U) || (function == 6U) || (function == 15U) ||
                          (function == 16U);
    if (broadcast && !is_write) {
        return 0U;
    }

    uint8_t *out = &reply[1];
    size_t out_length = 5U; /* nas escritas, a resposta repete os 5 primeiros bytes */
    uint32_t error;
    const bool multiple = (function == 15U) || (function == 16U);
    const bool known = is_write || ((function >= 1U) && (function <= 4U));

    if (!known) {
        error = EX_FUNCTION;
    } else if (multiple ? (pdu_length < 7U) : (pdu_length != 5U)) {
        error = EX_VALUE;
    } else {
        switch (function) {
        case 1U:
            error = read_bits(node->command, COILS, pdu, out, &out_length);
            break;
        case 2U:
            error = read_bits(node->inputs | ((uint32_t)node->outputs << 4), DISCRETE_INPUTS, pdu,
                              out, &out_length);
            break;
        case 3U:
            error = read_registers(node, true, pdu, out, &out_length);
            break;
        case 4U:
            error = read_registers(node, false, pdu, out, &out_length);
            break;
        case 5U:
            error = write_one(node, true, pdu);
            break;
        case 6U:
            error = write_one(node, false, pdu);
            break;
        case 15U:
            error = write_coils(node, pdu, pdu_length);
            break;
        default:
            error = write_registers(node, pdu, pdu_length);
            break;
        }
    }

    /* Um comando recusado por bloqueio ainda prova que o mestre está presente. */
    *valid = (error == EX_NONE) || (error == EX_DEVICE);
    if (broadcast) {
        return 0U;
    }

    reply[0] = address;
    if (error != EX_NONE) {
        out[0] = (uint8_t)(function | 0x80U);
        out[1] = (uint8_t)error;
        out_length = 2U;
    } else if (is_write) {
        (void)memcpy(out, pdu, 5U);
    } else {
        out[0] = function;
    }
    const uint16_t crc = modbus_crc(reply, out_length + 1U);
    reply[out_length + 1U] = (uint8_t)crc;
    reply[out_length + 2U] = (uint8_t)(crc >> 8);
    return out_length + 3U;
}
