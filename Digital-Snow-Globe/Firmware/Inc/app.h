/* Comportamento do globo: o que mostrar, quando tocar e quando dormir. Sem acesso ao hardware. */
#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include "motion.h"
#include "snow.h"
#include "supply.h"
#include "view.h"

#define APP_STEP_MS     20U
#define APP_DIM_MS      30000U  /* parado: reduz o brilho */
#define APP_SLEEP_MS    90000U  /* parado na bateria: dorme */
#define APP_LONG_MS     1500U   /* botão segurado: desliga */
#define APP_BRIGHT      256U
#define APP_BRIGHT_DIM  70U

typedef enum {
    APP_SNOW = 0, /* neve */
    APP_GAUGE,    /* mostra a bateria por alguns segundos */
    APP_CHARGE,   /* parado no USB: bateria enchendo */
    APP_EMPTY,    /* aviso de bateria vazia */
    APP_SLEEP     /* pedir para dormir */
} app_state_t;

typedef struct {
    bool button;     /* apertado */
    bool music_on;   /* ainda tocando */
    bool display_ok; /* a matriz responde */
} app_input_t;

typedef struct {
    app_state_t state;
    snow_t snow;
    motion_t motion;
    supply_t supply;
    image_t image;
    uint32_t brightness;  /* 0 a 256 */
    uint32_t state_ms;
    uint32_t calm_ms;
    uint32_t press_ms;
    uint32_t clock_ms;
    uint32_t song;
    bool sensor_ok;
    bool long_done;
    bool usb_before;
    /* pedidos para o hardware, válidos por um passo */
    bool ask_music;
    bool ask_stop;
    bool ask_beep;
    bool motion_wake; /* ao dormir: acordar com o movimento? */
} app_t;

void app_init(app_t *a, uint32_t seed);
/* Depois de dormir. by_button: acordou pelo botão. */
void app_wake(app_t *a, bool by_button);
/* A cada 20 ms, com a, a leitura do sensor em mg; sensor_ok falso se ele não respondeu. */
void app_step(app_t *a, const app_input_t *in, const int32_t accel[3], bool sensor_ok);

#endif
