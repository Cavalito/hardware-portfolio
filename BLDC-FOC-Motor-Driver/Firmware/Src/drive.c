#include "drive.h"

#include <math.h>
#include <string.h>

#include "params.h"

#define COUNTS_TO_RAD   (TWO_PI / 16384.0f)
#define TENTH_RPM       (TWO_PI / 600.0f)
#define ENCODER_MISSES  6U      /* 0,4 ms sem leitura válida */
#define APPLY_DELAY_S   (1.5f * TICK_S) /* da amostra ao meio da aplicação da tensão */

static void bridge_off(drive_t *d)
{
    d->bridge_on = false;
    d->duty = (abc_t){0.0f, 0.0f, 0.0f};
    d->iq_ref = 0.0f;
    d->id_ref = 0.0f;
    d->vd = 0.0f;
    d->vq = 0.0f;
    d->input_current = 0.0f;
    d->input_limit = CURRENT_PEAK_A;
    d->pi_d.integral = 0.0f;
    d->pi_q.integral = 0.0f;
    d->pi_speed.integral = 0.0f;
}

void drive_init(drive_t *d, const calibration_t *calibration)
{
    memset(d, 0, sizeof *d);
    d->input_limit = CURRENT_PEAK_A;
    d->calibration = *calibration;
    if (!d->calibration.valid) {
        d->calibration.direction = 1;
    }
    d->pi_d = (pi_ctrl_t){.kp = CURRENT_KP, .ki = CURRENT_KI};
    d->pi_q = d->pi_d;
    d->pi_speed = (pi_ctrl_t){.kp = SPEED_KP, .ki = SPEED_KI};
    d->celsius = 25.0f;
}

void drive_fault(drive_t *d, uint32_t faults)
{
    bridge_off(d);
    d->faults |= faults;
    d->last_faults = d->faults;
    d->state = DRIVE_FAULT;
    d->armed = false;
}

void drive_setup_done(drive_t *d, bool ok)
{
    if (!ok) {
        drive_fault(d, FAULT_DRIVER_SETUP);
    } else if (d->state == DRIVE_STARTUP) {
        d->state = DRIVE_READY;
    }
}

void drive_sample(drive_t *d, abc_t current, float vbus)
{
    d->current = current;
    d->vbus = vbus;
    if (!d->bridge_on) {
        return;
    }
    if ((fabsf(current.a) > CURRENT_TRIP_A) || (fabsf(current.b) > CURRENT_TRIP_A) ||
        (fabsf(current.c) > CURRENT_TRIP_A)) {
        drive_fault(d, FAULT_OVERCURRENT);
    }
}

static float encoder_angle(const drive_t *d, uint16_t counts)
{
    const float angle = (float)d->calibration.direction * (float)counts * COUNTS_TO_RAD;
    return foc_wrap(angle);
}

static void set_state_running(drive_t *d)
{
    d->pi_speed.integral = 0.0f;
    d->speed_ref = d->rotor.speed;
    d->iq_ref = 0.0f;
    d->follow_locked = false;
    d->stall_ms = 0U;
    d->state = DRIVE_RUN;
}

/* Gira o campo uma volta elétrica, parando no começo e no fim. O deslocamento
   do encoder diz o sentido, confirma os pares de polos e dá o ângulo zero. */
