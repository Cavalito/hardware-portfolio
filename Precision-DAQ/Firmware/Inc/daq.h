/* Estado da aquisição: das leituras do conversor aos valores publicados.
   Sem acesso a hardware. */
#ifndef DAQ_H
#define DAQ_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "plan.h"

#define DAQ_VERSION 0x0100U

typedef enum {
    CHANNEL_OFF,
    CHANNEL_WAIT,     /* ainda sem medida, ou logo após um defeito */
    CHANNEL_OK,
    CHANNEL_OPEN,     /* sensor ou fio aberto */
    CHANNEL_SHORT,    /* RTD em curto */
    CHANNEL_UNDER,    /* abaixo da faixa */
    CHANNEL_OVER,     /* acima da faixa */
    CHANNEL_OVERLOAD, /* laço no limitador de corrente */
    CHANNEL_CJ_FAULT, /* termopar sem junta fria válida */
    CHANNEL_NO_ADC    /* conversor sem resposta */
} channel_state_t;

enum {
    FLAG_ADC = 1U << 0,           /* conversor isolado sem resposta */
    FLAG_VIN = 1U << 1,           /* entrada fora de 9 a 30 V, ou sem medida */
    FLAG_ISO_SUPPLY = 1U << 2,    /* alimentação isolada fora da faixa */
    FLAG_CHANNEL = 1U << 3,       /* algum canal ligado com defeito */
    FLAG_DEFAULTS = 1U << 4,      /* nada válido na flash: valores de fábrica */
    FLAG_WATCHDOG = 1U << 5,      /* a última partida veio do watchdog */
    FLAG_SERVICE = 1U << 6,       /* partida com o botão SERVICE */
    FLAG_UNSAVED = 1U << 7        /* configuração alterada e não gravada */
};

/* Bits do STATUS do ADS124S08 que chegam junto de cada leitura. */
#define ADC_STATUS_POR      0x80U
#define ADC_STATUS_RAILS    0x3CU
#define ADC_STATUS_NO_REF   0x01U

typedef enum {
    RESULT_NONE,
    RESULT_POINT,    /* primeiro ponto guardado */
    RESULT_APPLIED,
    RESULT_REJECTED,
    RESULT_SAVED,
    RESULT_SAVE_FAILED
} result_t;

typedef enum {
    COMMAND_NONE,
    COMMAND_CAL_LOW,
    COMMAND_CAL_HIGH,
    COMMAND_CAL_CLEAR,
    COMMAND_SAVE,
    COMMAND_RESTART
} command_t;

typedef struct {
    float history[CONFIG_AVERAGE_MAX];
    uint8_t count;
    uint8_t next;
} average_t;

typedef struct {
    config_t config;
    channel_state_t state[CH_COUNT];
    float value[CH_COUNT];   /* °C, °C, mA, mA, °C; NaN sem valor válido */
    float raw[CH_COUNT];     /* Ω, mV, mA, mA, °C: média sem correção */
    bool raw_valid[CH_COUNT];
    float last[CH_COUNT];    /* última leitura aceita, para reconhecer saltos */
    bool held[CH_COUNT];     /* a leitura anterior foi segurada por salto */
    average_t average[CH_COUNT];

    /* Medida à espera do diagnóstico que a segue. */
    double pending;
    uint8_t pending_status;

    uint16_t base_flags;     /* os que não dependem dos canais */
    uint16_t avdd_mv;
    uint16_t dvdd_mv;
    int16_t adc_temp_dc;     /* décimos de °C */
    uint32_t vin_mv;
    uint16_t scans;
    uint16_t adc_errors;
    uint32_t uptime_s;

    uint16_t cal_channel;
    float cal_reference;
    bool cal_low_ready;
    uint16_t cal_low_channel;
    float cal_low_raw;
    float cal_low_reference;
    result_t result;
    command_t request;       /* gravar ou reiniciar: quem executa é o laço principal */
} daq_t;

void daq_init(daq_t *d, const config_t *c);
/* Uma leitura sem erro. code: 24 bits com sinal. */
void daq_sample(daq_t *d, step_t step, int32_t code, uint8_t status);
void daq_scan_done(daq_t *d);
/* O conversor parou de responder. */
void daq_adc_lost(daq_t *d);
void daq_adc_found(daq_t *d);
void daq_supply(daq_t *d, bool valid, uint32_t vin_mv);

/* Troca os sensores e a média; reinicia os canais afetados. */
void daq_set_inputs(daq_t *d, uint8_t rtd, uint8_t tc, uint8_t loops, uint8_t average);
/* Falso quando recusado; o motivo fica em result. */
bool daq_command(daq_t *d, command_t command);

uint16_t daq_flags(const daq_t *d);
/* Ω e mV já corrigidos; NaN sem medida. */
float daq_rtd_ohms(const daq_t *d);
float daq_tc_millivolts(const daq_t *d);

#endif
