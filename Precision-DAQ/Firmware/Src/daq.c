#include "daq.h"

#include <string.h>

#include "sensors.h"

#define FULL_CODE   8388608.0 /* 2^23 */
#define R_REF       4020.0    /* R15 */
#define V_REF_MV    2500.0
#define TC_GAIN     32.0
#define SHUNT       49.9      /* R21 e R24 */
#define CJ_R0       1000.0    /* RT1 */
#define CJ_MIN_C    (-40.0)
#define CJ_MAX_C    100.0

/* Com 10 uA de teste e ganho 1. RTD bom: até 0,84 do fundo de escala; aberto: 1.
   Termopar bom: até 140 mV; aberto: metade de AVDD. */
#define RTD_OPEN_RATIO  0.95
#define TC_OPEN_MV      500.0
#define RTD_SHORT_RATIO 0.10 /* -200 °C já seria 0,185 */

/* Saltos de cerca de 5 °C */
#define RTD_JUMP_RATIO 0.02
#define TC_JUMP_MV     0.2

/* Laço: limites da NAMUR NE 43. Abaixo de 1 mA nem o transmissor está ligado. */
#define LOOP_OPEN_MA     1.0F
#define LOOP_UNDER_MA    3.6F
#define LOOP_OVER_MA     21.0F
#define LOOP_OVERLOAD_MA 30.0F /* o limitador da placa atua entre 36 e 39 mA */

#define ISO_MIN_MV 3000U
#define ISO_MAX_MV 3650U
/* Medida depois do diodo de entrada, que tira de 0,4 a 0,8 V: 9 V no borne
   ainda leem mais de 8,0 V com o erro do divisor. */
#define VIN_MIN_MV 7700U
#define VIN_MAX_MV 30000U
#define VIN_HYST_MV 300U

static const float NOT_A_NUMBER = __builtin_nanf("");

static void average_reset(average_t *a)
{
    a->count = 0U;
    a->next = 0U;
}

static float average_add(average_t *a, float x, uint32_t length)
{
    a->history[a->next] = x;
    a->next = (uint8_t)((a->next + 1U) % length);
    if (a->count < length) {
        a->count++;
    }
    float sum = 0.0F;
    for (uint32_t i = 0U; i < a->count; i++) {
        sum += a->history[i];
    }
    return sum / (float)a->count;
}

static void set_fault(daq_t *d, uint32_t channel, channel_state_t state)
{
    d->state[channel] = state;
    d->value[channel] = NOT_A_NUMBER;
    d->raw_valid[channel] = false;
    d->held[channel] = false;
    average_reset(&d->average[channel]);
}

/* Um mau contato pode abrir e fechar durante a medida, sem que o diagnóstico
   seguinte o veja. Por isso um salto grande espera a próxima leitura, com o
   valor anterior mantido, e a primeira leitura depois de um defeito é descartada.
   A leitura seguinte vale sempre: uma subida rápida real só atrasa uma varredura. */
static bool hold(daq_t *d, uint32_t channel, double raw, double jump)
{
    if ((d->state[channel] == CHANNEL_OPEN) || (d->state[channel] == CHANNEL_SHORT)) {
        d->state[channel] = CHANNEL_WAIT;
        return true;
    }
    const double change = raw - (double)d->last[channel];
    if (d->raw_valid[channel] && !d->held[channel] && ((change > jump) || (change < -jump))) {
        d->held[channel] = true;
        return true;
    }
    d->held[channel] = false;
    d->last[channel] = (float)raw;
    return false;
}

static float filter(daq_t *d, uint32_t channel, double raw)
{
    d->raw[channel] = average_add(&d->average[channel], (float)raw, d->config.average);
    d->raw_valid[channel] = true;
    return d->raw[channel];
}

static float corrected(const daq_t *d, uint32_t channel)
{
    const correction_t *k = &d->config.cal[channel];
    return d->raw_valid[channel] ? (d->raw[channel] * k->gain + k->offset) : NOT_A_NUMBER;
}

static void reset_channel(daq_t *d, uint32_t channel, bool enabled)
{
    set_fault(d, channel, enabled ? CHANNEL_WAIT : CHANNEL_OFF);
}

