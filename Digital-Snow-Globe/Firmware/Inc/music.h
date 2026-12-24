/* Caixinha de música: duas melodias em domínio público, tocadas por síntese. */
#ifndef MUSIC_H
#define MUSIC_H

#include <stdbool.h>
#include <stdint.h>

#define MUSIC_RATE_HZ 15625UL
#define MUSIC_VOICES  5U
#define MUSIC_SONGS   2U
#define MUSIC_MID     128U /* valor de repouso da saída de 8 bits */

typedef struct {
    uint16_t phase;
    uint16_t step;
    uint16_t level; /* volume da nota, cai sozinho */
} voice_t;

typedef struct {
    voice_t voice[MUSIC_VOICES];
    uint32_t next_voice;
    uint32_t song;
    uint32_t index;   /* nota atual */
    uint32_t samples; /* amostras que faltam para a próxima nota */
    uint32_t tail;    /* amostras de silêncio até parar */
    uint32_t divider;
    bool playing;
} music_t;

void music_init(music_t *m);
void music_start(music_t *m, uint32_t song);
void music_stop(music_t *m);
/* Bipe curto, para avisos quando a matriz não responde. */
void music_beep(music_t *m);
/* Próxima amostra, de 0 a 255. Chamada pela interrupção do PWM. */
uint8_t music_sample(music_t *m);
/* Duração total em quartos de tempo, usada nos testes. */
uint32_t music_length(uint32_t song);

#endif
