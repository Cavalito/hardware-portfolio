/* Testes da lógica que não depende do hardware. */
#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "../Inc/config.h"
#include "../Inc/daq.h"
#include "../Inc/modbus.h"
#include "../Inc/plan.h"
#include "../Inc/sensors.h"
#include "its90_table.h"

int run_tests(void);
int tests_run;
int first_failed_line;
static int failures;

static void check(bool ok, int line)
{
    tests_run++;
    if (!ok) {
        if (failures == 0) {
            first_failed_line = line;
        }
        failures++;
    }
}
#define CHECK(x) check((x), __LINE__)
#define NEAR(a, b, tol) CHECK(fabs((double)(a) - (double)(b)) <= (tol))

/* ---- IEC 60751 ---- */
static void test_rtd(void)
{
    /* PT100, tabela da norma, em Ω com duas casas */
    static const struct { double c, ohm; } table[] = {
        {-200, 18.52}, {-150, 39.72}, {-100, 60.26}, {-50, 80.31}, {0, 100.00},  {50, 119.40},
        {100, 138.51}, {150, 157.33}, {200, 175.86}, {250, 194.10}, {300, 212.05}, {350, 229.72},
        {400, 247.09}, {500, 280.98}, {600, 313.71}, {700, 345.28}, {800, 375.70}, {850, 390.48}};
    for (unsigned i = 0; i < sizeof table / sizeof table[0]; i++) {
        double c = 0.0;
        NEAR(100.0 * rtd_ratio(table[i].c), table[i].ohm, 0.00501);
        CHECK(rtd_celsius(rtd_ratio(table[i].c), &c));
        NEAR(c, table[i].c, 0.0001);
    }
    double c = 0.0;
    CHECK(!rtd_celsius(0.18, &c));
    CHECK(!rtd_celsius(3.91, &c));
    CHECK(!rtd_celsius((double)NAN, &c));
}

/* ---- ITS-90 ---- */
static void test_tc_type(tc_type_t type, const int32_t *uv, unsigned count)
{
    double worst_mv = 0.0;
    double worst_c = 0.0;
    for (unsigned i = 0; i < count; i++) {
        const double c = -200.0 + 10.0 * i;
        const double mv = tc_millivolts(type, c);
        double back = 0.0;
        const double error = fabs(mv - uv[i] / 1000.0);
        worst_mv = (error > worst_mv) ? error : worst_mv;
        CHECK(tc_celsius(type, mv, &back));
        worst_c = (fabs(back - c) > worst_c) ? fabs(back - c) : worst_c;
    }
    CHECK(worst_mv <= 0.000501); /* meia unidade da última casa da tabela */
    CHECK(worst_c <= 0.0002);
    double c = 0.0;
    CHECK(!tc_celsius(type, tc_millivolts(type, tc_min_c(type)) - 0.01, &c));
    CHECK(!tc_celsius(type, tc_millivolts(type, tc_max_c(type)) + 0.01, &c));
    CHECK(!tc_celsius(type, (double)NAN, &c));
}
#define TC_TABLE(type, t) test_tc_type(type, t, sizeof t / sizeof t[0])

static void test_tc(void)
{
    TC_TABLE(TC_K, its90_k);
    TC_TABLE(TC_J, its90_j);
    TC_TABLE(TC_T, its90_t);
    TC_TABLE(TC_N, its90_n);
}

/* ---- configuração ---- */
static void test_config(void)
{
    config_t c = config_default();
    CHECK(config_valid(&c));
    CHECK((c.address == 1U) && (config_baud(c.baud_index) == 19200U));
    CHECK(config_baud(3U) == 115200U);
    c.address = 0U;
    CHECK(!config_valid(&c));
    c.address = 247U;
    CHECK(config_valid(&c));
    c.address = 248U;
    CHECK(!config_valid(&c));
    c = config_default();
    c.average = 17U;
    CHECK(!config_valid(&c));
    c = config_default();
    c.cal[CH_LOOP1].gain = 1.02F;
    CHECK(!config_valid(&c));
    c.cal[CH_LOOP1].gain = NAN;
    CHECK(!config_valid(&c));
    c = config_default();
    c.cj_offset = NAN;
    CHECK(!config_valid(&c));
}

