/* Testes da lógica que não depende do hardware. */
#include <math.h>
#include <string.h>

#include "can_protocol.h"
#include "drive.h"
#include "params.h"

int run_tests(void);
int tests_run;
int first_failed_line;
static int failures;

static void check(int ok, int line)
{
    tests_run++;
    if (!ok) {
        failures++;
        if (first_failed_line == 0) {
            first_failed_line = line;
        }
    }
}
#define CHECK(x) check((x) ? 1 : 0, __LINE__)
#define NEAR(x, y, e) CHECK(fabsf((x) - (y)) <= (e))

#define HALF_TURN (0.5f * TWO_PI)

static void test_transforms(void)
{
    for (int k = -40; k <= 40; k++) {
        const float x = (float)k * 0.31f;
        const angle_t t = foc_sincos(x);
        NEAR(t.sin, sinf(x), 2e-5f);
        NEAR(t.cos, cosf(x), 2e-5f);
    }
    /* Correntes de 10 A em fase com o eixo q */
    const float x = 0.7f;
    const abc_t i = {.a = -10.0f * sinf(x), .b = -10.0f * sinf(x - TWO_PI / 3.0f), .c = -10.0f * sinf(x + TWO_PI / 3.0f)};
    const angle_t t = foc_sincos(x);
    const dq_t dq = foc_park(foc_clarke(i), t);
    NEAR(dq.d, 0.0f, 1e-3f);
    NEAR(dq.q, 10.0f, 1e-3f);
    const ab_t back = foc_unpark(dq, t);
    NEAR(back.alpha, i.a, 1e-3f);
    NEAR(foc_wrap(4.0f), 4.0f - TWO_PI, 1e-6f);
    NEAR(foc_wrap(-4.0f), TWO_PI - 4.0f, 1e-6f);
}

static void test_svpwm(void)
{
    const float vbus = 24.0f;
    for (int k = 0; k < 24; k++) {
        const angle_t t = foc_sincos((float)k * TWO_PI / 24.0f);
        const float v = vbus * DUTY_MAX * INV_SQRT3 * 0.999f;
        const abc_t d = foc_svpwm((ab_t){v * t.cos, v * t.sin}, vbus, DUTY_MAX);
        CHECK((d.a >= 0.0f) && (d.b >= 0.0f) && (d.c >= 0.0f));
        CHECK((d.a <= DUTY_MAX) && (d.b <= DUTY_MAX) && (d.c <= DUTY_MAX));
        /* A tensão entre fases é a pedida, mesmo no limite */
        NEAR((d.a - d.b) * vbus, 1.5f * v * t.cos - 0.8660254f * v * t.sin, 0.02f);
        NEAR((d.b - d.c) * vbus, 1.7320508f * v * t.sin, 0.02f);
    }
    const abc_t zero = foc_svpwm((ab_t){0.0f, 0.0f}, vbus, DUTY_MAX);
    NEAR(zero.a, 0.5f, 1e-6f);
}

static void test_pi(void)
{
    pi_ctrl_t pi = {.kp = 1.0f, .ki = 100.0f};
    for (int k = 0; k < 1000; k++) {
        CHECK(foc_pi(&pi, 10.0f, 0.0f, -5.0f, 5.0f, 0.001f) == 5.0f);
    }
    CHECK(pi.integral <= 5.0f);
    CHECK(foc_pi(&pi, -10.0f, 0.0f, -5.0f, 5.0f, 0.001f) < 0.0f);
}

static void test_tracker(void)
{
    tracker_t t;
    tracker_reset(&t, 0.0f);
    float angle = 0.0f;
    for (int k = 0; k < 15000; k++) {
        angle = foc_wrap(angle + 100.0f * CONTROL_S);
        tracker_step(&t, true, angle, PLL_BW, CONTROL_S);
    }
    NEAR(t.speed, 100.0f, 0.5f);
    CHECK((t.turns == 15) || (t.turns == 16));
    NEAR((float)tracker_counts(&t), 100.0f * 16384.0f / TWO_PI, 60.0f);
    tracker_step(&t, false, 0.0f, PLL_BW, CONTROL_S);
    NEAR(t.speed, 100.0f, 0.5f);
}

