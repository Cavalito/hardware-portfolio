/* Testes das conversões, do texto e da máquina de estados. */
#include <stdio.h>
#include "cc_filter.h"
#include "convert.h"
#include "supply.h"
#include "text.h"

static int checks, failures;

#define CHECK(condition)                                   \
    do {                                                   \
        checks++;                                          \
        if (!(condition)) {                                \
            failures++;                                    \
            printf("falhou: linha %d\n", __LINE__);        \
        }                                                  \
    } while (0)

static supply_t s;
static supply_input_t in;

/* Avança 1 ms por passo, com as medidas atuais. */
static void run(uint32_t ms)
{
    while (ms-- > 0U) {
        in.now_ms++;
        supply_step(&s, &in);
        in.press = in.click = in.hold = false;
        in.detents = 0;
    }
}

static void press_and_release(void)
{
    in.press = true;
    run(50);
    in.click = true;
    run(1);
}

static void start_ready(void)
{
    in = (supply_input_t){ .now_ms = 1000, .vbus_mv = 5000, .vbus_valid = true,
                           .meter_ok = true, .cc_limit_ma = 3000 };
    supply_init(&s, in.now_ms);
    run(250);
}

static void start_level(supply_level_t level)
{
    start_ready();
    supply_select(&s, level, in.now_ms);
    in.vbus_mv = supply_level_mv(level);
    run(250);
}

static void start_on(supply_level_t level)
{
    start_level(level);
    supply_request_on(&s, in.now_ms);
    run(1);
    in.arm = ARM_OK;
    run(1);
    in.vout_mv = supply_level_mv(level);
    run(150);
    in.arm = ARM_PENDING;
}

static bool faulted(supply_fault_t fault)
{
    return s.state == SUPPLY_FAULT && s.fault == fault && !s.out_on;
}

static bool same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void test_convert(void)
{
    CHECK(convert_vdda_mv(1500, 1650) == 3300);
    CHECK(convert_vdda_mv(0, 1650) == 0);
    CHECK(convert_vbus_mv(4095, 3300) == 36300);
    CHECK(convert_vbus_mv(2256, 3300) >= 19980 && convert_vbus_mv(2256, 3300) <= 20020);
    CHECK(convert_ina_current_ma(12000) == 3000);
    CHECK(convert_ina_current_ma(0xFFFC) == -1);
    CHECK(convert_ina_bus_mv(16000) == 20000);
    CHECK(convert_ina_limit(3300) == 13200); /* 33 mV no shunt */
    CHECK(convert_ina_limit(100000) == 0x7FFF);
    CHECK(convert_cc_limit_ma(0) == 500);
    CHECK(convert_cc_limit_ma(400) == 500);
    CHECK(convert_cc_limit_ma(900) == 1500);
    CHECK(convert_cc_limit_ma(1700) == 3000);
}

static void test_text(void)
{
    char b[12];
    text_t t;

    text_init(&t, b, sizeof b);
    text_milli(&t, 12345, 2);
    CHECK(same(b, "12.35"));
    text_init(&t, b, sizeof b);
    text_milli(&t, -50, 3);
    CHECK(same(b, "-0.050"));
    text_init(&t, b, sizeof b);
    text_milli(&t, -4, 2);
    CHECK(same(b, "0.00"));
    text_init(&t, b, sizeof b);
    text_milli(&t, 19999, 1);
    CHECK(same(b, "20.0"));
    text_init(&t, b, 4);
    text_uint(&t, 123456);
    CHECK(same(b, "123"));
}

static void test_negotiation(void)
{
    start_ready();
    CHECK(s.state == SUPPLY_READY && !s.out_on);

    CHECK(supply_select(&s, LEVEL_20V, in.now_ms));
    CHECK(s.limit_ma == 2250);
    CHECK(!supply_request_on(&s, in.now_ms));
    run(2000);
    CHECK(s.state == SUPPLY_NEGOTIATING && !s.out_on);
    run(1100);
    CHECK(faulted(FAULT_NEGOTIATION) && s.level == LEVEL_5V);

    start_level(LEVEL_20V);
    CHECK(s.state == SUPPLY_READY);
    in.vbus_mv = 5000;
    run(50);
    CHECK(s.state == SUPPLY_READY);
    run(60);
    CHECK(faulted(FAULT_VBUS));

    /* Nenhuma tensão pode ser aceita como outra. */
    for (int a = 0; a < LEVEL_COUNT; a++) {
        for (int b = 0; b < LEVEL_COUNT; b++) {
            start_ready();
            supply_select(&s, (supply_level_t)a, in.now_ms);
            in.vbus_mv = supply_level_mv((supply_level_t)b);
            run(300);
            CHECK((s.state == SUPPLY_READY) == (a == b));
        }
    }
}

