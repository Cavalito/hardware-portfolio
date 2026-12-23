#include "modbus.h"

#include <string.h>

enum { EX_NONE = 0, EX_FUNCTION = 1, EX_ADDRESS = 2, EX_VALUE = 3, EX_DEVICE = 4 };

#define READ_HOLDING   3U
#define READ_INPUT     4U
#define WRITE_ONE      6U
#define WRITE_MULTIPLE 16U
#define MAX_READ_REGS  125U
#define MAX_WRITE_REGS 123U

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

/* Metade de um float IEEE 754, a mais significativa primeiro. */
static uint16_t float_word(float value, uint32_t index)
{
    uint32_t bits;
    (void)memcpy(&bits, &value, sizeof bits);
    return (uint16_t)((index == 0U) ? (bits >> 16) : bits);
}

static uint16_t input_register(const daq_t *d, uint32_t index)
{
    if ((index >= INPUT_STATES) && (index < INPUT_VALUES)) {
        return (uint16_t)d->state[index - INPUT_STATES];
    }
    if ((index >= INPUT_VALUES) && (index < INPUT_RTD_OHMS)) {
        const uint32_t word = index - INPUT_VALUES;
        return float_word(d->value[word / 2U], word % 2U);
    }
    switch (index) {
    case INPUT_FLAGS: return daq_flags(d);
    case INPUT_RTD_OHMS:
    case INPUT_RTD_OHMS + 1: return float_word(daq_rtd_ohms(d), index - INPUT_RTD_OHMS);
    case INPUT_TC_MV:
    case INPUT_TC_MV + 1: return float_word(daq_tc_millivolts(d), index - INPUT_TC_MV);
    case INPUT_VIN: return (uint16_t)(d->vin_mv / 10U);
    case INPUT_AVDD: return d->avdd_mv;
    case INPUT_DVDD: return d->dvdd_mv;
    case INPUT_ADC_TEMP: return (uint16_t)d->adc_temp_dc;
    case INPUT_SCANS: return d->scans;
    case INPUT_ADC_ERRORS: return d->adc_errors;
    case INPUT_UPTIME: return (uint16_t)(d->uptime_s >> 16);
    case INPUT_UPTIME + 1: return (uint16_t)d->uptime_s;
    case INPUT_RESULT: return (uint16_t)d->result;
    default: return DAQ_VERSION;
    }
}

static uint16_t holding_register(const daq_t *d, uint32_t index)
{
    switch (index) {
    case HOLDING_ADDRESS: return d->config.address;
    case HOLDING_BAUD: return d->config.baud_index;
    case HOLDING_RTD: return d->config.rtd;
    case HOLDING_TC: return d->config.tc;
    case HOLDING_LOOPS: return d->config.loops;
    case HOLDING_AVERAGE: return d->config.average;
    case HOLDING_CAL_CHANNEL: return d->cal_channel;
    case HOLDING_CAL_REFERENCE:
    case HOLDING_CAL_REFERENCE + 1:
        return float_word(d->cal_reference, index - HOLDING_CAL_REFERENCE);
    default: return 0U; /* o comando não fica guardado */
    }
}

static uint32_t check_range(uint32_t start, uint32_t count, uint32_t max_count, uint32_t size)
{
    if ((count == 0U) || (count > max_count)) {
        return EX_VALUE;
    }
    return ((start + count) > size) ? EX_ADDRESS : EX_NONE;
}

static uint32_t read_registers(const daq_t *d, bool holding, const uint8_t *pdu, uint8_t *out,
                               size_t *out_length)
{
    const uint32_t start = get16(&pdu[1]);
    const uint32_t count = get16(&pdu[3]);
    const uint32_t error =
        check_range(start, count, MAX_READ_REGS, holding ? HOLDING_COUNT : INPUT_COUNT);
    if (error != EX_NONE) {
        return error;
    }
    out[1] = (uint8_t)(2U * count);
    for (uint32_t i = 0U; i < count; i++) {
        put16(&out[2U + 2U * i],
              holding ? holding_register(d, start + i) : input_register(d, start + i));
    }
    *out_length = 2U + 2U * count;
    return EX_NONE;
}

/* Copia os valores novos sobre os atuais, valida o conjunto e só então aplica:
   nada é escrito pela metade. O comando, se houver, é o último. */
