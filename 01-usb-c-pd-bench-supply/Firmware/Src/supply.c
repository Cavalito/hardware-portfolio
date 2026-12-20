#include "supply.h"

#define NEGOTIATION_TIMEOUT_MS 3000U
#define VBUS_STABLE_MS         200U
#define VBUS_LOST_MS           100U
#define ARM_TIMEOUT_MS         200U
#define SETTLE_MS              100U /* tempo para a saída subir */
#define UNDERVOLTAGE_MS        50U
#define OVERVOLTAGE_MS         15U /* pelo menos duas leituras */
#define OVERCURRENT_MS         500U
#define REVERSE_MS             50U
#define REVERSE_MA             (-200)

static const struct {
    uint16_t mv;
    uint16_t default_ma;
} levels[LEVEL_COUNT] = {
    /* Padrões conservadores: o CH224K não informa a corrente do carregador. */
    [LEVEL_5V] = { 5000U, 3000U }, /* limitado também pelo anúncio no CC */
    [LEVEL_9V] = { 9000U, 1670U },
    [LEVEL_12V] = { 12000U, 1500U },
    [LEVEL_15V] = { 15000U, 1800U },
    [LEVEL_20V] = { 20000U, 2250U },
};

static const char *const state_names[] = {
    "NEGOCIANDO", "PRONTA", "ARMANDO", "LIGANDO", "LIGADA", "FALHA"
};

static const char *const fault_names[FAULT_COUNT] = {
    "NENHUMA", "SOBRECORRENTE", "SUBTENSAO", "SOBRETENSAO",
    "VBUS FORA", "SEM NEGOCIACAO", "SEM MEDICAO", "RETORNO DE CARGA"
};

uint32_t supply_level_mv(supply_level_t level)
{
    return levels[level].mv;
}

const char *supply_state_name(supply_state_t state)
{
    return state_names[state];
}

const char *supply_fault_name(supply_fault_t fault)
{
    return fault_names[fault];
}

uint32_t supply_trip_ma(const supply_t *s)
{
    uint32_t trip = (s->active_limit_ma * 110U) / 100U;

    return trip > SUPPLY_TRIP_MAX_MA ? SUPPLY_TRIP_MAX_MA : trip;
}

static uint32_t percent(uint32_t mv, uint32_t pct)
{
    return (mv * pct) / 100U;
}

/* O USB-C admite até 5,5 V sem carga, por isso a margem fixa acima de 10 %. */
static uint32_t over_threshold(supply_level_t level)
{
    return percent(levels[level].mv, 110U) + 100U;
}

static void enter(supply_t *s, supply_state_t state, uint32_t now)
{
    s->state = state;
    s->since_ms = now;
    s->out_on = (state == SUPPLY_STARTING || state == SUPPLY_ON);
    s->vbus_bad_ms = now;
    s->vbus_good_ms = now;
    if (state != SUPPLY_FAULT) {
        s->fault = FAULT_NONE;
    }
    if (state == SUPPLY_STARTING) {
        s->under_ms = now;
        s->over_ms = now;
        s->overcurrent_ms = now;
        s->reverse_ms = now;
        s->under = false;
        s->over = false;
    }
}

static void set_level(supply_t *s, supply_level_t level)
{
    if (level != s->level) {
        s->level = level;
        s->limit_ma = levels[level].default_ma;
    }
    s->cursor = level;
}

static void fail(supply_t *s, supply_fault_t fault, uint32_t now)
{
    enter(s, SUPPLY_FAULT, now);
    s->fault = fault;
    s->editing_limit = false;
    /* Se a tensão não é confiável, volta ao pedido seguro de 5 V. */
    if (fault == FAULT_OVERVOLTAGE || fault == FAULT_VBUS || fault == FAULT_NEGOTIATION) {
        set_level(s, LEVEL_5V);
    }
}