static void test_limits(void)
{
    current_budget_t b = {0};
    int ms = 0;
    while ((limits_phase_current(&b, 20.0f, 0.001f) > 15.0f) && (ms < 5000)) {
        ms++;
    }
    CHECK((ms > 1900) && (ms <= 2000));
    CHECK(limits_phase_current(&b, 9.5f, 0.001f) < 10.0f);
    for (int k = 0; k < 7000; k++) {
        (void)limits_phase_current(&b, 0.0f, 0.001f);
    }
    CHECK(limits_phase_current(&b, 0.0f, 0.001f) == CURRENT_PEAK_A);

    CHECK(limits_regen(24.0f) == 1.0f);
    NEAR(limits_regen(30.5f), 0.5f, 1e-3f);
    CHECK(limits_regen(32.0f) == 0.0f);
    CHECK(limits_input(20.0f, 0.0f) == CURRENT_PEAK_A);
    CHECK(limits_input(10.0f, 12.0f) < 10.0f);
    CHECK(limits_input(0.5f, 20.0f) == 0.0f);

    /* 1,212 V lidos em 3,0 V na fábrica */
    NEAR(limits_supply(1655.0f * 3.0f / 3.3f, 1655U), 1.0f, 1e-3f);
    NEAR(limits_supply(1655.0f * 3.0f / 3.16f, 1655U), 3.16f / 3.3f, 1e-3f);
    NEAR(limits_supply(1655.0f * 3.0f / 3.41f, 1655U), 3.41f / 3.3f, 1e-3f);
    CHECK(limits_supply(1500.0f, 0xFFFFU) == 1.0f);
    CHECK(limits_supply(0.0f, 1655U) == 1.0f);
    CHECK(limits_supply(100.0f, 1655U) == 1.07f);

    NEAR(limits_ntc_celsius(2048U), 25.0f, 0.1f);
    /* B = 3610: 10k a 25 graus e 1,45k a 80 */
    NEAR(limits_ntc_celsius((uint16_t)(4096.0f * 1.518f / 11.518f)), 80.0f, 1.0f);
    CHECK(limits_ntc_celsius(0U) > TEMP_TRIP_C);
    CHECK(limits_ntc_celsius(4095U) < TEMP_OPEN_C);
    CHECK(limits_temperature(60.0f) == 1.0f);
    NEAR(limits_temperature(90.0f), 0.5f, 1e-4f);
    CHECK(limits_temperature(101.0f) == 0.0f);
}

static void test_brake(void)
{
    brake_t b = {0};
    CHECK(!limits_brake(&b, 28.0f, 0.001f));
    CHECK(!limits_brake(&b, 29.1f, 0.001f));
    CHECK(limits_brake(&b, 29.8f, 0.001f));
    CHECK(limits_brake(&b, 29.4f, 0.001f));
    CHECK(!limits_brake(&b, 29.1f, 0.001f));
    int on = 0;
    for (int k = 0; k < 60000; k++) {
        on += limits_brake(&b, 30.0f, 0.001f) ? 1 : 0;
    }
    /* 90 W por fração do tempo: média perto de 25 W */
    const float mean = 90.0f * (float)on / 60000.0f;
    CHECK((mean > 20.0f) && (mean < 27.0f));
}

static const calibration_t calibrated = {.valid = true, .direction = 1, .offset = 0.0f};
static drive_t d;

static void ready(uint32_t now)
{
    drive_init(&d, &calibrated);
    drive_sample(&d, (abc_t){0.0f, 0.0f, 0.0f}, 24.0f);
    drive_control(&d, true, 0U);
    drive_setup_done(&d, true);
    const drive_command_t off = {.mode = MODE_SPEED, .current_limit = 10.0f};
    drive_set_command(&d, &off, now);
}

static void enable(uint8_t mode, int32_t setpoint, uint32_t now)
{
    const drive_command_t on = {.enable = true, .mode = mode, .current_limit = 10.0f, .setpoint = setpoint};
    drive_set_command(&d, &on, now);
    drive_slow(&d, now, 25.0f);
}