/* ---- registradores do conversor ---- */
static void test_plan(void)
{
    config_t c = config_default();
    plan_t p;
    static const uint8_t rtd100[PLAN_REGS] = {0x01, 0x8B, 0xB4, 0x52, 0x04, 0xF3, 0x20, 0x13};
    static const uint8_t tc[PLAN_REGS] = {0x45, 0x8D, 0xB4, 0x3A, 0x00, 0xFF, 0x20, 0x13};
    static const uint8_t cj[PLAN_REGS] = {0x92, 0x88, 0xB4, 0x52, 0x04, 0xF8, 0x20, 0x13};
    static const uint8_t loop2[PLAN_REGS] = {0x7C, 0x80, 0xB4, 0x3A, 0x00, 0xFF, 0x20, 0x13};
    static const uint8_t diag[PLAN_REGS] = {0x01, 0xA8, 0x39, 0x52, 0x84, 0xF3, 0x20, 0xF3};
    CHECK(plan_step(STEP_RTD, &c, &p) && (memcmp(p.reg, rtd100, sizeof rtd100) == 0));
    CHECK(plan_step(STEP_TC, &c, &p) && (memcmp(p.reg, tc, sizeof tc) == 0));
    CHECK(plan_step(STEP_CJ, &c, &p) && (memcmp(p.reg, cj, sizeof cj) == 0));
    CHECK(plan_step(STEP_LOOP2, &c, &p) && (memcmp(p.reg, loop2, sizeof loop2) == 0));
    CHECK(plan_step(STEP_RTD_DIAG, &c, &p) && (memcmp(p.reg, diag, sizeof diag) == 0));
    c.rtd = RTD_PT1000;
    CHECK(plan_step(STEP_RTD, &c, &p) && (p.reg[1] == 0x88U));
    c.rtd = RTD_OFF;
    c.tc = TC_OFF;
    c.loops = 2U;
    CHECK(!plan_step(STEP_RTD, &c, &p) && !plan_step(STEP_RTD_DIAG, &c, &p));
    CHECK(!plan_step(STEP_TC, &c, &p) && !plan_step(STEP_CJ, &c, &p));
    CHECK(!plan_step(STEP_LOOP1, &c, &p) && plan_step(STEP_LOOP2, &c, &p));
    CHECK(p.reg[6] == 0U); /* sem termopar, sem polarização */
    CHECK(plan_step(STEP_AVDD, &c, &p) && plan_step(STEP_DVDD, &c, &p) &&
          plan_step(STEP_TEMP, &c, &p));
}

/* ---- aquisição ---- */
static daq_t d;

static int32_t code_of(double ratio)
{
    const double x = ratio * 8388608.0;
    return (int32_t)((x > 8388607.0) ? 8388607.0 : (x < -8388608.0) ? -8388608.0 : x);
}

static void feed_cj(double celsius)
{
    daq_sample(&d, STEP_CJ, code_of(1000.0 * rtd_ratio(celsius) / 4020.0), 0U);
}

static void feed_tc_once(double mv)
{
    daq_sample(&d, STEP_TC, code_of(mv * 32.0 / 2500.0), 0U);
    daq_sample(&d, STEP_TC_DIAG, code_of((mv + 60.0) / 2500.0), 0U);
}

static void feed_rtd_once(double ohms)
{
    const double gain = (d.config.rtd == RTD_PT100) ? 8.0 : 1.0;
    daq_sample(&d, STEP_RTD, code_of(ohms * gain / 4020.0), 0U);
    daq_sample(&d, STEP_RTD_DIAG, code_of(ohms / 4020.0 + 0.06), 0U);
}

