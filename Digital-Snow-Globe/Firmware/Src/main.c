/* Snow Globe: laço principal de 20 ms. */
#include "accel.h"
#include "app.h"
#include "audio.h"
#include "board.h"
#include "gpio.h"
#include "i2c.h"
#include "matrix.h"
#include "sense.h"
#include "system.h"
#include "view.h"

#define SUPPLY_EVERY 5U  /* 100 ms */
#define USB_GONE     5U  /* leituras seguidas sem USB antes de dormir */
#define BOUNCE_MS    30U /* repique do contato do botão */
#define RETRY_EVERY  50U /* 1 s entre tentativas com uma peça que não responde */

static app_t app;
static bool sense_ok;
static uint8_t pwm[VIEW_PWM_COUNT];

static void pins_init(void)
{
    /* saídas em 0 antes de virar saída: matriz e som desligados, carga bloqueada, USB em 100 mA */
    gpio_write(GPIOB, LED_SDB_PIN, 0U);
    gpio_write(GPIOB, AMP_EN_PIN, 0U);
    gpio_write(GPIOA, USB_EN1_PIN, 0U);
    gpio_write(GPIOA, CHG_DIS_PIN, 1U); /* até medir a temperatura */
    gpio_write(GPIOA, AUDIO_PIN, 0U);
    gpio_mode(GPIOB, LED_SDB_PIN, GPIO_OUTPUT);
    gpio_mode(GPIOB, AMP_EN_PIN, GPIO_OUTPUT);
    gpio_mode(GPIOA, USB_EN1_PIN, GPIO_OUTPUT);
    gpio_mode(GPIOA, CHG_DIS_PIN, GPIO_OUTPUT);
    gpio_mode(GPIOA, AUDIO_PIN, GPIO_OUTPUT);
    gpio_mode(GPIOA, ACC_INT_PIN, GPIO_INPUT);
    gpio_mode(GPIOA, BUTTON_PIN, GPIO_INPUT);
    gpio_mode(GPIOA, PGOOD_PIN, GPIO_INPUT);
    gpio_mode(GPIOA, CHG_PIN, GPIO_INPUT);
}

static bool usb_present(void)
{
    return gpio_read(GPIOA, PGOOD_PIN) == 0U;
}

static bool button_down(void)
{
    return gpio_read(GPIOA, BUTTON_PIN) == 0U;
}

/* A cada 100 ms. Sem leitura válida, a carga fica bloqueada. */
static void supply_task(void)
{
    sense_t s;
    if (!sense_ok) {
        sense_stop();
        sense_ok = sense_start();
    }
    sense_ok = sense_ok && sense_read(&s);
    if (sense_ok) {
        supply_update(&app.supply, s.vbat_mv, s.ts_mv, usb_present(), gpio_read(GPIOA, CHG_PIN) == 0U);
    } else {
        supply_blind(&app.supply, usb_present());
    }
    gpio_write(GPIOA, CHG_DIS_PIN, app.supply.inhibit ? 1U : 0U);
    gpio_write(GPIOA, USB_EN1_PIN, app.supply.usb ? 1U : 0U);
}

/* Desligado no USB: tudo apagado, mas a temperatura da carga segue vigiada.
   Devolve true se o botão foi apertado e false quando o USB saiu. */
static bool watch_charge(bool *held)
{
    uint32_t next = system_ms();
    uint32_t absent = 0U;
    while (absent < USB_GONE) {
        while ((int32_t)(system_ms() - next) < 0) {
            system_idle();
            *held = *held && button_down();
            if (!*held && button_down()) {
                system_delay_ms(BOUNCE_MS);
                if (button_down()) {
                    return true;
                }
            }
        }
        next += SUPPLY_EVERY * APP_STEP_MS;
        system_watchdog_feed();
        supply_task();
        absent = usb_present() ? 0U : (absent + 1U);
    }
    return false;
}

/* Desliga tudo e só volta quando há motivo para acordar. Devolve true se foi o botão. */
static bool sleep(void)
{
    audio_stop();
    matrix_off();
    const bool motion = app.motion_wake && accel_sleep(true);
    if (!motion) {
        (void)accel_sleep(false);
    }
    /* desligou com o botão ainda apertado: só uma nova descida do pino acorda */
    bool held = button_down();
    const bool pressed = app.supply.usb && watch_charge(&held);
    sense_stop();
    if (pressed) {
        return true;
    }
    gpio_write(GPIOA, USB_EN1_PIN, 0U);
    gpio_write(GPIOA, CHG_DIS_PIN, 0U);
    for (;;) {
        if (usb_present()) {
            gpio_write(GPIOA, CHG_DIS_PIN, 1U); /* até medir a temperatura */
            return false;
        }
        const uint32_t cause = system_stop(held);
        held = held && button_down();
        system_watchdog_feed();
        if ((cause & (1UL << BUTTON_PIN)) != 0U) {
            system_delay_ms(BOUNCE_MS);
            if (button_down()) {
                return true;
            }
        }
        if (motion && ((cause & (1UL << ACC_INT_PIN)) != 0U)) {
            return false;
        }
    }
}

int main(void)
{
    system_init();
    pins_init();
    system_watchdog_start();
    i2c_init();
    audio_init();
    sense_ok = sense_start();
    bool display_ok = matrix_start();
    bool accel_ok = accel_start();
    uint32_t accel_errors = 0U;
    int32_t mg[3] = {-1000, 0, 0};

    app_init(&app, 0x1857U);
    supply_task();

    uint32_t next = system_ms();
    uint32_t step = 0U;
    for (;;) {
        while ((int32_t)(system_ms() - next) < 0) {
            system_idle();
        }
        next += APP_STEP_MS;
        step++;
        system_watchdog_feed();

        if (accel_ok) {
            if (accel_read(mg)) {
                accel_errors = 0U;
            } else if (++accel_errors >= 5U) {
                accel_ok = false;
            } else {
                /* repete a última leitura */
            }
        } else if ((step % RETRY_EVERY) == 0U) {
            accel_ok = accel_start();
            accel_errors = 0U;
        } else {
            /* espera a próxima tentativa */
        }
        if ((step % SUPPLY_EVERY) == 0U) {
            supply_task();
        }

        const app_input_t in = {
            .button = button_down(),
            .music_on = audio_playing(),
            .display_ok = display_ok};
        app_step(&app, &in, mg, accel_ok);

        if (app.ask_stop) {
            audio_stop();
        }
        if (app.ask_music) {
            audio_play(app.song);
        }
        if (app.ask_beep) {
            audio_beep();
        }
        audio_service();

        if (app.state == APP_SLEEP) {
            const bool by_button = sleep();
            system_delay_ms(2U);
            i2c_recover();
            sense_ok = sense_start();
            display_ok = matrix_start();
            accel_ok = accel_start();
            app_wake(&app, by_button);
            supply_task();
            next = system_ms();
            continue;
        }

        (void)view_convert(app.image, app.brightness, pwm);
        if (display_ok) {
            display_ok = matrix_show(pwm);
        } else if ((step % RETRY_EVERY) == 25U) {
            display_ok = matrix_start();
        } else {
            /* espera a próxima tentativa */
        }
        if (!display_ok) {
            matrix_off();
        }
    }
}
