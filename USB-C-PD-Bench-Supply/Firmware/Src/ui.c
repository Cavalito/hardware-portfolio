#include "ui.h"
#include "board.h"
#include "ssd1306.h"
#include "text.h"

#define REFRESH_MS 200U
#define RETRY_MS   2000U
#define LINE_CHARS 22U

static bool display_ok;
static bool tried;
static uint32_t last_try, last_draw;
static uint32_t next_page = SSD1306_PAGES;

static void draw_hint(const supply_t *s, text_t *t)
{
    if (s->state == SUPPLY_FAULT) {
        text_str(t, "APERTE PARA SEGUIR");
    } else if (s->editing_limit) {
        text_str(t, "GIRE: LIMITE ");
        text_milli(t, (int32_t)s->limit_ma, 1U);
        text_char(t, 'A');
    } else if (s->state == SUPPLY_READY && s->cursor != s->level) {
        text_str(t, "APERTE PARA ");
        text_uint(t, supply_level_mv(s->cursor) / 1000U);
        text_char(t, 'V');
    } else if (s->state == SUPPLY_READY) {
        text_str(t, "APERTE PARA LIGAR");
    } else if (s->out_on) {
        text_str(t, "APERTE PARA DESLIGAR");
    }
}

static void draw(const supply_t *s, const supply_input_t *in)
{
    char line[LINE_CHARS];
    text_t t;
    /* Desligada, a saída não diz nada: mostra o VBUS negociado. */
    uint32_t mv = s->out_on ? in->vout_mv : in->vbus_mv;
    int32_t ma = s->out_on ? in->iout_ma : 0;

    ssd1306_clear();

    text_init(&t, line, sizeof line);
    text_str(&t, s->state == SUPPLY_FAULT ? supply_fault_name(s->fault)
                                          : supply_state_name(s->state));
    ssd1306_text(0, 0, 1, line);

    text_init(&t, line, sizeof line);
    text_uint(&t, supply_level_mv(s->level) / 1000U);
    text_char(&t, 'V');
    ssd1306_text(SSD1306_WIDTH - 6U * (uint32_t)t.length, 0, 1, line);

    text_init(&t, line, sizeof line);
    text_milli(&t, (int32_t)mv, 2U);
    text_char(&t, 'V');
    ssd1306_text(0, 2, 2, line);
    ssd1306_text(98, 2, 1, s->out_on ? "SAIDA" : "VBUS");

    text_init(&t, line, sizeof line);
    text_milli(&t, ma, 3U);
    text_char(&t, 'A');
    ssd1306_text(0, 4, 2, line);

    text_init(&t, line, sizeof line);
    text_milli(&t, ((int32_t)mv * ma) / 1000, 1U);
    text_str(&t, "W  LIM ");
    text_milli(&t, (int32_t)(s->out_on ? s->active_limit_ma : s->limit_ma), 2U);
    text_char(&t, 'A');
    ssd1306_text(0, 6, 1, line);

    text_init(&t, line, sizeof line);
    draw_hint(s, &t);
    ssd1306_text(0, 7, 1, line);
}

static void leds(const supply_t *s, uint32_t now)
{
    bool status = true;

    if (s->state == SUPPLY_FAULT) {
        status = (now / 100U) % 2U == 0U;
    } else if (s->state == SUPPLY_NEGOTIATING) {
        status = (now / 500U) % 2U == 0U;
    }
    board_led_status(status);
    board_led_output(board_output_is_on());
}

void ui_task(const supply_t *s, const supply_input_t *in)
{
    uint32_t now = in->now_ms;

    leds(s, now);

    /* Enquanto a saída sobe, o barramento fica só para o medidor. */
    if (s->state == SUPPLY_ARMING || s->state == SUPPLY_STARTING) {
        return;
    }
    if (!display_ok) {
        if (!tried || now - last_try >= RETRY_MS) {
            tried = true;
            last_try = now;
            display_ok = ssd1306_init();
            next_page = SSD1306_PAGES;
        }
        return;
    }
    if (next_page < SSD1306_PAGES) {
        display_ok = ssd1306_send_page(next_page);
        next_page++;
    } else if (now - last_draw >= REFRESH_MS) {
        last_draw = now;
        draw(s, in);
        next_page = 0;
    }
}