static float align_step(drive_t *d)
{
    const float t = d->align_time;
    const int32_t position = tracker_counts(&d->rotor);
    d->align_time += CONTROL_S;
    d->id_ref = ALIGN_CURRENT_A * foc_clamp(t / ALIGN_RAMP_S, 0.0f, 1.0f);
    d->iq_ref = 0.0f;

    const float start = ALIGN_RAMP_S + ALIGN_HOLD_S;
    if (t < start) {
        d->align_start = position;
        return 0.0f;
    }
    if (t < (start + ALIGN_TURN_S)) {
        return TWO_PI * (t - start) / ALIGN_TURN_S;
    }
    if (t < (start + ALIGN_TURN_S + ALIGN_HOLD_S)) {
        return TWO_PI;
    }

    const float moved = (float)foc_count_diff(position, d->align_start) * COUNTS_TO_RAD * (float)MOTOR_POLE_PAIRS;
    if (fabsf(fabsf(moved) - TWO_PI) > (0.3f * TWO_PI)) {
        drive_fault(d, FAULT_ALIGN);
        return 0.0f;
    }
    if (moved < 0.0f) {
        d->calibration.direction = -1;
        tracker_reset(&d->rotor, -d->rotor.angle);
    } else {
        tracker_reset(&d->rotor, d->rotor.angle);
    }
    const float turns = d->rotor.angle * (float)MOTOR_POLE_PAIRS / TWO_PI;
    d->calibration.offset = (turns - floorf(turns)) * TWO_PI;
    d->calibration.valid = true;
    d->calibration_new = true;
    bridge_off(d);
    d->state = DRIVE_READY;   /* a gravação é feita com a ponte desligada */
    return 0.0f;
}

static float position_speed(const drive_t *d, float error, float gain)
{
    /* Perto do alvo é proporcional; longe, respeita a desaceleração possível. */
    const float brake = sqrtf(SPEED_ACCEL * fabsf(error));
    return foc_clamp(gain * error, -brake, brake) + ((d->command.mode == MODE_FOLLOW) ? d->follow_speed : 0.0f);
}

static void speed_loop(drive_t *d)
{
    const drive_command_t *c = &d->command;
    const float speed = d->rotor.speed;
    const float regen = limits_regen(d->vbus);
    const float forward = d->limit_forward * ((speed < 0.0f) ? regen : 1.0f);
    const float reverse = d->limit_reverse * ((speed > 0.0f) ? regen : 1.0f);

    if (c->mode == MODE_TORQUE) {
        /* Sem carga, o torque constante dispara a velocidade: corta perto do limite. */
        const float target = (float)c->setpoint * 0.001f;
        const float over = foc_clamp((MOTOR_MAX_SPEED - fabsf(speed)) / (0.1f * MOTOR_MAX_SPEED), 0.0f, 1.0f);
        const float scale = ((target * speed) > 0.0f) ? over : 1.0f;
        d->iq_ref = foc_clamp(target * scale, -reverse, forward);
        d->speed_ref = speed;
        return;
    }

    float target = 0.0f;
    if (c->mode == MODE_SPEED) {
        target = (float)c->setpoint * TENTH_RPM;
    } else if (c->mode == MODE_POSITION) {
        const int32_t left = foc_count_diff(c->setpoint, tracker_counts(&d->rotor));
        target = position_speed(d, (float)left * COUNTS_TO_RAD, POSITION_KP);
    } else if (d->follow_locked) {
        const int32_t theirs = foc_count_diff(d->follow_counts, d->follow_base);
        const int32_t ours = foc_count_diff(tracker_counts(&d->rotor), d->own_base);
        /* A posição recebida envelhece: soma o que o outro andou desde então. */
        const float lead = d->follow_speed * 0.001f * ((float)d->follow_age_ms + FOLLOW_DELAY_MS);
        const float error = (float)foc_count_diff(theirs, ours) * COUNTS_TO_RAD + lead;
        target = position_speed(d, error, FOLLOW_KP);
    }
    target = foc_clamp(target, -MOTOR_MAX_SPEED, MOTOR_MAX_SPEED);
    if (c->mode == MODE_SPEED) {
        const float step = SPEED_ACCEL * SPEED_S;
        d->speed_ref += foc_clamp(target - d->speed_ref, -step, step);
    } else {
        d->speed_ref = target;
    }
    d->iq_ref = foc_pi(&d->pi_speed, d->speed_ref - speed, 0.0f, -reverse, forward, SPEED_S);
}

bool drive_rotor_valid(const drive_t *d)
{
    return d->encoder_misses < ENCODER_MISSES;
}