static bool channel_enabled(const daq_t *d, uint32_t channel)
{
    switch (channel) {
    case CH_RTD: return d->config.rtd != RTD_OFF;
    case CH_LOOP1: return (d->config.loops & 1U) != 0U;
    case CH_LOOP2: return (d->config.loops & 2U) != 0U;
    default: return d->config.tc != TC_OFF; /* o termopar e a junta fria */
    }
}

void daq_init(daq_t *d, const config_t *c)
{
    (void)memset(d, 0, sizeof *d);
    d->config = *c;
    for (uint32_t i = 0U; i < CH_COUNT; i++) {
        reset_channel(d, i, channel_enabled(d, i));
    }
}

static void process_cj(daq_t *d, double ratio, uint8_t status)
{
    double celsius = 0.0;
    const double relative = ratio * R_REF / CJ_R0;
    if ((status & ADC_STATUS_NO_REF) != 0U) {
        set_fault(d, CH_CJ, CHANNEL_OPEN);
    } else if (relative < RTD_SHORT_RATIO) {
        set_fault(d, CH_CJ, CHANNEL_SHORT);
    } else if (!rtd_celsius(relative, &celsius) || (celsius > CJ_MAX_C)) {
        set_fault(d, CH_CJ, (relative < 1.0) ? CHANNEL_UNDER : CHANNEL_OVER);
    } else if (celsius < CJ_MIN_C) {
        set_fault(d, CH_CJ, CHANNEL_UNDER);
    } else {
        d->value[CH_CJ] = filter(d, CH_CJ, celsius) + d->config.cj_offset;
        d->state[CH_CJ] = CHANNEL_OK;
    }
}

static void process_tc(daq_t *d, double test_mv, uint8_t test_status)
{
    const tc_type_t type = (tc_type_t)d->config.tc;
    if ((test_mv > TC_OPEN_MV) || ((test_status & ADC_STATUS_RAILS) != 0U)) {
        set_fault(d, CH_TC, CHANNEL_OPEN);
        return;
    }
    if (hold(d, CH_TC, d->pending, TC_JUMP_MV)) {
        return;
    }
    (void)filter(d, CH_TC, d->pending);
    d->value[CH_TC] = NOT_A_NUMBER;
    if (d->state[CH_CJ] != CHANNEL_OK) {
        d->state[CH_TC] = CHANNEL_CJ_FAULT;
        return;
    }
    const double total = (double)corrected(d, CH_TC) + tc_millivolts(type, (double)d->value[CH_CJ]);
    double celsius = 0.0;
    if (tc_celsius(type, total, &celsius)) {
        d->value[CH_TC] = (float)celsius;
        d->state[CH_TC] = CHANNEL_OK;
    } else {
        d->state[CH_TC] = (total < 0.0) ? CHANNEL_UNDER : CHANNEL_OVER;
    }
}

static void process_rtd(daq_t *d, double test_ratio, uint8_t test_status)
{
    const uint8_t status = (uint8_t)(d->pending_status | test_status);
    const double r0 = (d->config.rtd == RTD_PT100) ? 100.0 : 1000.0;
    if (((status & ADC_STATUS_NO_REF) != 0U) || ((test_status & ADC_STATUS_RAILS) != 0U) ||
        (test_ratio > RTD_OPEN_RATIO)) {
        set_fault(d, CH_RTD, CHANNEL_OPEN);
        return;
    }
    if (d->pending < RTD_SHORT_RATIO * r0) {
        set_fault(d, CH_RTD, CHANNEL_SHORT);
        return;
    }
    if (hold(d, CH_RTD, d->pending, RTD_JUMP_RATIO * r0)) {
        return;
    }
    (void)filter(d, CH_RTD, d->pending);
    d->value[CH_RTD] = NOT_A_NUMBER;
    const double relative = (double)corrected(d, CH_RTD) / r0;
    double celsius = 0.0;
    if (rtd_celsius(relative, &celsius)) {
        d->value[CH_RTD] = (float)celsius;
        d->state[CH_RTD] = CHANNEL_OK;
    } else {
        d->state[CH_RTD] = (relative < 1.0) ? CHANNEL_UNDER : CHANNEL_OVER;
    }
}

