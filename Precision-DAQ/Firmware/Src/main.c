/* Precision DAQ: aquisição isolada de RTD, termopar e 4-20 mA com Modbus RTU. */
#include "board.h"
#include "daq.h"
#include "gpio.h"
#include "modbus.h"
#include "rs485.h"
#include "scan.h"
#include "store.h"
#include "supply.h"
#include "system.h"

#define SUPPLY_PERIOD_MS 100U
#define COM_PULSE_MS     30U
#define SERVICE_ADDRESS  1U
#define SERVICE_BAUD     19200U

static daq_t daq;
static uint8_t reply[MODBUS_MAX_FRAME];

static void led(uint32_t pin, bool on)
{
    gpio_write(LED_PORT, pin, on ? 0U : 1U);
}

static void pins_init(void)
{
    led(LED_COM_PIN, false);
    led(LED_FLT_PIN, false);
    gpio_mode(LED_PORT, LED_COM_PIN, GPIO_OUTPUT);
    gpio_mode(LED_PORT, LED_FLT_PIN, GPIO_OUTPUT);
    gpio_mode(SERVICE_PORT, SERVICE_PIN, GPIO_INPUT);
}

static void run_request(void)
{
    const command_t request = daq.request;
    daq.request = COMMAND_NONE;
    if (request == COMMAND_SAVE) {
        const bool ok = store_save(&daq.config);
        daq.result = ok ? RESULT_SAVED : RESULT_SAVE_FAILED;
        if (ok) {
            daq.base_flags &= (uint16_t) ~(FLAG_UNSAVED | FLAG_DEFAULTS);
        }
    } else if (request == COMMAND_RESTART) {
        system_reset();
    }
}

int main(void)
{
    system_init();
    system_watchdog_start();
    const bool by_watchdog = system_reset_by_watchdog();
    pins_init();

    config_t config;
    const bool stored = store_load(&config);
    daq_init(&daq, &config);
    system_delay_ms(2U); /* nível do botão, com o resistor externo */
    const bool service = gpio_read(SERVICE_PORT, SERVICE_PIN) == 0U;
    daq.base_flags = (uint16_t)((stored ? 0U : FLAG_DEFAULTS) |
                                (by_watchdog ? FLAG_WATCHDOG : 0U) |
                                (service ? FLAG_SERVICE : 0U));

    /* Endereço e taxa novos só valem na próxima partida: a resposta ao comando
       que os muda ainda sai pelos antigos. */
    const uint8_t address = service ? SERVICE_ADDRESS : config.address;
    rs485_init(service ? SERVICE_BAUD : config_baud(config.baud_index));
    supply_init();
    scan_init();

    uint32_t second_ms = system_ms();
    uint32_t supply_ms = second_ms - SUPPLY_PERIOD_MS;
    uint32_t com_ms = second_ms - COM_PULSE_MS;

    for (;;) {
        const uint32_t now = system_ms();
        system_watchdog_feed();

        size_t length = 0U;
        const uint8_t *frame = rs485_frame(&length);
        if (frame != NULL) {
            bool valid = false;
            const size_t size = modbus_handle(&daq, address, frame, length, reply, &valid);
            if (valid) {
                com_ms = now;
            }
            rs485_send(reply, size, now); /* tamanho 0 só volta a receber */
        }
        rs485_poll(now);
        if ((daq.request != COMMAND_NONE) && !rs485_sending()) {
            run_request();
        }

        scan_poll(&daq, now);

        if ((now - supply_ms) >= SUPPLY_PERIOD_MS) {
            supply_ms = now;
            uint32_t vin_mv = 0U;
            const bool ok = supply_read_mv(&vin_mv);
            daq_supply(&daq, ok, vin_mv);
        }
        if ((now - second_ms) >= 1000U) {
            second_ms += 1000U;
            daq.uptime_s++;
        }

        const uint16_t flags = daq_flags(&daq);
        const bool blink = (now & 128U) != 0U;
        led(LED_COM_PIN, (now - com_ms) < COM_PULSE_MS);
        led(LED_FLT_PIN, ((flags & FLAG_ADC) != 0U)
                             ? blink
                             : ((flags & (FLAG_VIN | FLAG_ISO_SUPPLY | FLAG_CHANNEL)) != 0U));
        __WFI(); /* o SysTick acorda a cada 1 ms */
    }
}