void supply_init(supply_t *s, uint32_t now_ms)
{
    *s = (supply_t){ .limit_ma = levels[LEVEL_5V].default_ma };
    enter(s, SUPPLY_NEGOTIATING, now_ms);
}

static bool output_active(const supply_t *s)
{
    return s->state == SUPPLY_ARMING || s->state == SUPPLY_STARTING || s->state == SUPPLY_ON;
}

bool supply_select(supply_t *s, supply_level_t level, uint32_t now_ms)
{
    if (s->state != SUPPLY_READY || level >= LEVEL_COUNT) {
        return false;
    }
    s->editing_limit = false;
    set_level(s, level);
    enter(s, SUPPLY_NEGOTIATING, now_ms);
    return true;
}

bool supply_request_on(supply_t *s, uint32_t now_ms)
{
    if (s->state != SUPPLY_READY || s->editing_limit || s->cursor != s->level) {
        return false;
    }
    enter(s, SUPPLY_ARMING, now_ms);
    return true;
}

void supply_request_off(supply_t *s, uint32_t now_ms)
{
    if (output_active(s)) {
        enter(s, SUPPLY_READY, now_ms);
    }
}

bool supply_set_limit(supply_t *s, uint32_t limit_ma)
{
    if (output_active(s) || limit_ma < SUPPLY_LIMIT_MIN_MA || limit_ma > SUPPLY_LIMIT_MAX_MA) {
        return false;
    }
    s->limit_ma = limit_ma;
    return true;
}

bool supply_clear_fault(supply_t *s, uint32_t now_ms)
{
    if (s->state != SUPPLY_FAULT) {
        return false;
    }
    enter(s, SUPPLY_NEGOTIATING, now_ms);
    return true;
}

static void rotate(supply_t *s, int32_t detents)
{
    if (detents == 0 || s->state != SUPPLY_READY) {
        return;
    }
    if (s->editing_limit) {
        int32_t limit = (int32_t)s->limit_ma + detents * (int32_t)SUPPLY_LIMIT_STEP_MA;

        if (limit < (int32_t)SUPPLY_LIMIT_MIN_MA) {
            limit = (int32_t)SUPPLY_LIMIT_MIN_MA;
        }
        if (limit > (int32_t)SUPPLY_LIMIT_MAX_MA) {
            limit = (int32_t)SUPPLY_LIMIT_MAX_MA;
        }
        s->limit_ma = (uint32_t)limit;
    } else {
        int32_t cursor = (int32_t)s->cursor + detents;

        if (cursor < 0) {
            cursor = 0;
        }
        if (cursor > (int32_t)LEVEL_COUNT - 1) {
            cursor = (int32_t)LEVEL_COUNT - 1;
        }
        s->cursor = (supply_level_t)cursor;
    }
}

static void click(supply_t *s, uint32_t now)
{
    if (s->state == SUPPLY_FAULT) {
        (void)supply_clear_fault(s, now);
    } else if (s->state == SUPPLY_READY) {
        if (s->editing_limit) {
            s->editing_limit = false;
        } else if (s->cursor != s->level) {
            (void)supply_select(s, s->cursor, now);
        } else {
            (void)supply_request_on(s, now);
        }
    }
}

static void handle_panel(supply_t *s, const supply_input_t *in)
{
    if (in->press) {
        /* Desliga já no aperto; soltar o botão não pode ligar de novo. */
        s->swallow_click = output_active(s);
        supply_request_off(s, in->now_ms);
    }
    rotate(s, in->detents);
    if (in->click && !s->swallow_click) {
        click(s, in->now_ms);
    }
    if (in->hold && !s->swallow_click && s->state == SUPPLY_READY) {
        s->cursor = s->level;
        s->editing_limit = true;
    }
}

/* Verdadeiro quando a condição já dura hold_ms sem interrupção. */
static bool held(bool active, uint32_t *since, uint32_t now, uint32_t hold_ms)
{
    if (!active) {
        *since = now;
        return false;
    }
    return now - *since >= hold_ms;
}

