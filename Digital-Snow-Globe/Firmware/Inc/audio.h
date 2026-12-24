/* Saída de som: PWM de 62,5 kHz e 8 bits no TIM1, com uma amostra a cada 4 períodos. */
#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>
#include <stdint.h>

void audio_init(void);
void audio_play(uint32_t song);
void audio_beep(void);
void audio_stop(void);
bool audio_playing(void);
/* Desliga o amplificador e o PWM quando não há mais som. Chamar no laço principal. */
void audio_service(void);

#endif
