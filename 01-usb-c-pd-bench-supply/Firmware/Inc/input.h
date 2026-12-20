/* Encoder pelo TIM3 e botão com filtro de tempo. */
#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int32_t detents; /* passos desde a última leitura; horário = positivo */
    bool press;      /* acabou de ser apertado */
    bool click;      /* solto antes de 1 s */
    bool hold;       /* completou 1 s apertado */
} input_events_t;

void input_init(void);
void input_poll(uint32_t now_ms, input_events_t *events);

#endif