static void process_loop(daq_t *d, uint32_t channel, double ratio)
{
    (void)filter(d, channel, ratio * V_REF_MV / SHUNT);
    const float ma = corrected(d, channel);
    /* A corrente é publicada mesmo fora da faixa: ajuda a achar o defeito. */
    d->value[channel] = ma;
    if (ma < LOOP_OPEN_MA) {
        d->state[channel] = CHANNEL_OPEN;
    } else if (ma < LOOP_UNDER_MA) {
        d->state[channel] = CHANNEL_UNDER;
    } else if (ma > LOOP_OVERLOAD_MA) {
        d->state[channel] = CHANNEL_OVERLOAD;
    } else if (ma > LOOP_OVER_MA) {
        d->state[channel] = CHANNEL_OVER;
    } else {
        d->state[channel] = CHANNEL_OK;
    }
}

static uint16_t to_mv(double ratio)
{
    const double mv = ratio * V_REF_MV * 4.0;
    return (mv > 0.0) ? (uint16_t)(mv + 0.5) : 0U;
}

void daq_sample(daq_t *d, step_t step, int32_t code, uint8_t status)
{
    const double ratio = (double)code / FULL_CODE;
    switch (step) {
    case STEP_CJ:
        process_cj(d, ratio, status);
        break;
    case STEP_TC:
        d->pending = ratio * V_REF_MV / TC_GAIN;
        break;
    case STEP_TC_DIAG:
        process_tc(d, ratio * V_REF_MV, status);
        break;
    case STEP_RTD:
        d->pending = ratio * R_REF / (double)plan_rtd_gain(d->config.rtd);
        d->pending_status = status;
        break;
    case STEP_RTD_DIAG:
        process_rtd(d, ratio, status);
        break;
    case STEP_LOOP1:
        process_loop(d, CH_LOOP1, ratio);
        break;
    case STEP_LOOP2:
        process_loop(d, CH_LOOP2, ratio);
        break;
    case STEP_AVDD:
        d->avdd_mv = to_mv(ratio);
        break;
    case STEP_DVDD:
        d->dvdd_mv = to_mv(ratio);
        break;
    case STEP_TEMP:
        /* 129 mV a 25 °C e 0,403 mV/°C */
        d->adc_temp_dc = (int16_t)(250.0 + (ratio * V_REF_MV - 129.0) / 0.0403);
        break;
    default:
        break;
    }
}

static void set_flag(daq_t *d, uint16_t flag, bool on)
{
    d->base_flags = (uint16_t)(on ? (d->base_flags | flag) : (d->base_flags & ~(uint32_t)flag));
}

void daq_scan_done(daq_t *d)
{
    d->scans++;
    set_flag(d, FLAG_ISO_SUPPLY,
             (d->avdd_mv < ISO_MIN_MV) || (d->avdd_mv > ISO_MAX_MV) || (d->dvdd_mv < ISO_MIN_MV) ||
                 (d->dvdd_mv > ISO_MAX_MV));
}

void daq_adc_lost(daq_t *d)
{
    set_flag(d, FLAG_ADC, true);
    for (uint32_t i = 0U; i < CH_COUNT; i++) {
        if (channel_enabled(d, i)) {
            set_fault(d, i, CHANNEL_NO_ADC);
        }
    }
}

void daq_adc_found(daq_t *d)
{
    set_flag(d, FLAG_ADC, false);
    for (uint32_t i = 0U; i < CH_COUNT; i++) {
        if (d->state[i] == CHANNEL_NO_ADC) {
            d->state[i] = CHANNEL_WAIT;
        }
    }
}

void daq_supply(daq_t *d, bool valid, uint32_t vin_mv)
{
    d->vin_mv = valid ? vin_mv : 0U;
    const uint32_t margin = ((d->base_flags & FLAG_VIN) != 0U) ? VIN_HYST_MV : 0U;
    set_flag(d, FLAG_VIN,
             !valid || (vin_mv < VIN_MIN_MV + margin) || (vin_mv > VIN_MAX_MV - margin));
}