/* Duas leituras iguais: a segunda vale mesmo depois de um salto. */
static void feed_tc(double mv)
{
    feed_tc_once(mv);
    feed_tc_once(mv);
}

static void feed_rtd(double ohms)
{
    feed_rtd_once(ohms);
    feed_rtd_once(ohms);
}

static void feed_loop(step_t step, double ma)
{
    daq_sample(&d, step, code_of(ma * 49.9 / 2500.0), 0U);
}

static void fresh(void)
{
    const config_t c = config_default();
    daq_init(&d, &c);
}

static void test_measure(void)
{
    fresh();
    CHECK((d.state[CH_RTD] == CHANNEL_WAIT) && isnan(d.value[CH_RTD]));
    feed_rtd(138.5055);
    CHECK(d.state[CH_RTD] == CHANNEL_OK);
    NEAR(d.value[CH_RTD], 100.0, 0.001);
    NEAR(daq_rtd_ohms(&d), 138.5055, 0.0005);

    /* Termopar K a 500 °C com o borne a 25 °C. */
    feed_cj(25.0);
    NEAR(d.value[CH_CJ], 25.0, 0.001);
    feed_tc(20.644 - 1.000);
    CHECK(d.state[CH_TC] == CHANNEL_OK);
    NEAR(d.value[CH_TC], 500.0, 0.02);
    feed_cj(-10.0);
    feed_tc(-5.891 + 0.392); /* -200 °C seria o limite da faixa */
    CHECK((d.state[CH_TC] == CHANNEL_OK) || (d.state[CH_TC] == CHANNEL_UNDER));

    feed_loop(STEP_LOOP1, 12.0);
    CHECK(d.state[CH_LOOP1] == CHANNEL_OK);
    NEAR(d.value[CH_LOOP1], 12.0, 0.0001);

    daq_sample(&d, STEP_AVDD, code_of(3.3 / 4.0 / 2.5), 0U);
    daq_sample(&d, STEP_DVDD, code_of(3.3 / 4.0 / 2.5), 0U);
    daq_sample(&d, STEP_TEMP, code_of((129.0 + 0.403 * 10.0) / 2500.0), 0U);
    daq_scan_done(&d);
    CHECK((d.avdd_mv == 3300U) && (d.dvdd_mv == 3300U));
    NEAR(d.adc_temp_dc, 350, 1);
    CHECK(d.scans == 1U);
}