static void test_states(void)
{
    /* Depois do reset, um comando de ligar sem ter havido desligar é ignorado */
    drive_init(&d, &calibrated);
    drive_sample(&d, (abc_t){0.0f, 0.0f, 0.0f}, 24.0f);
    CHECK(d.state == DRIVE_STARTUP);
    drive_setup_done(&d, true);
    enable(MODE_SPEED, 1000, 0U);
    CHECK(d.state == DRIVE_READY);
    CHECK(!d.bridge_on);

    ready(0U);
    enable(MODE_SPEED, 1000, 1U);
    CHECK(d.state == DRIVE_RUN);
    drive_control(&d, true, 0U);
    CHECK(d.bridge_on);
    drive_slow(&d, 1U + COMMAND_TIMEOUT_MS - 1U, 25.0f);
    CHECK(d.state == DRIVE_RUN);
    drive_slow(&d, 1U + COMMAND_TIMEOUT_MS, 25.0f);
    CHECK((d.state == DRIVE_FAULT) && (d.faults == FAULT_COMMAND) && !d.bridge_on);

    /* A falha não sai com ligar; sai com desligar e limpar */
    enable(MODE_SPEED, 1000, 300U);
    CHECK(d.state == DRIVE_FAULT);
    const drive_command_t clear = {.clear = true, .mode = MODE_SPEED};
    drive_set_command(&d, &clear, 301U);
    CHECK((d.state == DRIVE_STARTUP) && (d.faults == 0U));

    ready(0U);
    enable(MODE_SPEED, 1000, 1U);
    for (int k = 0; k < 5; k++) {
        drive_control(&d, false, 0U);
    }
    CHECK((d.state == DRIVE_RUN) && drive_rotor_valid(&d));
    d.rotor.speed = 50.0f;
    drive_control(&d, false, 0U);
    CHECK(d.faults == FAULT_ENCODER);
    CHECK(!drive_rotor_valid(&d) && (d.rotor.speed == 0.0f));

    ready(0U);
    enable(MODE_SPEED, 1000, 1U);
    drive_control(&d, true, 0U);
    drive_sample(&d, (abc_t){26.0f, -13.0f, -13.0f}, 24.0f);
    CHECK(d.faults == FAULT_OVERCURRENT);

    ready(0U);
    drive_sample(&d, (abc_t){0.0f, 0.0f, 0.0f}, 29.5f);
    enable(MODE_SPEED, 1000, 1U);
    CHECK(d.faults == FAULT_OVERVOLTAGE);

    drive_init(&d, &calibrated);
    drive_setup_done(&d, false);
    CHECK(d.faults == FAULT_DRIVER_SETUP);
}