void drive_control(drive_t *d, bool encoder_ok, uint16_t counts)
{
    /* A leitura traz o ângulo de um período de PWM atrás. */
    const float measured = foc_wrap(encoder_angle(d, counts) + d->rotor.speed * TICK_S);
    tracker_step(&d->rotor, encoder_ok, measured, PLL_BW, CONTROL_S);
    if (encoder_ok) {
        d->encoder_misses = 0U;
    } else if (++d->encoder_misses >= ENCODER_MISSES) {
        d->encoder_misses = ENCODER_MISSES;
        d->rotor.speed = 0.0f; /* sem leitura não há movimento a informar */
        if (d->bridge_on) {
            drive_fault(d, FAULT_ENCODER);
        }
    }

    d->brake_on = limits_brake(&d->brake, d->vbus, CONTROL_S);

    float electrical = (float)MOTOR_POLE_PAIRS * d->rotor.angle - d->calibration.offset;
    if (d->state == DRIVE_ALIGN) {
        electrical = align_step(d);
    } else if (d->state == DRIVE_RUN) {
        if (++d->divider >= SPEED_DIVIDER) {
            d->divider = 0U;
            speed_loop(d);
        }
        d->id_ref = 0.0f;
    }
    if ((d->state != DRIVE_ALIGN) && (d->state != DRIVE_RUN)) {
        return;
    }

    if (fabsf(d->current.a + d->current.b + d->current.c) > CURRENT_SUM_A) {
        drive_fault(d, FAULT_CURRENT_SENSE);
        return;
    }

    const bool run = d->state == DRIVE_RUN;
    const float omega = run ? (d->rotor.speed * (float)MOTOR_POLE_PAIRS) : 0.0f;
    const ab_t i = foc_clarke(d->current);
    d->idq = foc_park(i, foc_sincos(electrical));

    const float vmax = d->vbus * (DUTY_MAX * INV_SQRT3);
    const float error_d = d->id_ref - d->idq.d;
    const float error_q = d->iq_ref - d->idq.q;
    d->vd = foc_pi(&d->pi_d, error_d, -omega * MOTOR_L * d->idq.q, -vmax, vmax, CONTROL_S);
    const float vq_max = sqrtf(vmax * vmax - d->vd * d->vd);
    d->vq = foc_pi(&d->pi_q, error_q, omega * (MOTOR_FLUX + MOTOR_L * d->idq.d), -vq_max, vq_max, CONTROL_S);

    const ab_t v = foc_unpark((dq_t){d->vd, d->vq}, foc_sincos(electrical + omega * APPLY_DELAY_S));
    d->duty = foc_svpwm(v, d->vbus, DUTY_MAX);
    d->bridge_on = true;
    const float power = 1.5f * (d->vd * d->idq.d + d->vq * d->idq.q);
    d->input_current += (power / d->vbus - d->input_current) * 0.05f;
}

static void update_limits(drive_t *d)
{
    const float peak = sqrtf(d->idq.d * d->idq.d + d->idq.q * d->idq.q);
    float limit = limits_phase_current(&d->budget, d->bridge_on ? peak : 0.0f, 0.001f);
    if (d->command.current_limit < limit) {
        limit = d->command.current_limit;
    }
    limit *= limits_temperature(d->celsius);
    d->input_limit = limits_input(d->input_limit, d->input_current);
    const float input = d->input_limit;
    /* O limite de entrada vale só para o lado que puxa energia da fonte. */
    d->limit_forward = ((d->vq > 0.0f) && (input < limit)) ? input : limit;
    d->limit_reverse = ((d->vq < 0.0f) && (input < limit)) ? input : limit;
}

static void check_stall(drive_t *d)
{
    const bool closed_loop = d->command.mode >= MODE_SPEED;
    const float limit = (d->iq_ref >= 0.0f) ? d->limit_forward : d->limit_reverse;
    if (closed_loop && (fabsf(d->rotor.speed) < STALL_SPEED) && (fabsf(d->iq_ref) > 1.0f) &&
        (fabsf(d->iq_ref) > (0.9f * limit))) {
        if (++d->stall_ms >= STALL_MS) {
            drive_fault(d, FAULT_STALL);
        }
    } else {
        d->stall_ms = 0U;
    }
}

