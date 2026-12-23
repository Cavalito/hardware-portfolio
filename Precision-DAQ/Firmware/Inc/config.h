/* Configuração e calibração. Sem acesso a hardware. */
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { RTD_OFF, RTD_PT100, RTD_PT1000, RTD_TYPES } rtd_type_t;
typedef enum { TC_OFF, TC_K, TC_J, TC_T, TC_N, TC_TYPES } tc_type_t;

enum { CH_RTD, CH_TC, CH_LOOP1, CH_LOOP2, CH_CJ, CH_COUNT };
#define CAL_CHANNELS CH_CJ /* a junta fria tem só um ajuste de zero, em °C */

#define CONFIG_ADDRESS_MAX 247U
#define CONFIG_BAUDS       4U
#define CONFIG_AVERAGE_MAX 16U

/* corrigido = medido x gain + offset, em Ω, mV ou mA */
typedef struct {
    float gain;
    float offset;
} correction_t;

typedef struct {
    uint8_t address;
    uint8_t baud_index;
    uint8_t rtd;
    uint8_t tc;
    uint8_t loops; /* bit 0: laço 1; bit 1: laço 2 */
    uint8_t average;
    uint8_t reserved[2];
    correction_t cal[CAL_CHANNELS];
    float cj_offset;
} config_t;

config_t config_default(void);
bool config_valid(const config_t *c);
bool config_correction_valid(uint32_t channel, const correction_t *k);
uint32_t config_baud(uint32_t index);

#endif
