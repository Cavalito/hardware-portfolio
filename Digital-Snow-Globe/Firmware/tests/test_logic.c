/* Testes da lógica que não depende do hardware. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "../Inc/app.h"
#include "../Inc/motion.h"
#include "../Inc/music.h"
#include "../Inc/snow.h"
#include "../Inc/supply.h"
#include "../Inc/view.h"

int run_tests(void);
int tests_run;
int first_failed_line;
int failed_lines[16];
static int failures;

static void check(bool ok, int line)
{
    tests_run++;
    if (!ok) {
        if (failures == 0) {
            first_failed_line = line;
        }
        failed_lines[failures & 15] = line;
        failures++;
    }
}
#define CHECK(x) check((x), __LINE__)

static app_t app; /* grande demais para a pilha dos testes */
static snow_t snow;
static image_t image;
static uint8_t pwm[VIEW_PWM_COUNT];

/* ---- neve ---- */

/* Quantidade certa, cada floco dentro do círculo e sozinho na sua célula. */
static bool conserved(const snow_t *s)
{
    uint32_t cells = 0U;
    uint8_t seen[SNOW_SIZE][SNOW_SIZE] = {{0U}};
    for (int32_t y = 0; y < SNOW_SIZE; y++) {
        for (int32_t x = 0; x < SNOW_SIZE; x++) {
            cells += s->taken[y][x];
        }
    }
    if (cells != SNOW_FLAKES) {
        return false;
    }
    for (uint32_t i = 0U; i < SNOW_FLAKES; i++) {
        const int32_t x = s->flake[i].x >> 16;
        const int32_t y = s->flake[i].y >> 16;
        if (!snow_inside(x, y) || (seen[y][x] != 0U) || (s->taken[y][x] == 0U)) {
            return false;
        }
        seen[y][x] = 1U;
    }
    return true;
}

/* Centro de massa em centésimos de célula, a partir do centro do globo */
static void centre(const snow_t *s, int32_t *cx, int32_t *cy)
{
    int32_t sx = 0;
    int32_t sy = 0;
    for (uint32_t i = 0U; i < SNOW_FLAKES; i++) {
        sx += s->flake[i].x >> 8;
        sy += s->flake[i].y >> 8;
    }
    *cx = (((sx / (int32_t)SNOW_FLAKES) * 100) / 256) - 650;
    *cy = (((sy / (int32_t)SNOW_FLAKES) * 100) / 256) - 650;
}

static void test_shape(void)
{
    uint32_t cells = 0U;
    for (int32_t y = -2; y < (SNOW_SIZE + 2); y++) {
        for (int32_t x = -2; x < (SNOW_SIZE + 2); x++) {
            const int32_t dx = x - 6;
            const int32_t dy = y - 6;
            const bool expected = ((dx * dx) + (dy * dy)) <= 41;
            CHECK(snow_inside(x, y) == expected);
            cells += expected ? 1U : 0U;
        }
    }
    CHECK(cells == SNOW_CELLS);
}

static void test_conservation(void)
{
    /* gravidade girando, sacudidas fortes e acelerações absurdas */
    static const int16_t pull[8][2] = {{0, -1000}, {1000, 0}, {707, 707}, {-1000, 30}, {0, 1000}, {4000, -4000}, {-32000, 32000}, {5, -5}};
    for (uint32_t seed = 0U; seed < 4U; seed++) {
        snow_init(&snow, seed * 7919U);
        CHECK(conserved(&snow));
        for (uint32_t k = 0U; k < 400U; k++) {
            const int16_t *p = pull[(k / 25U) % 8U];
            snow_step(&snow, p[0], p[1], ((k / 60U) & 1U) != 0U ? 255U : 0U);
            CHECK(conserved(&snow));
        }
    }
}

static void test_piles(void)
{
    /* a neve termina do lado para onde a placa pende, em 16 ângulos */
    static const int16_t unit[16][2] = {{0, -1000}, {383, -924}, {707, -707}, {924, -383}, {1000, 0}, {924, 383}, {707, 707}, {383, 924},
                                        {0, 1000}, {-383, 924}, {-707, 707}, {-924, 383}, {-1000, 0}, {-924, -383}, {-707, -707}, {-383, -924}};
    snow_init(&snow, 3U);
    for (uint32_t a = 0U; a < 16U; a++) {
        for (uint32_t k = 0U; k < 300U; k++) {
            snow_step(&snow, unit[a][0], unit[a][1], 0U);
        }
        int32_t cx = 0;
        int32_t cy = 0;
        centre(&snow, &cx, &cy);
        /* 48 células de 137 no fundo: centro de massa perto de 3,4 células do centro */
        const int32_t along = ((cx * unit[a][0]) + (cy * unit[a][1])) / 1000;
        const int32_t across = ((cx * unit[a][1]) - (cy * unit[a][0])) / 1000;
        CHECK((along > 290) && (along < 400));
        CHECK((across > -60) && (across < 60));
        CHECK(conserved(&snow));
    }
}

