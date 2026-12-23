/* Acionamento FOC de motor BLDC/PMSM com encoder magnético. */
#include <stddef.h>
#include <string.h>

#include "board.h"
#include "bridge.h"
#include "can.h"
#include "console.h"
#include "drive.h"
#include "drv8323.h"
#include "encoder.h"
#include "params.h"
#include "settings.h"
#include "registers.h"
#include "system.h"

#define TICKS_PER_MS     30U
#define ZERO_SAMPLES     256U
#define ZERO_ERROR_MAX   124.0f  /* 2 A */
#define SETUP_MIN_V      8.0f
#define REPORT_MS        500U

static drive_t drive;
static encoder_t encoder;
static settings_t settings;
static bool clock_ok;

static volatile uint32_t ticks;
static volatile uint16_t temp_raw = 2048U;
static volatile float celsius = 25.0f;

/* VREFINT em contagens, filtrada, e VDDA em relação a 3,3 V */
static float vrefint;
static volatile float supply = 1.0f;

/* Corrente zero de cada amplificador, em contagens */
static float zero_a = 2048.0f, zero_b = 2048.0f, zero_c = 2048.0f;
static volatile uint32_t zero_left;
static volatile uint32_t zero_sum[3];

void ADC1_2_IRQHandler(void);
void TIM1_BRK_TIM15_IRQHandler(void);

/* As duas interrupções têm a mesma prioridade: uma nunca corta a outra. */
void TIM1_BRK_TIM15_IRQHandler(void)
{
    /* O TIM1 já desligou a ponte sozinho; aqui só se registra o motivo. */
    bridge_break_irq_ack();
    drive_fault(&drive, bridge_driver_fault() ? FAULT_DRIVER : FAULT_OVERCURRENT);
}

void ADC1_2_IRQHandler(void)
{
    static bool bridge_on;
    static uint32_t ms_divider;

    bridge_adc_acknowledge();
    const bool control_tick = (ticks & 1U) == 0U;
    encoder_finish(&encoder, control_tick);

    const bridge_raw_t raw = bridge_read();
    const float scale = supply * CURRENT_SCALE;
    const abc_t current = {
        .a = ((float)raw.ia - zero_a) * scale,
        .b = ((float)raw.ib - zero_b) * scale,
        .c = ((float)raw.ic - zero_c) * scale,
    };
    if (zero_left > 0U) {
        zero_left--;
        zero_sum[0] += raw.ia;
        zero_sum[1] += raw.ib;
        zero_sum[2] += raw.ic;
    }
    temp_raw = raw.temp;

    drive_sample(&drive, current, (float)raw.vbus * supply * VBUS_SCALE);
    encoder_begin(control_tick);

    if (++ms_divider >= TICKS_PER_MS) {
        ms_divider = 0U;
        vrefint += ((float)bridge_supply_next() - vrefint) * 0.02f;
        supply = limits_supply(vrefint, VREFINT_CAL);
        drive_slow(&drive, system_ms(), celsius);
    }
    if (control_tick) {
        drive_control(&drive, encoder.angle_ok && encoder.magnet_ok, encoder.counts);
        bridge_brake(drive.brake_on);
        if (drive.bridge_on) {
            bridge_set_duty(drive.duty);
        }
    }
    if (drive.bridge_on != bridge_on) {
        bridge_on = drive.bridge_on;
        if (!bridge_enable(bridge_on)) {
            drive_fault(&drive, bridge_driver_fault() ? FAULT_DRIVER : FAULT_OVERCURRENT);
            bridge_on = false;
        }
    }
    ticks++;
}

/* Trechos que mexem no acionamento fora da interrupção */
static void lock(void)
{
    NVIC_DisableIRQ(ADC1_2_IRQn);
    NVIC_DisableIRQ(TIM1_BRK_TIM15_IRQn);
}

