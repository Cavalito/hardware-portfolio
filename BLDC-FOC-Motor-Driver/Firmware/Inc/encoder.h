/* Encoder magnético AS5047P pela SPI1, sem espera: uma troca por período de PWM. */
#ifndef ENCODER_H
#define ENCODER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t counts;     /* 14 bits, ângulo do período anterior */
    bool angle_ok;
    bool magnet_ok;
    uint16_t diagnostic; /* registrador DIAAGC */
} encoder_t;

void encoder_init(void);
/* Começo da interrupção: encerra o quadro anterior e guarda a resposta. */
void encoder_finish(encoder_t *e, bool control_tick);
/* Depois, no mesmo período: envia o próximo comando. */
void encoder_begin(bool control_tick);

/* Separado para teste: confere a paridade par e a marca de erro. */
bool encoder_frame_ok(uint16_t frame);

#endif