static void test_rest(void)
{
    /* assentada, a neve para; sacudida, volta a voar */
    snow_init(&snow, 11U);
    for (uint32_t k = 0U; k < 500U; k++) {
        snow_step(&snow, 0, -1000, 0U);
    }
    uint32_t moves = 0U;
    for (uint32_t k = 0U; k < 100U; k++) {
        snow_step(&snow, 0, -1000, 0U);
        moves += snow.moving;
    }
    CHECK(moves < 20U);
    snow_draw(&snow, image);
    uint32_t light = 0U;
    uint32_t bright = 0U;
    for (uint32_t y = 0U; y < 13U; y++) {
        for (uint32_t x = 0U; x < 13U; x++) {
            light += image[y][x];
            bright += (image[y][x] > 200U) ? 1U : 0U;
        }
    }
    CHECK(bright >= 40U);
    CHECK((light > (SNOW_FLAKES * 215U)) && (light <= (SNOW_FLAKES * 256U)));
    for (uint32_t k = 0U; k < 50U; k++) {
        snow_step(&snow, 0, -1000, 255U);
    }
    int32_t cx = 0;
    int32_t cy = 0;
    centre(&snow, &cx, &cy);
    CHECK(cy > -200); /* espalhada pelo globo */
}

static void test_fall_time(void)
{
    /* um floco leva de 2 a 7 segundos para atravessar o globo */
    snow_init(&snow, 5U);
    for (uint32_t k = 0U; k < 400U; k++) {
        snow_step(&snow, 0, 1000, 0U);
    }
    uint32_t steps = 0U;
    int32_t cx = 0;
    int32_t cy = 0;
    do {
        snow_step(&snow, 0, -1000, 0U);
        centre(&snow, &cx, &cy);
        steps++;
    } while ((cy > -300) && (steps < 1000U));
    CHECK((steps > 100U) && (steps < 350U));
}

/* ---- movimento ---- */
static void test_motion(void)
{
    motion_t m;
    motion_init(&m);
    /* em pé: o eixo X do sensor aponta para baixo e lê -1 g */
    motion_update(&m, -1000, 0, 0);
    CHECK((m.gx == 0) && (m.gy == -1000) && (m.stir == 0U));
    /* tombado para a direita (o lado direito para baixo): Y do sensor aponta para a esquerda, que ficou em cima */
    motion_update(&m, 0, 1000, 0);
    CHECK((m.gx == 1000) && (m.gy == 0));
    /* de cabeça para baixo */
    motion_update(&m, 1000, 0, 0);
    CHECK(m.gy == 1000);

    /* girar devagar não é sacudir */
    motion_init(&m);
    for (int32_t k = 0; k < 200; k++) {
        motion_update(&m, -1000 + (k * 5), k * 5, 0);
        CHECK(m.stir == 0U);
    }
    /* sacudir a 4 Hz com 2 g levanta a neve em meio segundo */
    motion_init(&m);
    for (int32_t k = 0; k < 25; k++) {
        motion_update(&m, -1000, ((k / 6) & 1) != 0 ? 2000 : -2000, 0);
    }
    CHECK(m.stir > 200U);
    /* e ela se acalma sozinha em 1 a 3 s */
    uint32_t steps = 0U;
    while ((m.stir > 0U) && (steps < 1000U)) {
        motion_fallback(&m);
        steps++;
    }
    CHECK((steps > 60U) && (steps < 150U));
    CHECK((m.gx == 0) && (m.gy == -1000));
}

