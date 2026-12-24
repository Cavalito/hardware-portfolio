/* Bateria e carga: porcentagem, corte por tensão e faixa de temperatura. */
#ifndef SUPPLY_H
#define SUPPLY_H

#include <stdbool.h>
#include <stdint.h>

#define SUPPLY_LOW_MV      3550U /* avisa e reduz o brilho */
#define SUPPLY_EMPTY_MV    3450U /* apaga; bem acima do corte de 2,75 V da célula */
#define SUPPLY_RECOVER_MV  3650U
#define SUPPLY_OVER_MV     4300U /* acima disso a carga é bloqueada */

/* Termistor de 10 kΩ (B25/85 = 3977 K) com os 75 µA do carregador */
#define SUPPLY_TS_OPEN_MV  2400U
#define SUPPLY_TS_COLD_MV  1420U /* 11 °C; com os 75 µA na tolerância, nunca carrega abaixo de 10 °C */
#define SUPPLY_TS_HOT_MV    340U /* 44 °C; idem para 45 °C */
#define SUPPLY_TS_SHORT_MV   60U

typedef enum { TEMP_OK = 0, TEMP_COLD, TEMP_HOT, TEMP_SENSOR } temp_t;

typedef struct {
    uint32_t filtered; /* mV x 16 */
    uint32_t mv;
    uint32_t percent;
    uint32_t empty_count;
    uint32_t settle;   /* leituras a ignorar depois de ligar o USB */
    temp_t temp;
    bool primed;
    bool usb;
    bool low;
    bool empty;
    bool over;
    bool charging;
    bool full;
    bool inhibit;      /* pedir ao carregador para parar */
} supply_t;

void supply_init(supply_t *s);
/* Sem leitura válida: bloqueia a carga. */
void supply_blind(supply_t *s, bool usb);
/* Chamar a cada 100 ms. */
void supply_update(supply_t *s, uint32_t vbat_mv, uint32_t ts_mv, bool usb, bool chg_active);
uint32_t supply_percent(uint32_t mv);

#endif
