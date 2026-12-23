#include "scan.h"

#include "ads124.h"
#include "board.h"
#include "gpio.h"

#define POWER_OFF_MS  500U /* descarrega os 32 uF da saída isolada */
#define POWER_ON_MS   50U  /* conversor isolado: 5 ms; referência: 6 ms */
#define RESET_MS      3U   /* 4096 ciclos de 4,096 MHz = 1 ms */
#define READY_EXTRA_MS 40U /* espera programável, duas vezes no chop, e folga */
#define ERROR_LIMIT   3U

typedef enum { PHASE_OFF, PHASE_POWER, PHASE_RESET, PHASE_START, PHASE_CONVERT } phase_t;

static phase_t phase;
static uint32_t since_ms;
static step_t step;
static uint32_t time_ms;
static uint32_t errors;
/* Configuração em uso na varredura: uma troca pelo mestre só vale na seguinte. */
static config_t active;

static void go(phase_t next, uint32_t now_ms)
{
    phase = next;
    since_ms = now_ms;
}

static void power(uint32_t on)
{
    gpio_write(ISO_EN_PORT, ISO_EN_PIN, on);
}

void scan_init(void)
{
    ISO_EN_PORT->OTYPER |= 1UL << ISO_EN_PIN;
    power(1U);
    gpio_mode(ISO_EN_PORT, ISO_EN_PIN, GPIO_OUTPUT);
    ads124_init();
    phase = PHASE_POWER;
    since_ms = 0U;
}

static void fail(daq_t *d, uint32_t now_ms)
{
    ads124_release();
    d->adc_errors++;
    errors++;
    if (errors >= ERROR_LIMIT) {
        errors = 0U;
        daq_adc_lost(d);
        power(0U);
        go(PHASE_OFF, now_ms);
    } else {
        go(PHASE_START, now_ms);
    }
}

static void next_step(daq_t *d)
{
    step++;
    if (step >= STEP_COUNT) {
        step = STEP_CJ;
        daq_scan_done(d);
    }
}

static void start(daq_t *d, uint32_t now_ms)
{
    plan_t plan;
    if (step == STEP_CJ) {
        active = d->config;
    }
    /* As medidas de alimentação valem sempre, então o laço termina. */
    while (!plan_step(step, &active, &plan)) {
        next_step(d);
    }
    time_ms = plan.time_ms;
    if (ads124_start(&plan)) {
        go(PHASE_CONVERT, now_ms);
    } else {
        fail(d, now_ms);
    }
}

static bool same_inputs(const daq_t *d)
{
    return (active.rtd == d->config.rtd) && (active.tc == d->config.tc) &&
           (active.loops == d->config.loops);
}

static void finish(daq_t *d, uint32_t now_ms)
{
    int32_t code = 0;
    uint8_t status = 0U;
    if ((ads124_read(&code, &status) != READ_OK) || ((status & ADC_STATUS_POR) != 0U)) {
        /* O aviso de partida ligado quer dizer que a configuração se perdeu. */
        fail(d, now_ms);
        return;
    }
    errors = 0U;
    if ((d->base_flags & FLAG_ADC) != 0U) {
        daq_adc_found(d);
    }
    if (!same_inputs(d)) {
        /* Uma leitura do sensor antigo não pode sair com o nome do novo. */
        step = STEP_CJ;
    } else {
        daq_sample(d, step, code, status);
        next_step(d);
    }
    go(PHASE_START, now_ms);
}

void scan_poll(daq_t *d, uint32_t now_ms)
{
    const uint32_t elapsed = now_ms - since_ms;
    switch (phase) {
    case PHASE_OFF:
        if (elapsed >= POWER_OFF_MS) {
            power(1U);
            go(PHASE_POWER, now_ms);
        }
        break;
    case PHASE_POWER:
        if (elapsed >= POWER_ON_MS) {
            (void)ads124_reset();
            go(PHASE_RESET, now_ms);
        }
        break;
    case PHASE_RESET:
        if (elapsed >= RESET_MS) {
            step = STEP_CJ;
            if (ads124_check()) {
                go(PHASE_START, now_ms);
            } else {
                errors = ERROR_LIMIT; /* sem identificação não adianta insistir */
                fail(d, now_ms);
            }
        }
        break;
    case PHASE_START:
        start(d, now_ms);
        break;
    default:
        /* Antes de 9/10 do tempo nominal, um 0 no pino seria defeito, e não resultado. */
        if (elapsed >= (time_ms * 9U) / 10U) {
            if (ads124_ready()) {
                finish(d, now_ms);
            } else if (elapsed > time_ms + READY_EXTRA_MS) {
                fail(d, now_ms);
            }
        }
        break;
    }
}