/* ---- matriz ---- */
static void test_view(void)
{
    uint8_t used[VIEW_PWM_COUNT] = {0U};
    uint32_t per_row[12] = {0U};
    for (int32_t y = 0; y < SNOW_SIZE; y++) {
        for (int32_t x = 0; x < SNOW_SIZE; x++) {
            if (snow_inside(x, y)) {
                const uint32_t i = view_index(x, y);
                CHECK(i < VIEW_PWM_COUNT);
                CHECK(used[i] == 0U); /* nenhum LED repetido */
                used[i] = 1U;
                per_row[i / 16U]++;
            }
        }
    }
    for (uint32_t k = 0U; k < 12U; k++) {
        CHECK(per_row[k] <= 14U); /* corrente de pico por linha */
    }
    /* pontos conferidos com o esquemático: LD1, LD137 e o centro */
    CHECK(view_index(4, 12) == 8U);
    CHECK(view_index(8, 0) == ((11U * 16U) + 1U));
    CHECK(view_index(6, 6) == ((6U * 16U) + 6U));

    /* tudo aceso não passa do limite de corrente */
    memset(image, 255, sizeof image);
    const uint32_t total = view_convert((const uint8_t(*)[SNOW_SIZE])image, 256U, pwm);
    CHECK((total <= VIEW_BUDGET) && (total > ((VIEW_BUDGET * 9U) / 10U)));
    /* apagado é apagado, e luz fraca não some */
    CHECK(view_convert((const uint8_t(*)[SNOW_SIZE])image, 0U, pwm) == 0U);
    view_clear(image);
    image[6][6] = 40U;
    CHECK(view_convert((const uint8_t(*)[SNOW_SIZE])image, APP_BRIGHT_DIM, pwm) > 0U);

    /* o nível da bateria cresce com a carga */
    uint32_t before = 0U;
    for (uint32_t p = 0U; p <= 100U; p += 12U) {
        view_battery(image, p, 0U, false);
        const uint32_t now = view_convert((const uint8_t(*)[SNOW_SIZE])image, 128U, pwm);
        CHECK(now > before);
        before = now;
    }
}

/* ---- bateria ---- */
static void feed(supply_t *s, uint32_t mv, uint32_t ts, bool usb, bool chg, uint32_t times)
{
    for (uint32_t i = 0U; i < times; i++) {
        supply_update(s, mv, ts, usb, chg);
    }
}

static void test_supply(void)
{
    supply_t s;
    uint32_t last = 0U;
    for (uint32_t mv = 2500U; mv < 4400U; mv += 5U) {
        const uint32_t p = supply_percent(mv);
        CHECK((p >= last) && (p <= 100U));
        last = p;
    }
    CHECK((supply_percent(3450U) == 0U) && (supply_percent(4200U) == 100U) && (supply_percent(3810U) == 50U));

    supply_init(&s);
    feed(&s, 3900U, 0U, false, false, 50U);
    CHECK(!s.low && !s.empty && !s.inhibit);
    /* queda de 0,5 s não desliga; de 1 s desliga */
    feed(&s, 3300U, 0U, false, false, 5U);
    CHECK(!s.empty);
    feed(&s, 3900U, 0U, false, false, 80U);
    feed(&s, 3400U, 0U, false, false, 11U);
    CHECK(s.empty);
    /* sem histerese ligaria e desligaria: só volta acima de 3,65 V */
    feed(&s, 3600U, 0U, false, false, 100U);
    CHECK(s.empty && s.low);
    feed(&s, 3700U, 0U, false, false, 100U);
    CHECK(!s.empty && !s.low);
    feed(&s, 3400U, 750U, true, true, 20U);
    CHECK(!s.empty && s.charging && !s.inhibit);

    /* temperatura da célula */
    supply_init(&s);
    feed(&s, 3800U, 750U, true, true, 20U);
    CHECK((s.temp == TEMP_OK) && s.charging);
    feed(&s, 3800U, 1500U, true, true, 2U);
    CHECK((s.temp == TEMP_COLD) && s.inhibit && !s.charging);
    feed(&s, 3800U, 1350U, true, false, 2U);
    CHECK(s.temp == TEMP_COLD); /* margem */
    feed(&s, 3800U, 1250U, true, false, 2U);
    CHECK(s.temp == TEMP_OK);
    feed(&s, 3800U, 330U, true, true, 2U);
    CHECK((s.temp == TEMP_HOT) && s.inhibit);
    feed(&s, 3800U, 355U, true, true, 2U);
    CHECK(s.temp == TEMP_HOT);
    feed(&s, 3800U, 400U, true, true, 2U);
    CHECK(s.temp == TEMP_OK);
    feed(&s, 3800U, 2900U, true, true, 2U);
    CHECK((s.temp == TEMP_SENSOR) && s.inhibit); /* fio solto */
    feed(&s, 3800U, 10U, true, true, 2U);
    CHECK((s.temp == TEMP_SENSOR) && s.inhibit); /* em curto */
    feed(&s, 3800U, 10U, false, false, 1U);
    CHECK(!s.inhibit); /* sem USB o termistor não tem corrente e não vale */

    /* tensão alta demais bloqueia a carga; carga completa */
    feed(&s, 4350U, 750U, true, true, 100U);
    CHECK(s.over && s.inhibit);
    feed(&s, 4190U, 750U, true, false, 100U);
    CHECK(!s.over && s.full && !s.charging);
}