static void test_faults(void)
{
    fresh();
    feed_rtd(100.0);
    CHECK((daq_flags(&d) & FLAG_CHANNEL) == 0U);
    /* corrente interrompida: a referência some */
    daq_sample(&d, STEP_RTD, 0, ADC_STATUS_NO_REF);
    daq_sample(&d, STEP_RTD_DIAG, 0, ADC_STATUS_NO_REF);
    CHECK((d.state[CH_RTD] == CHANNEL_OPEN) && isnan(d.value[CH_RTD]));
    CHECK((daq_flags(&d) & FLAG_CHANNEL) != 0U);
    /* fio de medida solto: a corrente de teste leva a entrada ao limite */
    daq_sample(&d, STEP_RTD, code_of(0.3), 0U);
    daq_sample(&d, STEP_RTD_DIAG, code_of(1.0), 0U);
    CHECK(d.state[CH_RTD] == CHANNEL_OPEN);
    daq_sample(&d, STEP_RTD, code_of(0.3), 0U);
    daq_sample(&d, STEP_RTD_DIAG, code_of(0.1), 0x04U);
    CHECK(d.state[CH_RTD] == CHANNEL_OPEN);
    feed_rtd(0.5);
    CHECK(d.state[CH_RTD] == CHANNEL_SHORT);
    feed_rtd_once(300.0); /* pode ter sido medida com o fio ainda solto */
    CHECK((d.state[CH_RTD] == CHANNEL_WAIT) && isnan(d.value[CH_RTD]));
    feed_rtd(15.0);
    CHECK(d.state[CH_RTD] == CHANNEL_UNDER);
    feed_rtd(400.0);
    CHECK(d.state[CH_RTD] == CHANNEL_OVER);
    feed_rtd(100.0);
    CHECK(d.state[CH_RTD] == CHANNEL_OK);

    /* PT1000 no maior valor da faixa não pode parecer aberto */
    daq_set_inputs(&d, RTD_PT1000, TC_K, 3U, 1U);
    CHECK(d.state[CH_RTD] == CHANNEL_WAIT);
    feed_rtd(3137.1);
    CHECK(d.state[CH_RTD] == CHANNEL_OK);
    NEAR(d.value[CH_RTD], 600.0, 0.02);

    /* termopar */
    feed_tc(1.0);
    CHECK(d.state[CH_TC] == CHANNEL_CJ_FAULT); /* junta fria ainda sem medida */
    feed_cj(25.0);
    feed_tc(1.0);
    CHECK(d.state[CH_TC] == CHANNEL_OK);
    daq_sample(&d, STEP_TC, code_of(0.1), 0U);
    daq_sample(&d, STEP_TC_DIAG, code_of(1.6 / 2.5), 0U);
    CHECK((d.state[CH_TC] == CHANNEL_OPEN) && isnan(d.value[CH_TC]));
    feed_tc_once(20.0);
    CHECK((d.state[CH_TC] == CHANNEL_WAIT) && isnan(d.value[CH_TC]));
    feed_tc(60.0);
    CHECK(d.state[CH_TC] == CHANNEL_OVER);
    feed_tc(-9.0);
    CHECK(d.state[CH_TC] == CHANNEL_UNDER);
    daq_sample(&d, STEP_CJ, 0, ADC_STATUS_NO_REF);
    CHECK(d.state[CH_CJ] == CHANNEL_OPEN);
    feed_tc(1.0);
    CHECK((d.state[CH_TC] == CHANNEL_CJ_FAULT) && isnan(d.value[CH_TC]));
    daq_sample(&d, STEP_CJ, code_of(0.001), 0U);
    CHECK(d.state[CH_CJ] == CHANNEL_SHORT);

    /* laços */
    static const struct { double ma; channel_state_t state; } loops[] = {
        {0.0, CHANNEL_OPEN}, {0.9, CHANNEL_OPEN}, {3.5, CHANNEL_UNDER}, {3.7, CHANNEL_OK},
        {4.0, CHANNEL_OK}, {20.0, CHANNEL_OK}, {20.9, CHANNEL_OK}, {21.5, CHANNEL_OVER},
        {37.6, CHANNEL_OVERLOAD}};
    for (unsigned i = 0; i < sizeof loops / sizeof loops[0]; i++) {
        feed_loop(STEP_LOOP2, loops[i].ma);
        CHECK(d.state[CH_LOOP2] == loops[i].state);
        NEAR(d.value[CH_LOOP2], loops[i].ma, 0.0001);
    }

    daq_adc_lost(&d);
    CHECK((d.state[CH_LOOP2] == CHANNEL_NO_ADC) && isnan(d.value[CH_LOOP2]));
    CHECK((daq_flags(&d) & FLAG_ADC) != 0U);
    daq_adc_found(&d);
    CHECK((d.state[CH_LOOP2] == CHANNEL_WAIT) && ((daq_flags(&d) & FLAG_ADC) == 0U));
}

static void test_jump(void)
{
    fresh();
    feed_cj(25.0);
    feed_rtd(138.5055);
    feed_tc(10.0);
    const float tc = d.value[CH_TC];
    /* uma leitura absurda isolada não sai */
    feed_rtd_once(300.0);
    feed_tc_once(40.0);
    CHECK(d.state[CH_RTD] == CHANNEL_OK);
    NEAR(d.value[CH_RTD], 100.0, 0.001);
    NEAR(d.value[CH_TC], tc, 0.0001);
    feed_rtd_once(138.5055);
    feed_tc_once(10.0);
    NEAR(d.value[CH_RTD], 100.0, 0.001);
    /* uma subida rápida real sai a cada duas leituras, no máximo */
    feed_rtd_once(150.0);
    feed_rtd_once(160.0);
    NEAR(daq_rtd_ohms(&d), 160.0, 0.001);
    feed_rtd_once(161.0); /* variação pequena passa direto */
    NEAR(daq_rtd_ohms(&d), 161.0, 0.001);
}

