#include "app.h"

#define GAUGE_MS 3000U
#define EMPTY_MS 3000U
#define DEBOUNCE_MS 40U

static void enter(app_t *a, app_state_t state)
{
    a->state = state;
    a->state_ms = 0U;
}

void app_init(app_t *a, uint32_t seed)
{
    snow_init(&a->snow, seed);
    motion_init(&a->motion);
    supply_init(&a->supply);
    view_clear(a->image);
    enter(a, APP_SNOW);
    a->brightness = APP_BRIGHT;
    a->calm_ms = 0U;
    a->press_ms = 0U;
    a->clock_ms = 0U;
    a->song = 0U;
    a->sensor_ok = true;
    a->long_done = false;
    a->usb_before = false;
    a->ask_music = false;
    a->ask_stop = false;
    a->ask_beep = false;
    a->motion_wake = true;
}

void app_wake(app_t *a, bool by_button)
{
    enter(a, APP_SNOW);
    a->motion.primed = false;
    a->calm_ms = 0U;
    a->press_ms = 0U;
    a->motion_wake = true;
    a->supply.primed = false;
    a->usb_before = a->supply.usb;
    a->supply.empty_count = 0U;
    /* o toque que acordou não conta como comando */
    a->long_done = by_button;
}

static void sleep_now(app_t *a, bool motion_wake)
{
    a->ask_stop = true;
    a->motion_wake = motion_wake;
    enter(a, APP_SLEEP);
}

static void button(app_t *a, const app_input_t *in)
{
    if (in->button) {
        a->press_ms += APP_STEP_MS;
        if ((a->press_ms >= APP_LONG_MS) && !a->long_done) {
            a->long_done = true;
            sleep_now(a, false); /* desligado de propósito: só o botão ou o USB acordam */
        }
        return;
    }
    if ((a->press_ms >= DEBOUNCE_MS) && !a->long_done) {
        a->calm_ms = 0U;
        if (in->music_on) {
            a->ask_stop = true;
        } else {
            a->ask_music = true;
            a->song = (a->song + 1U) % 2U;
        }
        if (!a->sensor_ok) {
            motion_kick(&a->motion); /* sem sensor, o botão também levanta a neve */
        }
        if (a->state != APP_SNOW) {
            enter(a, APP_SNOW);
        }
    }
    a->press_ms = 0U;
    a->long_done = false;
}

static void draw_snow(app_t *a)
{
    snow_draw(&a->snow, a->image);
    const uint32_t beat = a->clock_ms % 4000U;
    if (a->supply.low && (beat < 120U)) {
        a->image[SNOW_SIZE - 1][SNOW_SIZE / 2] = 255U; /* bateria baixa: pisca o LED do topo */
    }
    if (!a->sensor_ok && ((beat < 120U) || ((beat >= 300U) && (beat < 420U)))) {
        a->image[SNOW_SIZE - 1][(SNOW_SIZE / 2) - 1] = 255U; /* sem sensor: dois toques rápidos ao lado */
    }
}

void app_step(app_t *a, const app_input_t *in, const int32_t accel[3], bool sensor_ok)
{
    a->ask_music = false;
    a->ask_stop = false;
    a->ask_beep = false;
    a->clock_ms += APP_STEP_MS;
    a->state_ms += APP_STEP_MS;
    a->sensor_ok = sensor_ok;

    if (sensor_ok) {
        motion_update(&a->motion, accel[0], accel[1], accel[2]);
    } else {
        motion_fallback(&a->motion);
    }
    snow_step(&a->snow, a->motion.gx, a->motion.gy, a->motion.stir);

    const bool shaken = a->motion.stir > 40U;
    if (a->motion.moved || shaken || in->button || in->music_on) {
        a->calm_ms = 0U;
    } else {
        a->calm_ms += APP_STEP_MS;
    }

    if (a->supply.usb != a->usb_before) {
        a->usb_before = a->supply.usb;
        enter(a, APP_GAUGE);
        a->calm_ms = 0U;
    }
    button(a, in);
    if (a->state == APP_SLEEP) {
        return;
    }
    if (a->supply.empty && (a->state != APP_EMPTY)) {
        a->ask_stop = true;
        enter(a, APP_EMPTY);
    }

    const uint32_t limit = a->supply.low ? (APP_BRIGHT / 2U) : APP_BRIGHT;
    a->brightness = limit;
    switch (a->state) {
    case APP_GAUGE:
        view_battery(a->image, a->supply.percent, a->state_ms / 250U, a->supply.charging);
        if (shaken || (a->state_ms >= GAUGE_MS)) {
            enter(a, APP_SNOW);
        }
        break;
    case APP_CHARGE:
        a->brightness = APP_BRIGHT_DIM;
        if (a->supply.inhibit) {
            view_warning(a->image);
        } else {
            view_battery(a->image, a->supply.percent, a->state_ms / 400U, a->supply.charging);
        }
        if (shaken || a->motion.moved || !a->supply.usb) {
            enter(a, APP_SNOW);
        }
        break;
    case APP_EMPTY:
        view_battery(a->image, 0U, 0U, false);
        a->brightness = ((a->state_ms % 1000U) < 500U) ? (APP_BRIGHT / 2U) : 0U;
        if (a->supply.usb) {
            enter(a, APP_GAUGE);
        } else if (a->state_ms >= EMPTY_MS) {
            sleep_now(a, false);
        } else {
            /* segue piscando */
        }
        break;
    case APP_SNOW:
    default:
        draw_snow(a);
        if (a->calm_ms >= APP_DIM_MS) {
            a->brightness = APP_BRIGHT_DIM;
            if (a->supply.usb) {
                enter(a, APP_CHARGE);
            } else if (a->calm_ms >= APP_SLEEP_MS) {
                sleep_now(a, true);
            } else {
                /* espera com brilho reduzido */
            }
        }
        break;
    }

    if (!in->display_ok && ((a->clock_ms % 5000U) == 0U)) {
        a->ask_beep = true;
    }
}