static void unlock(void)
{
    NVIC_EnableIRQ(TIM1_BRK_TIM15_IRQn);
    NVIC_EnableIRQ(ADC1_2_IRQn);
}

static bool measure_zero(void)
{
    drv_calibrate(true);
    system_delay_ms(1U);
    lock();
    zero_sum[0] = 0U;
    zero_sum[1] = 0U;
    zero_sum[2] = 0U;
    zero_left = ZERO_SAMPLES;
    unlock();
    system_delay_ms(10U);
    drv_calibrate(false);
    system_delay_ms(1U);
    if (zero_left != 0U) {
        return false;
    }
    const float a = (float)zero_sum[0] / (float)ZERO_SAMPLES;
    const float b = (float)zero_sum[1] / (float)ZERO_SAMPLES;
    const float c = (float)zero_sum[2] / (float)ZERO_SAMPLES;
    if ((foc_clamp(a - 2048.0f, -ZERO_ERROR_MAX, ZERO_ERROR_MAX) != (a - 2048.0f)) ||
        (foc_clamp(b - 2048.0f, -ZERO_ERROR_MAX, ZERO_ERROR_MAX) != (b - 2048.0f)) ||
        (foc_clamp(c - 2048.0f, -ZERO_ERROR_MAX, ZERO_ERROR_MAX) != (c - 2048.0f))) {
        return false;
    }
    lock();
    zero_a = a;
    zero_b = b;
    zero_c = c;
    unlock();
    return true;
}

static void setup_driver(void)
{
    /* Reiniciar o driver derruba nFAULT por um instante: isso não é falha. */
    bridge_break_irq_ack();
    /* nFAULT só é confiável depois que o driver acordou e foi configurado. */
    const bool ok = drv_setup() && measure_zero() && !bridge_driver_fault() && bridge_break_clear();
    lock();
    drive_setup_done(&drive, ok);
    if (!clock_ok) {
        drive_fault(&drive, FAULT_CLOCK);
    }
    unlock();
}

static void can_task(uint32_t now)
{
    static uint32_t motion_ms, status_ms;
    static uint8_t listening;
    can_frame_t frame;

    can_poll(now);
    for (uint32_t i = 0U; (i < 6U) && can_receive(&frame); i++) {
        drive_command_t command;
        int32_t counts;
        float speed;
        if (canp_command(&frame, settings.node, &command)) {
            lock();
            drive_set_command(&drive, &command, now);
            unlock();
            if (command.follow != listening) {
                listening = command.follow;
                can_listen(listening);
            }
        } else if (canp_motion(&frame, listening, &counts, &speed)) {
            lock();
            drive_follow_update(&drive, counts, speed, now);
            unlock();
        }
    }

    if ((now - motion_ms) >= CANP_MOTION_MS) {
        motion_ms = now;
        lock();
        const bool valid = drive_rotor_valid(&drive);
        canp_build_motion(&drive, settings.node, &frame);
        unlock();
        /* Sem encoder o módulo se cala: quem o segue para, em vez de seguir um valor velho. */
        if (valid) {
            (void)can_send(&frame);
        }
    }
    if ((now - status_ms) >= CANP_STATUS_MS) {
        status_ms = now;
        lock();
        canp_build_status(&drive, settings.node, &frame);
        unlock();
        (void)can_send(&frame);
    }
}

static void print_status(void)
{
    static const char *const names[] = {"PARTIDA", "PRONTO", "ALINHA", "GIRA", "FALHA"};
    console_text(names[drive.state]);
    console_text(" VBUS ");
    console_fixed(drive.vbus, 2U);
    console_text(" V rpm ");
    console_fixed(drive.rotor.speed * 9.5493f, 1U);
    console_text(" Iq ");
    console_fixed(drive.bridge_on ? drive.idq.q : 0.0f, 2U);
    console_text(" A T ");
    console_fixed(drive.celsius, 1U);
    console_text(" C falhas ");
    console_number((int32_t)drive.faults);
    console_text("\r\n");
}

