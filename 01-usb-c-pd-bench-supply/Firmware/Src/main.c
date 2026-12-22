#include "adc.h"
#include "board.h"
#include "cc_filter.h"
#include "console.h"
#include "i2c.h"
#include "ina226.h"
#include "input.h"
#include "pd.h"
#include "supply.h"
#include "ui.h"

#define MEASURE_MS       10U
#define VERIFY_MS        500U
#define METER_TIMEOUT_MS 50U

static supply_t supply;
static supply_input_t in;
static cc_filter_t cc_filter;

static void measure(uint32_t now)
{
    static uint32_t last, last_verify, last_good, vbus_good;
    static bool metered;
    uint32_t cc_mv;

    if (now - last < MEASURE_MS) {
        return;
    }
    last = now;

    if (adc_read(&in.vbus_mv, &cc_mv)) {
        vbus_good = now;
        in.vbus_valid = true;
        in.cc_limit_ma = cc_filter_update(&cc_filter, cc_mv, now);
    } else if (now - vbus_good >= METER_TIMEOUT_MS) {
        in.vbus_valid = false;
    }

    if (ina226_read(&in.vout_mv, &in.iout_ma)) {
        last_good = now;
        metered = true;
    }
    in.meter_ok = metered && now - last_good < METER_TIMEOUT_MS;

    /* Um INA226 que reiniciou volta sem corte: com a saída ligada isso é falha. */
    if (supply.out_on && now - last_verify >= VERIFY_MS) {
        last_verify = now;
        if (!ina226_verify() && !ina226_verify()) {
            in.meter_ok = false;
        }
    }
}

/* Leva a decisão da máquina de estados para os pinos. */
static void apply(uint32_t now)
{
    static supply_level_t requested = LEVEL_5V;
    static bool alert_handled;

    if (!supply.out_on) {
        board_output_off();
    } else if (!board_output_is_on() && !board_alert_latched()) {
        (void)board_output_on(); /* a recusa arma o alerta e vira falha no próximo passo */
    }

    /* A tensão só muda com a saída já desligada. */
    if (supply.level != requested && !board_output_is_on()) {
        requested = supply.level;
        pd_request(requested, now);
    }
    pd_task(now);

    if (supply.state == SUPPLY_ARMING) {
        if (in.arm == ARM_PENDING) {
            in.arm = ina226_arm(supply_trip_ma(&supply)) ? ARM_OK : ARM_FAILED;
            alert_handled = false;
        }
    } else {
        in.arm = ARM_PENDING;
        if (board_alert_latched() && !board_output_is_on() && !alert_handled) {
            alert_handled = ina226_release_alert();
        }
    }
}

int main(void)
{
    input_events_t events;
    uint32_t last = 0;

    board_init();
    board_watchdog_start();
    console_init();
    i2c_init();
    (void)adc_init();
    input_init();
    cc_filter_init(&cc_filter, board_millis());
    in.cc_limit_ma = cc_filter.limit_ma;
    supply_init(&supply, board_millis());

    console_print("\r\nFonte USB-C PD. Ultimo reset: ");
    console_print(board_reset_cause());
    console_print(". Digite ajuda.\r\n");

    for (;;) {
        /* O SysTick acorda o laço a cada 1 ms. */
        while (board_millis() == last) {
            __WFI();
        }
        last = board_millis();
        board_watchdog_feed();

        in.now_ms = last;
        measure(last);
        input_poll(last, &events);
        in.detents = events.detents;
        in.press = events.press;
        in.click = events.click;
        in.hold = events.hold;

        console_task(&supply, &in);
        in.alert = board_alert_latched();
        supply_step(&supply, &in);
        apply(last);
        console_report(&supply);
        ui_task(&supply, &in);
    }
}
