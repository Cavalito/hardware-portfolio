/* Máquina de estados da fonte. Sem acesso a hardware: recebe medidas e
 * comandos, devolve o que a placa deve fazer. */
#ifndef SUPPLY_H
#define SUPPLY_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { LEVEL_5V, LEVEL_9V, LEVEL_12V, LEVEL_15V, LEVEL_20V, LEVEL_COUNT } supply_level_t;

typedef enum {
    SUPPLY_NEGOTIATING, /* esperando o VBUS chegar à tensão pedida */
    SUPPLY_READY,       /* VBUS correto, saída desligada */
    SUPPLY_ARMING,      /* programando o corte do INA226 */
    SUPPLY_STARTING,    /* saída ligada, tensão ainda subindo */
    SUPPLY_ON,
    SUPPLY_FAULT
} supply_state_t;

typedef enum {
    FAULT_NONE,
    FAULT_OVERCURRENT,
    FAULT_UNDERVOLTAGE,
    FAULT_OVERVOLTAGE,
    FAULT_VBUS,        /* VBUS saiu da faixa com a saída desligada */
    FAULT_NEGOTIATION, /* o carregador não entregou a tensão */
    FAULT_METER,       /* INA226 ou ADC sem resposta */
    FAULT_BACKFEED,    /* tensão ou corrente vinda da carga */
    FAULT_COUNT
} supply_fault_t;

typedef enum { ARM_PENDING, ARM_OK, ARM_FAILED } arm_result_t;

typedef struct {
    uint32_t now_ms;
    uint32_t vbus_mv;
    bool vbus_valid;
    uint32_t vout_mv;
    int32_t iout_ma;
    bool meter_ok;
    bool alert;            /* corte por sobrecorrente já executado */
    uint32_t cc_limit_ma;  /* corrente anunciada em 5 V */
    arm_result_t arm;
    /* Comandos do painel */
    int32_t detents;
    bool press, click, hold;
} supply_input_t;

typedef struct {
    supply_state_t state;
    supply_fault_t fault;
    supply_level_t level;    /* tensão pedida ao carregador */
    supply_level_t cursor;   /* tensão escolhida, ainda não confirmada */
    uint32_t limit_ma;       /* limite escolhido */
    uint32_t active_limit_ma; /* limite em vigor */
    bool editing_limit;
    bool out_on;             /* a saída deve estar ligada */

    uint32_t since_ms;       /* entrada no estado atual */
    uint32_t vbus_bad_ms, vbus_good_ms;
    uint32_t under_ms, over_ms, overcurrent_ms, reverse_ms;
    bool under, over;
    bool swallow_click;
} supply_t;

#define SUPPLY_LIMIT_MIN_MA  100U
#define SUPPLY_LIMIT_MAX_MA  3000U
#define SUPPLY_LIMIT_STEP_MA 100U
#define SUPPLY_TRIP_MAX_MA   3300U

void supply_init(supply_t *s, uint32_t now_ms);
void supply_step(supply_t *s, const supply_input_t *in);

/* Comandos do console. Seguem as mesmas regras do painel; falso se recusados. */
bool supply_select(supply_t *s, supply_level_t level, uint32_t now_ms);
bool supply_request_on(supply_t *s, uint32_t now_ms);
void supply_request_off(supply_t *s, uint32_t now_ms);
bool supply_set_limit(supply_t *s, uint32_t limit_ma);
bool supply_clear_fault(supply_t *s, uint32_t now_ms);

uint32_t supply_level_mv(supply_level_t level);
/* Corte rápido do INA226: 10 % acima do limite, no máximo 3,3 A. */
uint32_t supply_trip_ma(const supply_t *s);
const char *supply_state_name(supply_state_t state);
const char *supply_fault_name(supply_fault_t fault);

#endif