static void test_turn_on(void)
{
    start_level(LEVEL_9V);
    CHECK(supply_request_on(&s, in.now_ms));
    run(1);
    CHECK(s.state == SUPPLY_ARMING && !s.out_on);
    CHECK(supply_trip_ma(&s) == 1837);
    in.arm = ARM_OK;
    run(1);
    CHECK(s.state == SUPPLY_STARTING && s.out_on);
    in.vout_mv = 9000;
    run(120);
    CHECK(s.state == SUPPLY_ON);
    CHECK(!supply_select(&s, LEVEL_5V, in.now_ms));
    CHECK(!supply_set_limit(&s, 1000));

    start_level(LEVEL_9V);
    supply_request_on(&s, in.now_ms);
    in.arm = ARM_FAILED;
    run(1);
    CHECK(faulted(FAULT_METER));

    start_level(LEVEL_9V);
    supply_request_on(&s, in.now_ms);
    run(250); /* o medidor nunca responde */
    CHECK(faulted(FAULT_METER));

    start_level(LEVEL_5V);
    in.vout_mv = 12000; /* fonte externa na saída */
    supply_request_on(&s, in.now_ms);
    in.arm = ARM_OK;
    run(1);
    CHECK(faulted(FAULT_BACKFEED));

    start_ready();
    in.cc_limit_ma = 500;
    supply_request_on(&s, in.now_ms);
    run(1);
    CHECK(supply_trip_ma(&s) == 550);

    start_ready();
    CHECK(supply_set_limit(&s, 3000));
    supply_request_on(&s, in.now_ms);
    run(1);
    CHECK(supply_trip_ma(&s) == 3300);
    CHECK(!supply_set_limit(&s, 3100));
}

static void test_protection(void)
{
    start_on(LEVEL_12V);
    CHECK(s.state == SUPPLY_ON);
    in.alert = true;
    run(1);
    CHECK(faulted(FAULT_OVERCURRENT) && s.level == LEVEL_12V);

    start_on(LEVEL_12V);
    in.iout_ma = 1600;
    run(400);
    CHECK(s.state == SUPPLY_ON);
    run(150);
    CHECK(faulted(FAULT_OVERCURRENT));

    start_on(LEVEL_12V);
    in.vout_mv = 9000;
    run(30);
    in.vout_mv = 12000;
    run(5);
    CHECK(s.state == SUPPLY_ON); /* queda curta não derruba */
    in.vout_mv = 9500;
    run(30);
    in.vout_mv = 10000; /* entre 80 % e 85 %: continua contando */
    run(30);
    CHECK(faulted(FAULT_UNDERVOLTAGE));

    start_on(LEVEL_12V);
    in.vout_mv = 13500;
    run(30);
    CHECK(faulted(FAULT_OVERVOLTAGE) && s.level == LEVEL_5V);

    start_on(LEVEL_12V);
    in.meter_ok = false;
    run(1);
    CHECK(faulted(FAULT_METER));

    start_on(LEVEL_12V);
    in.iout_ma = -500;
    run(60);
    CHECK(faulted(FAULT_BACKFEED));

    /* Saída em curto leve: nunca sobe, e a subtensão derruba. */
    start_level(LEVEL_5V);
    supply_request_on(&s, in.now_ms);
    in.arm = ARM_OK;
    in.vout_mv = 500;
    run(90);
    CHECK(s.state == SUPPLY_STARTING);
    run(80);
    CHECK(faulted(FAULT_UNDERVOLTAGE));
}