void daq_set_inputs(daq_t *d, uint8_t rtd, uint8_t tc, uint8_t loops, uint8_t average)
{
    const config_t old = d->config;
    d->config.rtd = rtd;
    d->config.tc = tc;
    d->config.loops = loops;
    d->config.average = average;
    for (uint32_t i = 0U; i < CH_COUNT; i++) {
        const bool changed =
            (i == CH_RTD) ? (old.rtd != rtd)
            : (i == CH_LOOP1) ? (((old.loops ^ loops) & 1U) != 0U)
            : (i == CH_LOOP2) ? (((old.loops ^ loops) & 2U) != 0U)
                              : (old.tc != tc);
        if (changed) {
            reset_channel(d, i, channel_enabled(d, i));
        } else if (old.average != average) {
            average_reset(&d->average[i]);
        }
    }
    d->cal_low_ready = false;
}

/* Distância mínima entre os dois pontos, para o ruído não virar erro de ganho. */
static const float cal_span_min[CAL_CHANNELS] = {
    [CH_RTD] = 20.0F, [CH_TC] = 10.0F, [CH_LOOP1] = 4.0F, [CH_LOOP2] = 4.0F};

static bool calibrate(daq_t *d, bool high)
{
    const uint32_t channel = d->cal_channel;
    const float reference = d->cal_reference;
    if ((channel >= CH_COUNT) || !d->raw_valid[channel]) {
        return false;
    }
    if (channel == CH_CJ) {
        config_t trial = d->config;
        trial.cj_offset = reference - d->raw[CH_CJ];
        if (high || !config_valid(&trial)) {
            return false;
        }
        d->config.cj_offset = trial.cj_offset;
        d->result = RESULT_APPLIED;
        return true;
    }
    if (!high) {
        d->cal_low_ready = true;
        d->cal_low_channel = (uint16_t)channel;
        d->cal_low_raw = d->raw[channel];
        d->cal_low_reference = reference;
        d->result = RESULT_POINT;
        return true;
    }
    if (!d->cal_low_ready || (d->cal_low_channel != channel) ||
        !(reference - d->cal_low_reference >= cal_span_min[channel]) ||
        !(d->raw[channel] - d->cal_low_raw >= 0.5F * cal_span_min[channel])) {
        return false;
    }
    correction_t k;
    k.gain = (reference - d->cal_low_reference) / (d->raw[channel] - d->cal_low_raw);
    k.offset = d->cal_low_reference - k.gain * d->cal_low_raw;
    if (!config_correction_valid(channel, &k)) {
        return false;
    }
    d->config.cal[channel] = k;
    d->cal_low_ready = false;
    d->result = RESULT_APPLIED;
    return true;
}

bool daq_command(daq_t *d, command_t command)
{
    bool ok = true;
    switch (command) {
    case COMMAND_CAL_LOW:
    case COMMAND_CAL_HIGH:
        ok = calibrate(d, command == COMMAND_CAL_HIGH);
        break;
    case COMMAND_CAL_CLEAR: {
        const config_t factory = config_default();
        if (d->cal_channel < CAL_CHANNELS) {
            d->config.cal[d->cal_channel] = factory.cal[d->cal_channel];
        } else if (d->cal_channel == CH_CJ) {
            d->config.cj_offset = factory.cj_offset;
        } else {
            ok = false;
        }
        d->cal_low_ready = false;
        if (ok) {
            d->result = RESULT_APPLIED;
        }
        break;
    }
    case COMMAND_SAVE:
    case COMMAND_RESTART:
        d->request = command;
        break;
    default:
        ok = false;
        break;
    }
    if (!ok) {
        d->result = RESULT_REJECTED;
    } else if (d->result == RESULT_APPLIED) {
        set_flag(d, FLAG_UNSAVED, true);
    }
    return ok;
}

uint16_t daq_flags(const daq_t *d)
{
    uint32_t flags = d->base_flags;
    for (uint32_t i = 0U; i < CH_COUNT; i++) {
        if (d->state[i] > CHANNEL_OK) {
            flags |= FLAG_CHANNEL;
        }
    }
    return (uint16_t)flags;
}

float daq_rtd_ohms(const daq_t *d)
{
    return corrected(d, CH_RTD);
}

float daq_tc_millivolts(const daq_t *d)
{
    return corrected(d, CH_TC);
}