/* ---- música ---- */
static void test_music(void)
{
    static music_t m;
    CHECK((music_length(0U) % 12U) == 0U); /* compassos 3/4 completos */
    CHECK((music_length(1U) % 16U) == 0U); /* compassos 4/4 completos */
    music_init(&m);
    CHECK(music_sample(&m) == MUSIC_MID);
    for (uint32_t song = 0U; song < MUSIC_SONGS; song++) {
        music_start(&m, song);
        uint32_t count = 0U;
        uint32_t clipped = 0U;
        uint32_t low = 255U;
        uint32_t high = 0U;
        while (m.playing && (count < (90U * MUSIC_RATE_HZ))) {
            const uint32_t v = music_sample(&m);
            clipped += ((v == 0U) || (v == 255U)) ? 1U : 0U;
            low = (v < low) ? v : low;
            high = (v > high) ? v : high;
            count++;
        }
        CHECK(!m.playing);
        CHECK(clipped == 0U);
        CHECK((high > 200U) && (low < 56U));
        CHECK((count > (15U * MUSIC_RATE_HZ)) && (count < (60U * MUSIC_RATE_HZ)));
    }
    /* afinação: lá 5 (880 Hz) no bipe, contando passagens pelo meio em 0,1 s */
    music_init(&m);
    music_beep(&m);
    uint32_t crossings = 0U;
    uint32_t before = MUSIC_MID;
    for (uint32_t i = 0U; i < (MUSIC_RATE_HZ / 10U); i++) {
        const uint32_t v = music_sample(&m);
        crossings += ((before < MUSIC_MID) && (v >= MUSIC_MID)) ? 1U : 0U;
        before = v;
    }
    CHECK((crossings >= 86U) && (crossings <= 89U));
    music_stop(&m);
    CHECK(music_sample(&m) == MUSIC_MID);
}

static void test_charge_guard(void)
{
    supply_t s;
    supply_init(&s);
    /* a carga só começa depois da primeira medida de temperatura */
    for (uint32_t i = 0U; i < 5U; i++) {
        supply_update(&s, 3900U, 750U, true, true);
        CHECK(s.inhibit && !s.charging);
    }
    supply_update(&s, 3900U, 750U, true, true);
    CHECK(!s.inhibit && s.charging);
    /* USB ligado com a célula já quente ou fria: não carrega nem por um passo */
    static const uint32_t bad[2] = {300U, 1600U};
    for (uint32_t k = 0U; k < 2U; k++) {
        supply_update(&s, 3900U, 0U, false, false);
        for (uint32_t i = 0U; i < 20U; i++) {
            supply_update(&s, 3900U, bad[k], true, true);
            CHECK(s.inhibit);
        }
    }
    /* sem leitura, bloqueia; quando a leitura volta, libera */
    feed(&s, 3900U, 750U, true, true, 20U);
    CHECK(!s.inhibit);
    supply_blind(&s, true);
    CHECK(s.inhibit && !s.charging && !s.full && s.usb);
    supply_update(&s, 3900U, 750U, true, true);
    CHECK(!s.inhibit);
    /* o USB que chega durante a falha ainda espera o termistor assentar */
    supply_blind(&s, false);
    supply_blind(&s, true);
    supply_update(&s, 3900U, 750U, true, true);
    CHECK(s.inhibit);
}

/* ---- comportamento ---- */
static app_input_t input = {.button = false, .music_on = false, .display_ok = true};
static int32_t upright[3] = {-1000, 0, 0};

static void run(uint32_t ms)
{
    for (uint32_t t = 0U; t < ms; t += APP_STEP_MS) {
        app_step(&app, &input, upright, true);
    }
}

static void battery(uint32_t mv, bool usb, bool chg)
{
    feed(&app.supply, mv, 750U, usb, chg, 100U);
}