static void test_panel(void)
{
    start_ready();
    in.detents = 2;
    run(1);
    CHECK(s.cursor == LEVEL_12V && s.level == LEVEL_5V);
    in.detents = 10;
    run(1);
    CHECK(s.cursor == LEVEL_20V);
    in.detents = -1;
    run(1);
    press_and_release();
    CHECK(s.state == SUPPLY_NEGOTIATING && s.level == LEVEL_15V);
    in.vbus_mv = 15000;
    run(250);
    press_and_release();
    CHECK(s.state == SUPPLY_ARMING);

    start_on(LEVEL_15V);
    in.detents = -3;
    run(1);
    CHECK(s.cursor == LEVEL_15V && s.state == SUPPLY_ON);
    in.press = true;
    run(1);
    CHECK(s.state == SUPPLY_READY && !s.out_on); /* desliga no aperto */
    run(50);
    in.click = true;
    run(1);
    CHECK(s.state == SUPPLY_READY); /* soltar não religa */
    press_and_release();
    CHECK(s.state == SUPPLY_ARMING);

    start_level(LEVEL_15V);
    in.hold = true;
    run(1);
    CHECK(s.editing_limit);
    CHECK(!supply_request_on(&s, in.now_ms));
    in.detents = 2;
    run(1);
    CHECK(s.limit_ma == 2000 && s.cursor == LEVEL_15V);
    in.detents = 99;
    run(1);
    CHECK(s.limit_ma == 3000);
    press_and_release();
    CHECK(!s.editing_limit && s.state == SUPPLY_READY);

    start_on(LEVEL_15V);
    in.alert = true;
    run(1);
    in.alert = false;
    press_and_release();
    CHECK(s.state == SUPPLY_NEGOTIATING && !s.out_on);

    /* O contador de milissegundos dá a volta a cada 49 dias. */
    start_ready();
    in.now_ms = 0xFFFFFF00U;
    supply_init(&s, in.now_ms);
    run(300);
    CHECK(s.state == SUPPLY_READY);
}

/* Lê o CC a cada 10 ms, como a placa, com a saída em 5 V na mesma base de tempo. */
static void run_cc(cc_filter_t *f, uint32_t cc_mv, uint32_t ms)
{
    for (; ms >= 10U; ms -= 10U) {
        in.cc_limit_ma = cc_filter_update(f, cc_mv, in.now_ms);
        run(10);
    }
}

static void test_cc_filter(void)
{
    cc_filter_t f;

    start_ready();
    cc_filter_init(&f, in.now_ms);
    CHECK(f.limit_ma == 500);
    run_cc(&f, 1680, 400);
    CHECK(in.cc_limit_ma == 500);
    run_cc(&f, 1680, 200);
    CHECK(in.cc_limit_ma == 3000);

    supply_request_on(&s, in.now_ms);
    run(1);
    in.arm = ARM_OK;
    run(1);
    in.vout_mv = 5000;
    in.iout_ma = 2500;
    run(200);
    CHECK(s.state == SUPPLY_ON && s.active_limit_ma == 3000);

    /* Anúncio de 1,5 A por 400 ms, durante a troca de mensagens: não conta. */
    run_cc(&f, 920, 400);
    run_cc(&f, 1680, 1000);
    CHECK(in.cc_limit_ma == 3000 && s.state == SUPPLY_ON);

    /* Leituras isoladas no meio de um quadro PD. */
    for (int i = 0; i < 100; i++) {
        run_cc(&f, 50, 10);
        run_cc(&f, 1680, 90);
    }
    CHECK(in.cc_limit_ma == 3000 && s.state == SUPPLY_ON);

    /* Redução verdadeira: o limite cai e a sobrecarga desliga a saída. */
    run_cc(&f, 920, 600);
    CHECK(in.cc_limit_ma == 1500 && s.state == SUPPLY_ON);
    run_cc(&f, 920, 600);
    CHECK(faulted(FAULT_OVERCURRENT));

    /* Volta do contador de milissegundos. */
    cc_filter_init(&f, 0xFFFFFF00U);
    (void)cc_filter_update(&f, 1680, 0xFFFFFF00U);
    CHECK(cc_filter_update(&f, 1680, 0x000000F0U) == 500);
    CHECK(cc_filter_update(&f, 1680, 0x000000F4U) == 3000);
}

int main(void)
{
    test_convert();
    test_cc_filter();
    test_text();
    test_negotiation();
    test_turn_on();
    test_protection();
    test_panel();
    printf("%d verificacoes, %d falhas\n", checks, failures);
    return failures != 0;
}