void drive_slow(drive_t *d, uint32_t now_ms, float celsius)
{
    d->celsius += (celsius - d->celsius) * 0.05f;
    update_limits(d);
    if (d->follow_age_ms < FOLLOW_TIMEOUT_MS) {
        d->follow_age_ms++;
    }

    const bool active = (d->state == DRIVE_RUN) || (d->state == DRIVE_ALIGN);
    if (active) {
        uint32_t faults = 0U;
        if (d->vbus < VBUS_MIN_V) {
            faults |= FAULT_UNDERVOLTAGE;
        }
        if (d->vbus > VBUS_TRIP_V) {
            faults |= FAULT_OVERVOLTAGE;
        }
        if ((d->celsius > TEMP_TRIP_C) || (d->celsius < TEMP_OPEN_C)) {
            faults |= FAULT_TEMPERATURE;
        }
        if ((now_ms - d->command_ms) >= COMMAND_TIMEOUT_MS) {
            faults |= FAULT_COMMAND;
        }
        if ((d->command.mode == MODE_FOLLOW) && d->follow_locked &&
            ((now_ms - d->follow_ms) >= FOLLOW_TIMEOUT_MS)) {
            faults |= FAULT_FOLLOW;
        }
        if (faults != 0U) {
            drive_fault(d, faults);
            return;
        }
        if (!d->command.enable) {
            bridge_off(d);
            d->state = DRIVE_READY;
            return;
        }
    }

    if (d->state == DRIVE_RUN) {
        check_stall(d);
        if ((d->command.mode == MODE_FOLLOW) && !d->follow_locked && d->follow_seen &&
            ((now_ms - d->follow_ms) < FOLLOW_TIMEOUT_MS)) {
            d->follow_base = d->follow_counts;
            d->own_base = tracker_counts(&d->rotor);
            d->follow_locked = true;
        }
    } else if ((d->state == DRIVE_READY) && d->command.enable && d->armed && !d->calibration_new &&
               ((now_ms - d->command_ms) < COMMAND_TIMEOUT_MS) && (d->command.mode != MODE_NONE)) {
        if ((d->vbus < VBUS_START_V) || (d->vbus > VBUS_START_MAX_V)) {
            drive_fault(d, (d->vbus < VBUS_START_V) ? FAULT_UNDERVOLTAGE : FAULT_OVERVOLTAGE);
        } else if (d->encoder_misses >= ENCODER_MISSES) {
            drive_fault(d, FAULT_ENCODER);
        } else if (!d->calibration.valid) {
            d->calibration.direction = 1;
            d->align_time = 0.0f;
            d->state = DRIVE_ALIGN;
        } else {
            set_state_running(d);
        }
    }
}

void drive_set_command(drive_t *d, const drive_command_t *command, uint32_t now_ms)
{
    if ((command->mode != d->command.mode) || (command->follow != d->command.follow)) {
        d->follow_locked = false;
        d->follow_seen = false;
        d->pi_speed.integral = d->iq_ref;   /* troca de modo sem degrau */
        d->speed_ref = d->rotor.speed;
    }
    d->command = *command;
    d->command.current_limit = foc_clamp(command->current_limit, 0.0f, CURRENT_PEAK_A);
    d->command_ms = now_ms;
    if (command->enable) {
        return;
    }
    d->armed = true;
    if (command->clear && (d->state == DRIVE_FAULT)) {
        d->faults = 0U;
        d->state = DRIVE_STARTUP; /* o DRV8323 é configurado e conferido de novo */
    }
}

void drive_follow_update(drive_t *d, int32_t counts, float speed, uint32_t now_ms)
{
    d->follow_counts = counts;
    d->follow_speed = speed;
    d->follow_ms = now_ms;
    d->follow_age_ms = 0U;
    d->follow_seen = true;
}
