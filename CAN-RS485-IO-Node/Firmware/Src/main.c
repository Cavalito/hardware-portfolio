/* Nó de E/S de 24 V: laço principal. */
#include "adc.h"
#include "can.h"
#include "can_protocol.h"
#include "config.h"
#include "console.h"
#include "io.h"
#include "measure.h"
#include "modbus.h"
#include "node.h"
#include "rs485.h"
#include "system.h"

#define VIN_PERIOD_MS     10U
#define REPORT_PERIOD_MS  1000U
#define COM_LED_MS        50U
#define RUN_LED_HALF_MS   500U

static node_t node;
static config_t config;
static canp_schedule_t schedule;
static uint32_t com_led_ms;
static bool com_led;

static void message_ok(uint32_t now)
{
    node_message_received(&node, now);
    com_led_ms = now;
    com_led = true;
}

static void modbus_task(uint32_t now)
{
    static uint8_t reply[MODBUS_MAX_FRAME];
    size_t length;

    rs485_poll(now);
    const uint8_t *frame = rs485_frame(&length);
    if (frame == NULL) {
        return;
    }
    bool valid;
    const size_t reply_length =
        modbus_handle(&node, config.address, frame, length, reply, &valid);
    if (valid) {
        message_ok(now);
    }
    if (reply_length > 0U) {
        rs485_send(reply, reply_length, now);
    } else {
        rs485_release();
    }
}

static void can_receive_task(uint32_t now)
{
    can_frame_t frame;

    can_poll(now);
    node_set_flag(&node, NODE_FLAG_BUS_OFF, can_bus_off());
    /* No máximo uma FIFO cheia por volta, para não prender o laço. */
    for (uint32_t i = 0U; (i < 3U) && can_receive(&frame); i++) {
        if (canp_handle(&node, config.address, &frame)) {
            message_ok(now);
        }
    }
}

static void can_report_task(uint32_t now)
{
    can_frame_t frame;

    if (canp_state_due(&schedule, &node, now)) {
        canp_build_state(&node, config.address, &frame);
        if (can_send(&frame)) {
            canp_state_sent(&schedule, &node, now);
        }
    }
    if ((now - schedule.heartbeat_ms) >= CANP_HEARTBEAT_PERIOD_MS) {
        canp_build_heartbeat(&node, config.address, &frame);
        if (can_send(&frame)) {
            schedule.heartbeat_ms = now;
        }
    }
}

static void measure_vin(void)
{
    uint16_t vin;
    uint16_t vref;
    const bool valid = adc_read(&vin, &vref);
    node_set_vin(&node, valid, valid ? measure_vin_mv(vin, vref, adc_vref_calibration()) : 0U);
}

static void print_config(bool hse_ok)
{
    console_text("\r\nNoIO 1.0\r\nprotocolo ");
    console_text((config.protocol == PROTOCOL_CAN) ? "CAN " : "Modbus RTU ");
    console_number(config_bitrate(&config));
    console_text(" bit/s, endereco ");
    console_number(config.address);
    console_text(config.valid ? "\r\n" : " INVALIDO\r\n");
    if (!hse_ok) {
        console_text("cristal nao partiu\r\n");
    }
}

static void print_status(void)
{
    console_text("DI ");
    console_bits(node.inputs, NODE_CHANNELS);
    console_text(" DO ");
    console_bits(node.outputs, NODE_CHANNELS);
    console_text(" VIN ");
    console_milli(node.vin_mv);
    console_text(" V flags ");
    console_bits(node_flags(&node), 8U);
    console_text(" falhas ");
    console_number(node.fault_count);
    console_text("\r\n");
}

static void update_leds(uint32_t now)
{
    if (com_led && ((now - com_led_ms) >= COM_LED_MS)) {
        com_led = false;
    }
    const uint32_t problems = node_flags(&node) & ~(uint32_t)NODE_FLAG_WATCHDOG;
    io_leds(((now / RUN_LED_HALF_MS) & 1U) == 0U, problems != 0U, com_led);
}

int main(void)
{
    io_init();
    system_watchdog_start();
    const bool by_watchdog = system_reset_by_watchdog();
    const bool hse_ok = system_clock_init();
    console_init();

    node_init(&node);
    config = config_from_dip(io_read_dip());
    node_set_flag(&node, NODE_FLAG_WATCHDOG, by_watchdog);
    node_set_flag(&node, NODE_FLAG_CLOCK, !hse_ok);
    node_set_flag(&node, NODE_FLAG_CONFIG, !config.valid);
    (void)adc_init(); /* se falhar, adc_read também falha e bloqueia as saídas */
    print_config(hse_ok);

    bool use_modbus = false;
    bool use_can = false;
    if (config.valid && (config.protocol == PROTOCOL_MODBUS)) {
        rs485_init(config_bitrate(&config));
        use_modbus = true;
    } else if (config.valid && hse_ok) {
        /* O oscilador interno não tem a precisão que o CAN pede. */
        use_can = can_init(config.fast, CANP_ID_COMMAND,
                           (uint16_t)(CANP_ID_COMMAND + config.address));
    }

    uint32_t last_ms = system_ms();
    uint32_t vin_ms = last_ms;
    uint32_t report_ms = last_ms;
    measure_vin();

    for (;;) {
        const uint32_t now = system_ms();

        if (now != last_ms) {
            /* O watchdog só é alimentado se a base de tempo estiver andando. */
            last_ms = now;
            system_watchdog_feed();
            node_filter_inputs(&node, io_read_inputs());
            update_leds(now);
        }
        if ((now - vin_ms) >= VIN_PERIOD_MS) {
            vin_ms = now;
            measure_vin();
        }
        if ((now - report_ms) >= REPORT_PERIOD_MS) {
            report_ms += REPORT_PERIOD_MS;
            node.uptime_s++;
            print_status();
        }

        if (use_modbus) {
            modbus_task(now);
        } else if (use_can) {
            can_receive_task(now);
        }

        const uint32_t trips = io_fault_trips();
        node_update(&node, now, io_fault_active(), trips);
        io_outputs_apply(node.enabled, node.outputs, trips);

        if (use_can) {
            can_report_task(now);
        }
    }
}