static void test_app(void)
{
    app_init(&app, 1U);
    battery(3900U, false, false);
    run(1000U);
    CHECK((app.state == APP_SNOW) && (app.brightness == APP_BRIGHT));
    run(APP_DIM_MS);
    CHECK((app.state == APP_SNOW) && (app.brightness == APP_BRIGHT_DIM));
    run(APP_SLEEP_MS - APP_DIM_MS);
    CHECK((app.state == APP_SLEEP) && app.motion_wake);

    /* toque curto alterna a música; o toque que acorda não */
    app_wake(&app, true);
    input.button = true;
    run(200U);
    input.button = false;
    run(APP_STEP_MS);
    CHECK(!app.ask_music);
    input.button = true;
    run(200U);
    input.button = false;
    run(APP_STEP_MS);
    CHECK(app.ask_music);
    input.music_on = true;
    run(2U * APP_SLEEP_MS);
    CHECK(app.state == APP_SNOW); /* não dorme tocando */
    input.button = true;
    run(200U);
    input.button = false;
    run(APP_STEP_MS);
    CHECK(app.ask_stop && !app.ask_music);
    input.music_on = false;

    /* toque longo desliga e não acorda com movimento */
    input.button = true;
    run(APP_LONG_MS);
    CHECK((app.state == APP_SLEEP) && !app.motion_wake);
    input.button = false;

    /* USB: mostra a bateria, volta para a neve e não dorme */
    app_wake(&app, false);
    battery(3900U, true, true);
    run(100U);
    CHECK(app.state == APP_GAUGE);
    run(4000U);
    CHECK(app.state == APP_SNOW);
    run(2U * APP_SLEEP_MS);
    CHECK(app.state == APP_CHARGE);
    /* tirar o USB durante o uso */
    battery(3900U, false, false);
    run(100U);
    CHECK(app.state == APP_GAUGE);
    run(4000U);
    CHECK(app.state == APP_SNOW);

    /* desligada no USB: não acorda com movimento; ligada pelo botão, volta para a neve */
    battery(3900U, true, true);
    run(4000U);
    input.button = true;
    run(APP_LONG_MS);
    input.button = false;
    CHECK((app.state == APP_SLEEP) && !app.motion_wake && app.supply.usb);
    app_wake(&app, true);
    battery(3900U, true, true);
    run(APP_STEP_MS);
    CHECK(app.state == APP_SNOW);
    /* o USB saiu com ela desligada e voltou: mostra a bateria */
    battery(3900U, false, false);
    app_wake(&app, false);
    battery(3900U, true, true);
    run(100U);
    CHECK(app.state == APP_GAUGE);
    battery(3900U, false, false);
    run(4000U);

    /* bateria baixa reduz o brilho; vazia avisa e desliga */
    battery(3500U, false, false);
    run(1000U);
    CHECK((app.state == APP_SNOW) && (app.brightness == (APP_BRIGHT / 2U)));
    battery(3400U, false, false);
    run(100U);
    CHECK(app.state == APP_EMPTY);
    run(4000U);
    CHECK((app.state == APP_SLEEP) && !app.motion_wake);
    /* o botão acorda, mas ela continua vazia e desliga de novo */
    app_wake(&app, true);
    battery(3500U, false, false);
    run(100U);
    CHECK(app.state == APP_EMPTY);

    /* sensor morto: a neve cai para baixo e o botão a levanta */
    app_init(&app, 2U);
    battery(3900U, false, false);
    for (uint32_t k = 0U; k < 200U; k++) {
        app_step(&app, &input, upright, false);
    }
    CHECK(!app.sensor_ok && (app.motion.gy == -1000));
    input.button = true;
    app_step(&app, &input, upright, false);
    app_step(&app, &input, upright, false);
    input.button = false;
    app_step(&app, &input, upright, false);
    CHECK((app.motion.stir == 255U) && app.ask_music);

    /* matriz morta: um bipe a cada 5 s */
    app_init(&app, 3U);
    battery(3900U, false, false);
    input.display_ok = false;
    uint32_t beeps = 0U;
    for (uint32_t t = 0U; t < 20000U; t += APP_STEP_MS) {
        app_step(&app, &input, upright, true);
        beeps += app.ask_beep ? 1U : 0U;
    }
    CHECK(beeps == 4U);
    input.display_ok = true;
    CHECK(conserved(&app.snow));
}

int run_tests(void)
{
    failures = 0;
    tests_run = 0;
    first_failed_line = 0;
    test_shape();
    test_conservation();
    test_piles();
    test_rest();
    test_fall_time();
    test_motion();
    test_view();
    test_supply();
    test_music();
    test_charge_guard();
    test_app();
    return failures;
}