static void check_output(supply_t *s, const supply_input_t *in)
{
    uint32_t now = in->now_ms;
    uint32_t mv = levels[s->level].mv;
    uint32_t limit = s->active_limit_ma;

    /* Aciona em 80 % e só desfaz em 85 %: cabe a queda do cabo a 3 A. */
    s->under = in->vout_mv < percent(mv, s->under ? 85U : 80U);
    /* Aciona em 110 % + 100 mV e só desfaz em 107 %. */
    s->over = in->vout_mv > (s->over ? percent(mv, 107U) : over_threshold(s->level));

    if (s->level == LEVEL_5V && in->cc_limit_ma < limit) {
        limit = in->cc_limit_ma;
    }

    if (held(s->over, &s->over_ms, now, OVERVOLTAGE_MS)) {
        fail(s, FAULT_OVERVOLTAGE, now);
    } else if (held(in->iout_ma > (int32_t)limit, &s->overcurrent_ms, now, OVERCURRENT_MS)) {
        fail(s, FAULT_OVERCURRENT, now);
    } else if (held(in->iout_ma < REVERSE_MA, &s->reverse_ms, now, REVERSE_MS)) {
        fail(s, FAULT_BACKFEED, now);
    } else if (held(s->under && s->state == SUPPLY_ON, &s->under_ms, now, UNDERVOLTAGE_MS)) {
        fail(s, FAULT_UNDERVOLTAGE, now);
    } else if (s->state == SUPPLY_STARTING && now - s->since_ms >= SETTLE_MS) {
        s->state = SUPPLY_ON;
    }
}

void supply_step(supply_t *s, const supply_input_t *in)
{
    uint32_t now = in->now_ms;
    bool vbus_ok;

    /* Falhas com a saída ligada vêm antes de qualquer comando. */
    if (s->out_on) {
        if (in->alert) {
            fail(s, FAULT_OVERCURRENT, now);
        } else if (!in->meter_ok) {
            fail(s, FAULT_METER, now);
        } else {
            check_output(s, in);
        }
    }

    handle_panel(s, in);

    /* Só aqui: o painel ou uma falha pode ter trocado a tensão pedida. */
    vbus_ok = in->vbus_valid && in->vbus_mv >= percent(levels[s->level].mv, 90U) &&
              in->vbus_mv <= over_threshold(s->level);

    switch (s->state) {
    case SUPPLY_NEGOTIATING:
        if (held(vbus_ok, &s->vbus_good_ms, now, VBUS_STABLE_MS)) {
            enter(s, SUPPLY_READY, now);
        } else if (now - s->since_ms >= NEGOTIATION_TIMEOUT_MS) {
            fail(s, in->vbus_valid ? FAULT_NEGOTIATION : FAULT_METER, now);
        }
        break;

    case SUPPLY_READY:
        if (held(!vbus_ok, &s->vbus_bad_ms, now, VBUS_LOST_MS)) {
            fail(s, in->vbus_valid ? FAULT_VBUS : FAULT_METER, now);
        }
        break;

    case SUPPLY_ARMING:
        /* Depois de programado no INA226, o limite não muda mais. */
        if (in->arm == ARM_PENDING) {
            s->active_limit_ma = s->limit_ma;
            if (s->level == LEVEL_5V && in->cc_limit_ma < s->active_limit_ma) {
                s->active_limit_ma = in->cc_limit_ma;
            }
        }
        if (!vbus_ok) {
            fail(s, in->vbus_valid ? FAULT_VBUS : FAULT_METER, now);
        } else if (in->arm == ARM_FAILED || now - s->since_ms >= ARM_TIMEOUT_MS) {
            fail(s, FAULT_METER, now);
        } else if (in->arm == ARM_OK && in->meter_ok) {
            if (in->vout_mv > over_threshold(s->level)) {
                fail(s, FAULT_BACKFEED, now);
            } else {
                enter(s, SUPPLY_STARTING, now);
            }
        }
        break;

    default:
        break;
    }
}