static void test_supply(void)
{
    fresh();
    daq_supply(&d, true, 24000U);
    CHECK((daq_flags(&d) & FLAG_VIN) == 0U);
    daq_supply(&d, true, 7600U);
    CHECK((daq_flags(&d) & FLAG_VIN) != 0U);
    daq_supply(&d, true, 7900U); /* ainda dentro da histerese */
    CHECK((daq_flags(&d) & FLAG_VIN) != 0U);
    daq_supply(&d, true, 8040U); /* 9 V no borne, no pior caso */
    CHECK((daq_flags(&d) & FLAG_VIN) == 0U);
    daq_supply(&d, true, 31000U);
    CHECK((daq_flags(&d) & FLAG_VIN) != 0U);
    daq_supply(&d, false, 24000U);
    CHECK(((daq_flags(&d) & FLAG_VIN) != 0U) && (d.vin_mv == 0U));

    d.avdd_mv = 3300U;
    d.dvdd_mv = 3300U;
    daq_scan_done(&d);
    CHECK((daq_flags(&d) & FLAG_ISO_SUPPLY) == 0U);
    d.avdd_mv = 3770U; /* TL431 conduzindo */
    daq_scan_done(&d);
    CHECK((daq_flags(&d) & FLAG_ISO_SUPPLY) != 0U);
}

static void test_average(void)
{
    fresh();
    daq_set_inputs(&d, RTD_PT100, TC_K, 3U, 4U);
    feed_loop(STEP_LOOP1, 10.0);
    NEAR(d.value[CH_LOOP1], 10.0, 0.0001);
    feed_loop(STEP_LOOP1, 12.0);
    NEAR(d.value[CH_LOOP1], 11.0, 0.0001);
    for (int i = 0; i < 4; i++) {
        feed_loop(STEP_LOOP1, 14.0);
    }
    NEAR(d.value[CH_LOOP1], 14.0, 0.0001);
    /* um defeito apaga o histórico */
    feed_rtd(100.0);
    daq_sample(&d, STEP_RTD, 0, ADC_STATUS_NO_REF);
    daq_sample(&d, STEP_RTD_DIAG, 0, ADC_STATUS_NO_REF);
    feed_rtd(138.5055);
    NEAR(d.value[CH_RTD], 100.0, 0.001);
}

static bool cal(uint16_t channel, float reference, command_t command)
{
    d.cal_channel = channel;
    d.cal_reference = reference;
    return daq_command(&d, command);
}