static uint32_t write_registers(daq_t *d, uint32_t start, uint32_t count, const uint8_t *data)
{
    uint16_t value[HOLDING_COUNT];
    for (uint32_t i = 0U; i < HOLDING_COUNT; i++) {
        value[i] = holding_register(d, i);
    }
    for (uint32_t i = 0U; i < count; i++) {
        value[start + i] = get16(&data[2U * i]);
    }

    config_t trial = d->config;
    for (uint32_t i = HOLDING_ADDRESS; i <= HOLDING_AVERAGE; i++) {
        if (value[i] > 0xFFU) {
            return EX_VALUE;
        }
    }
    trial.address = (uint8_t)value[HOLDING_ADDRESS];
    trial.baud_index = (uint8_t)value[HOLDING_BAUD];
    trial.rtd = (uint8_t)value[HOLDING_RTD];
    trial.tc = (uint8_t)value[HOLDING_TC];
    trial.loops = (uint8_t)value[HOLDING_LOOPS];
    trial.average = (uint8_t)value[HOLDING_AVERAGE];
    if (!config_valid(&trial) || (value[HOLDING_CAL_CHANNEL] >= CH_COUNT) ||
        (value[HOLDING_COMMAND] > COMMAND_RESTART)) {
        return EX_VALUE;
    }

    const bool inputs_changed = (trial.rtd != d->config.rtd) || (trial.tc != d->config.tc) ||
                                (trial.loops != d->config.loops) ||
                                (trial.average != d->config.average);
    if (inputs_changed || (trial.address != d->config.address) ||
        (trial.baud_index != d->config.baud_index)) {
        d->base_flags |= FLAG_UNSAVED;
    }
    d->config.address = trial.address;
    d->config.baud_index = trial.baud_index;
    if (inputs_changed) {
        daq_set_inputs(d, trial.rtd, trial.tc, trial.loops, trial.average);
    }
    const uint32_t bits =
        ((uint32_t)value[HOLDING_CAL_REFERENCE] << 16) | value[HOLDING_CAL_REFERENCE + 1];
    (void)memcpy(&d->cal_reference, &bits, sizeof bits);
    d->cal_channel = value[HOLDING_CAL_CHANNEL];

    if (value[HOLDING_COMMAND] != COMMAND_NONE) {
        return daq_command(d, (command_t)value[HOLDING_COMMAND]) ? EX_NONE : EX_DEVICE;
    }
    return EX_NONE;
}

static uint32_t write_request(daq_t *d, const uint8_t *pdu, size_t length)
{
    const uint32_t start = get16(&pdu[1]);
    if (pdu[0] == WRITE_ONE) {
        return (start >= HOLDING_COUNT) ? EX_ADDRESS : write_registers(d, start, 1U, &pdu[3]);
    }
    const uint32_t count = get16(&pdu[3]);
    const uint32_t bytes = pdu[5];
    if ((bytes != 2U * count) || (length != 6U + bytes)) {
        return EX_VALUE;
    }
    const uint32_t error = check_range(start, count, MAX_WRITE_REGS, HOLDING_COUNT);
    return (error != EX_NONE) ? error : write_registers(d, start, count, &pdu[6]);
}

size_t modbus_handle(daq_t *d, uint8_t address, const uint8_t *request, size_t length,
                     uint8_t reply[MODBUS_MAX_FRAME], bool *valid)
{
    *valid = false;
    if ((length < 4U) || (length > MODBUS_MAX_FRAME)) {
        return 0U;
    }
    const uint16_t received =
        (uint16_t)(((uint32_t)request[length - 1U] << 8) | request[length - 2U]);
    if (modbus_crc(request, length - 2U) != received) {
        return 0U;
    }
    /* Sem broadcast: configurar todas as placas de uma vez daria o mesmo endereço a elas. */
    if (request[0] != address) {
        return 0U;
    }

    const uint8_t *pdu = &request[1];
    const size_t pdu_length = length - 3U;
    const uint8_t function = pdu[0];
    const bool is_write = (function == WRITE_ONE) || (function == WRITE_MULTIPLE);
    const bool is_read = (function == READ_HOLDING) || (function == READ_INPUT);

    uint8_t *out = &reply[1];
    size_t out_length = 5U; /* nas escritas, a resposta repete os 5 primeiros bytes */
    uint32_t error;
    if (!is_write && !is_read) {
        error = EX_FUNCTION;
    } else if ((function == WRITE_MULTIPLE) ? (pdu_length < 8U) : (pdu_length != 5U)) {
        error = EX_VALUE;
    } else if (is_read) {
        error = read_registers(d, function == READ_HOLDING, pdu, out, &out_length);
    } else {
        error = write_request(d, pdu, pdu_length);
    }
    *valid = (error == EX_NONE) || (error == EX_DEVICE);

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