/* A contagem dá a volta em 32 bits: posição e "seguir" continuam no mesmo rumo. */
static void test_count_wrap(void)
{
    tracker_t t = {.turns = 131071, .angle = 0.0f};
    CHECK(tracker_counts(&t) == (INT32_MAX - 16383));
    t.turns = 131072;
    CHECK(tracker_counts(&t) == INT32_MIN);
    t.angle = -HALF_TURN;
    CHECK(tracker_counts(&t) == (INT32_MAX - 8191));
    t.turns = -131073;
    t.angle = 0.0f;
    CHECK(tracker_counts(&t) == (INT32_MAX - 16383));
    CHECK(foc_count_diff(INT32_MIN, INT32_MAX) == 1);
    CHECK(foc_count_diff(INT32_MAX, INT32_MIN) == -1);

    /* Atravessa a virada nos dois sentidos, de meia em meia volta */
    for (int32_t direction = -1; direction <= 1; direction += 2) {
        t.turns = (direction > 0) ? 131070 : -131070;
        t.angle = 0.0f;
        int32_t last = tracker_counts(&t);
        for (int k = 0; k < 8; k++) {
            tracker_step(&t, false, 0.0f, PLL_BW, CONTROL_S);
            t.speed = (float)direction * HALF_TURN / CONTROL_S;
            tracker_step(&t, false, 0.0f, PLL_BW, CONTROL_S);
            t.speed = 0.0f;
            const int32_t now = tracker_counts(&t);
            const int32_t moved = foc_count_diff(now, last) * direction;
            CHECK((moved > 8180) && (moved < 8204));
            last = now;
        }
    }

    /* Posição: alvo uma volta adiante, do outro lado da virada */
    ready(0U);
    d.rotor.turns = 131071;
    d.rotor.angle = 0.9f * TWO_PI * 0.5f;
    int32_t here = tracker_counts(&d.rotor);
    enable(MODE_POSITION, (int32_t)((uint32_t)here + 16384U), 1U);
    CHECK(d.command.setpoint < 0);
    for (int k = 0; k < 20; k++) {
        drive_control(&d, false, 0U);
        d.encoder_misses = 0U;
    }
    CHECK((d.state == DRIVE_RUN) && (d.speed_ref > 10.0f) && (d.iq_ref > 0.0f));

    /* Seguir: o outro nó cruza a virada enquanto este está longe dela */
    ready(0U);
    drive_command_t follow = {.enable = true, .mode = MODE_FOLLOW, .current_limit = 10.0f, .follow = 2U};
    drive_set_command(&d, &follow, 1U);
    drive_slow(&d, 1U, 25.0f);
    drive_follow_update(&d, INT32_MAX - 100, 0.0f, 1U);
    drive_slow(&d, 2U, 25.0f);
    CHECK(d.follow_locked);
    drive_follow_update(&d, INT32_MIN + 899, 0.0f, 2U);
    for (int k = 0; k < 20; k++) {
        drive_control(&d, false, 0U);
        d.encoder_misses = 0U;
    }
    /* 1000 contagens à frente: 25/s vezes 0,38 rad */
    CHECK((d.speed_ref > 7.0f) && (d.speed_ref < 10.5f));

    /* Seguir: agora quem cruza é este */
    d.rotor.turns = 131072;
    d.rotor.speed = 0.0f;
    d.rotor.angle = 0.0f;
    d.own_base = INT32_MAX;
    d.follow_base = 0;
    drive_follow_update(&d, 1001, 0.0f, 3U);
    for (int k = 0; k < 20; k++) {
        drive_control(&d, false, 0U);
        d.encoder_misses = 0U;
    }
    CHECK((d.speed_ref > 7.0f) && (d.speed_ref < 10.5f));
}

static void test_protocol(void)
{
    drive_command_t c;
    can_frame_t f = {.id = 0x105U, .length = 8U, .data = {1U, 2U, 0xE8U, 3U, 0x18U, 0xFCU, 0xFFU, 0xFFU}};
    CHECK(canp_command(&f, 5U, &c));
    CHECK(c.enable && !c.clear && (c.mode == MODE_SPEED) && (c.setpoint == -1000));
    NEAR(c.current_limit, 10.0f, 1e-3f);
    CHECK(!canp_command(&f, 6U, &c));
    f.length = 7U;
    CHECK(!canp_command(&f, 5U, &c));
    f.length = 8U;
    f.id = CANP_ID_COMMAND;
    CHECK(!canp_command(&f, 5U, &c));
    f.data[0] = 0U;
    CHECK(canp_command(&f, 5U, &c) && !c.enable);
    f.data[1] = 5U;
    CHECK(!canp_command(&f, 5U, &c));
    can_frame_t g = {.id = 0x105U, .length = 8U, .data = {1U, 4U, 0U, 4U, 5U, 0U, 0U, 0U}};
    CHECK(!canp_command(&g, 5U, &c)); /* não segue a si mesmo */
    g.data[4] = 7U;
    CHECK(canp_command(&g, 5U, &c) && (c.follow == 7U));

    ready(0U);
    d.rotor.angle = 1.0f;
    d.rotor.turns = -3;
    d.rotor.speed = -100.0f;
    can_frame_t m;
    canp_build_motion(&d, 9U, &m);
    int32_t counts;
    float speed;
    CHECK(canp_motion(&m, 9U, &counts, &speed));
    CHECK(counts == tracker_counts(&d.rotor));
    NEAR(speed, -100.0f, 0.2f);
    CHECK(!canp_motion(&m, 8U, &counts, &speed));
    CHECK(!canp_motion(&m, 0U, &counts, &speed));
    canp_build_status(&d, 9U, &m);
    CHECK((m.id == 0x289U) && ((m.data[0] & 15U) == (uint8_t)DRIVE_READY));
    CHECK((m.data[4] | (m.data[5] << 8)) == 2400);
}

int run_tests(void)
{
    test_transforms();
    test_svpwm();
    test_pi();
    test_tracker();
    test_limits();
    test_brake();
    test_states();
    test_count_wrap();
    test_protocol();
    return failures;
}