static void test_calibration(void)
{
    fresh();
    CHECK(!cal(CH_LOOP1, 4.0F, COMMAND_CAL_LOW)); /* sem medida */
    CHECK(d.result == RESULT_REJECTED);
    CHECK((daq_flags(&d) & FLAG_UNSAVED) == 0U);
    feed_loop(STEP_LOOP1, 4.010);
    CHECK(cal(CH_LOOP1, 4.0F, COMMAND_CAL_LOW) && (d.result == RESULT_POINT));
    feed_loop(STEP_LOOP1, 20.030);
    CHECK(!cal(CH_LOOP2, 20.0F, COMMAND_CAL_HIGH)); /* outro canal */
    CHECK(cal(CH_LOOP1, 20.0F, COMMAND_CAL_HIGH) && (d.result == RESULT_APPLIED));
    CHECK((daq_flags(&d) & FLAG_UNSAVED) != 0U);
    feed_loop(STEP_LOOP1, 12.020);
    NEAR(d.value[CH_LOOP1], 12.0, 0.0002);
    CHECK(config_valid(&d.config));

    /* pontos trocados, próximos demais ou erro grande demais: recusados */
    feed_loop(STEP_LOOP1, 12.0);
    CHECK(cal(CH_LOOP1, 12.0F, COMMAND_CAL_LOW));
    feed_loop(STEP_LOOP1, 13.0);
    CHECK(!cal(CH_LOOP1, 13.0F, COMMAND_CAL_HIGH));
    feed_loop(STEP_LOOP1, 20.0);
    CHECK(!cal(CH_LOOP1, 18.0F, COMMAND_CAL_HIGH));
    CHECK(!cal(CH_LOOP1, NAN, COMMAND_CAL_HIGH));
    CHECK(cal(CH_LOOP1, 0.0F, COMMAND_CAL_CLEAR));
    CHECK(d.config.cal[CH_LOOP1].gain == 1.0F);

    /* RTD em Ω */
    feed_rtd(100.05);
    CHECK(cal(CH_RTD, 100.0F, COMMAND_CAL_LOW));
    feed_rtd(300.15);
    CHECK(cal(CH_RTD, 300.0F, COMMAND_CAL_HIGH));
    feed_rtd(138.5055 * 1.0005);
    NEAR(d.value[CH_RTD], 100.0, 0.002);

    /* junta fria: um ponto, em °C */
    feed_cj(25.4);
    CHECK(cal(CH_CJ, 25.0F, COMMAND_CAL_LOW) && (d.result == RESULT_APPLIED));
    feed_cj(30.4);
    NEAR(d.value[CH_CJ], 30.0, 0.001);
    CHECK(!cal(CH_CJ, 40.0F, COMMAND_CAL_LOW));
    CHECK(!cal(CH_CJ, 30.0F, COMMAND_CAL_HIGH));
}

/* ---- Modbus ---- */
static uint8_t reply[MODBUS_MAX_FRAME];

static size_t ask(const uint8_t *pdu, size_t length)
{
    uint8_t frame[64];
    bool valid;
    frame[0] = 1U;
    memcpy(&frame[1], pdu, length);
    const uint16_t crc = modbus_crc(frame, length + 1U);
    frame[length + 1U] = (uint8_t)crc;
    frame[length + 2U] = (uint8_t)(crc >> 8);
    const size_t n = modbus_handle(&d, 1U, frame, length + 3U, reply, &valid);
    if (n > 0U) {
        CHECK(modbus_crc(reply, n) == 0U); /* o CRC do quadro com CRC é zero */
    }
    return n;
}
#define ASK(...) ask((const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))
#define EXCEPTION(function, code) ((reply[1] == ((function) | 0x80U)) && (reply[2] == (code)))