static uint32_t parse_number(const char *text)
{
    uint32_t value = 0U;
    while ((*text >= '0') && (*text <= '9') && (value < 1000U)) {
        value = value * 10U + (uint32_t)(*text - '0');
        text++;
    }
    return (*text == '\0') ? value : 0U;
}

static void save_settings(void)
{
    /* A flash para o núcleo: nada pode estar em movimento controlado. */
    console_text(settings_save(&settings) ? "gravado\r\n" : "erro ao gravar\r\n");
}

static void console_task(void)
{
    const char *line = console_line();
    if (line == NULL) {
        return;
    }
    const bool idle = !drive.bridge_on && (drive.state != DRIVE_ALIGN) && (drive.state != DRIVE_RUN);
    if (!idle) {
        console_text("desligue o motor antes\r\n");
    } else if (strncmp(line, "no ", 3U) == 0) {
        const uint32_t node = parse_number(line + 3);
        if ((node == 0U) || (node > CANP_NODE_MAX)) {
            console_text("no de 1 a 63\r\n");
            return;
        }
        settings.node = (uint8_t)node;
        save_settings();
        system_delay_ms(5U);
        system_fatal(); /* reinicia com o novo endereço */
    } else if (strcmp(line, "alinhar") == 0) {
        lock();
        drive.calibration.valid = false;
        unlock();
        settings.calibration.valid = false;
        save_settings();
    } else if (strcmp(line, "driver") == 0) {
        console_number((int32_t)drv_read_faults());
        console_text("\r\n");
    } else {
        console_text("no <1-63> | alinhar | driver\r\n");
    }
}

static void update_leds(uint32_t now)
{
    const uint32_t half = (drive.state == DRIVE_RUN) ? 100U : 500U;
    bridge_leds(((now / half) & 1U) == 0U, drive.state == DRIVE_FAULT);
}

int main(void)
{
    bridge_pins_init();
    system_watchdog_start();
    const bool by_watchdog = system_reset_by_watchdog();
    clock_ok = system_clock_init();
    console_init();
    settings = settings_load();
    drive_init(&drive, &settings.calibration);

    encoder_init();
    drv_init();
    bridge_init();
    NVIC_SetPriority(TIM1_BRK_TIM15_IRQn, 1U);
    NVIC_SetPriority(ADC1_2_IRQn, 1U);
    uint16_t first;
    if (!bridge_adc_init(&first)) {
        system_fatal();
    }
    vrefint = (float)first;
    supply = limits_supply(vrefint, VREFINT_CAL);
    unlock();

    console_text("\r\nFocDrive 1.0 no ");
    console_number(settings.node);
    console_text(by_watchdog ? " (watchdog)\r\n" : "\r\n");
    if (clock_ok) {
        (void)can_init(settings.node); /* sem cristal, o CAN fica desligado */
    } else {
        console_text("cristal nao partiu\r\n");
    }

    uint32_t last_ms = system_ms();
    uint32_t last_ticks = ticks;
    uint32_t report_ms = last_ms;

    for (;;) {
        const uint32_t now = system_ms();
        if (now != last_ms) {
            last_ms = now;
            /* O watchdog só é alimentado se a malha de controle estiver rodando. */
            if (ticks != last_ticks) {
                last_ticks = ticks;
                system_watchdog_feed();
            }
            celsius = limits_ntc_celsius(temp_raw);
            update_leds(now);
            can_task(now);
            console_task();
            if (drive.calibration_new) {
                settings.calibration = drive.calibration;
                save_settings();
                drive.calibration_new = false;
            }
            if ((drive.state == DRIVE_STARTUP) && (drive.vbus > SETUP_MIN_V)) {
                setup_driver();
            }
            if ((now - report_ms) >= REPORT_MS) {
                report_ms = now;
                print_status();
            }
        }
        __WFI();
    }
}