static float reply_float(unsigned reg)
{
    const uint8_t *p = &reply[3U + 2U * reg];
    const uint32_t bits = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

static void test_modbus(void)
{
    fresh();
    feed_rtd(138.5055);
    feed_loop(STEP_LOOP1, 12.0);
    d.vin_mv = 24000U;
    d.uptime_s = 0x00012345U;

    static const uint8_t known[] = {0x01, 0x04, 0x00, 0x00, 0x00, 0x1E};
    CHECK(modbus_crc(known, sizeof known) == 0x0270U);

    CHECK(ASK(4, 0, 0, 0, 30) == 65U);
    CHECK((reply[1] == 4U) && (reply[2] == 60U));
    CHECK(reply[3 + 2 * INPUT_STATES + 1] == CHANNEL_OK);
    NEAR(reply_float(INPUT_VALUES), 100.0, 0.001);
    CHECK(isnan(reply_float(INPUT_VALUES + 2))); /* termopar sem medida */
    NEAR(reply_float(INPUT_VALUES + 4), 12.0, 0.0001);
    NEAR(reply_float(INPUT_RTD_OHMS), 138.5055, 0.001);
    CHECK((reply[3 + 2 * INPUT_VIN] == 0x09U) && (reply[4 + 2 * INPUT_VIN] == 0x60U));
    CHECK((reply[4 + 2 * INPUT_UPTIME] == 1U) && (reply[5 + 2 * INPUT_UPTIME] == 0x23U));
    CHECK((ASK(4, 0, 1, 0, 30) == 5U) && EXCEPTION(4U, 2U));
    CHECK((ASK(4, 0, 0, 0, 0) == 5U) && EXCEPTION(4U, 3U));
    CHECK((ASK(1, 0, 0, 0, 1) == 5U) && EXCEPTION(1U, 1U));

    CHECK((ASK(3, 0, 0, 0, 10) == 25U) && (reply[4] == 1U) && (reply[6] == 1U));
    CHECK((ASK(6, 0, HOLDING_RTD, 0, RTD_PT1000) == 8U) && (d.config.rtd == RTD_PT1000));
    CHECK((d.state[CH_RTD] == CHANNEL_WAIT) && ((d.base_flags & FLAG_UNSAVED) != 0U));
    CHECK((ASK(6, 0, HOLDING_RTD, 0, 3) == 5U) && EXCEPTION(6U, 3U));
    CHECK((ASK(6, 0, HOLDING_ADDRESS, 0, 0) == 5U) && EXCEPTION(6U, 3U));
    CHECK((ASK(6, 0, HOLDING_ADDRESS, 1, 1) == 5U) && EXCEPTION(6U, 3U));
    CHECK((ASK(6, 0, HOLDING_COUNT, 0, 0) == 5U) && EXCEPTION(6U, 2U));
    /* bloco com um valor inválido: nada muda */
    CHECK((ASK(16, 0, 0, 0, 2, 4, 0, 9, 0, 7) == 5U) && EXCEPTION(16U, 3U));
    CHECK(d.config.address == 1U);
    CHECK((ASK(16, 0, 0, 0, 2, 4, 0, 9, 0, 3) == 8U) && (d.config.address == 9U));
    CHECK((ASK(16, 0, 0, 0, 2, 3, 0, 9, 0) == 5U) && EXCEPTION(16U, 3U));

    /* canal, referência 4,0 (0x40800000) e comando em um só quadro */
    feed_loop(STEP_LOOP1, 4.0);
    feed_loop(STEP_LOOP1, 4.0);
    CHECK(ASK(16, 0, 6, 0, 4, 8, 0, CH_LOOP1, 0x40, 0x80, 0, 0, 0, COMMAND_CAL_LOW) == 8U);
    CHECK((d.result == RESULT_POINT) && (d.cal_reference == 4.0F));
    CHECK((ASK(6, 0, HOLDING_COMMAND, 0, COMMAND_CAL_HIGH) == 5U) && EXCEPTION(6U, 4U));
    CHECK((ASK(6, 0, HOLDING_COMMAND, 0, COMMAND_SAVE) == 8U) && (d.request == COMMAND_SAVE));
    CHECK((ASK(6, 0, HOLDING_COMMAND, 0, 9) == 5U) && EXCEPTION(6U, 3U));

    bool valid = true;
    uint8_t other[] = {2, 4, 0, 0, 0, 1, 0, 0};
    uint16_t crc = modbus_crc(other, 6U);
    other[6] = (uint8_t)crc;
    other[7] = (uint8_t)(crc >> 8);
    CHECK((modbus_handle(&d, 1U, other, 8U, reply, &valid) == 0U) && !valid);
    other[7] ^= 1U;
    CHECK(modbus_handle(&d, 2U, other, 8U, reply, &valid) == 0U);
    CHECK(modbus_handle(&d, 2U, other, 3U, reply, &valid) == 0U);
}

int run_tests(void)
{
    test_rtd();
    test_tc();
    test_config();
    test_plan();
    test_measure();
    test_faults();
    test_jump();
    test_supply();
    test_average();
    test_calibration();
    test_modbus();
    return failures;
}
