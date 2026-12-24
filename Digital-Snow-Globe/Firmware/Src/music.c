#include "music.h"

/* Notas por altura MIDI, duração em quartos de tempo (4 = uma semínima).
   As duas melodias estão em domínio público e foram transcritas nota a nota:
     Noite Feliz (Stille Nacht), melodia de Franz Xaver Gruber, 1818;
     Jingle Bells, de James Lord Pierpont, 1857, só o refrão na forma tradicional.
   O acompanhamento é próprio: uma nota grave no começo de cada compasso. */
typedef struct {
    uint8_t pitch;  /* 0 = pausa */
    uint8_t length;
    uint8_t bass;   /* 0 = sem baixo */
} note_t;

enum {
    C3 = 48, D3 = 50, E3 = 52, F3 = 53, G3 = 55, A3 = 57, B3 = 59,
    C5 = 72, D5 = 74, E5 = 76, F5 = 77, G5 = 79, A5 = 81, B5 = 83,
    C6 = 84, D6 = 86, E6 = 88, F6 = 89
};

/* 3/4, em dó maior */
static const note_t silent_night[] = {
    {G5, 6, C3}, {A5, 2, 0}, {G5, 4, 0}, {E5, 12, G3},
    {G5, 6, C3}, {A5, 2, 0}, {G5, 4, 0}, {E5, 12, G3},
    {D6, 8, G3}, {D6, 4, 0}, {B5, 12, D3},
    {C6, 8, C3}, {C6, 4, 0}, {G5, 12, E3},
    {A5, 8, F3}, {A5, 4, 0}, {C6, 6, F3}, {B5, 2, 0}, {A5, 4, 0},
    {G5, 6, C3}, {A5, 2, 0}, {G5, 4, 0}, {E5, 12, G3},
    {A5, 8, F3}, {A5, 4, 0}, {C6, 6, F3}, {B5, 2, 0}, {A5, 4, 0},
    {G5, 6, C3}, {A5, 2, 0}, {G5, 4, 0}, {E5, 12, G3},
    {D6, 8, G3}, {D6, 4, 0}, {F6, 6, G3}, {D6, 2, 0}, {B5, 4, 0},
    {C6, 12, C3}, {E6, 12, C3},
    {C6, 6, C3}, {G5, 2, 0}, {E5, 4, 0}, {G5, 6, G3}, {F5, 2, 0}, {D5, 4, 0},
    {C5, 20, C3}, {0, 4, 0}};

/* 4/4, em dó maior */
static const note_t jingle_bells[] = {
    {E5, 4, C3}, {E5, 4, 0}, {E5, 8, G3}, {E5, 4, C3}, {E5, 4, 0}, {E5, 8, G3},
    {E5, 4, C3}, {G5, 4, 0}, {C5, 6, G3}, {D5, 2, 0}, {E5, 16, C3},
    {F5, 4, F3}, {F5, 4, 0}, {F5, 6, A3}, {F5, 2, 0}, {F5, 4, C3}, {E5, 4, 0}, {E5, 4, G3}, {E5, 2, 0}, {E5, 2, 0},
    {E5, 4, D3}, {D5, 4, 0}, {D5, 4, A3}, {E5, 4, 0}, {D5, 8, G3}, {G5, 8, B3},
    {E5, 4, C3}, {E5, 4, 0}, {E5, 8, G3}, {E5, 4, C3}, {E5, 4, 0}, {E5, 8, G3},
    {E5, 4, C3}, {G5, 4, 0}, {C5, 6, G3}, {D5, 2, 0}, {E5, 16, C3},
    {F5, 4, F3}, {F5, 4, 0}, {F5, 6, A3}, {F5, 2, 0}, {F5, 4, C3}, {E5, 4, 0}, {E5, 4, G3}, {E5, 2, 0}, {E5, 2, 0},
    {G5, 4, G3}, {G5, 4, 0}, {F5, 4, B3}, {D5, 4, 0}, {C5, 12, C3}, {0, 4, 0}};

static const struct {
    const note_t *notes;
    uint32_t count;
    uint32_t unit; /* amostras por quarto de tempo */
} songs[MUSIC_SONGS] = {
    {silent_night, sizeof silent_night / sizeof silent_night[0], (MUSIC_RATE_HZ * 60UL) / (92UL * 4UL)},
    {jingle_bells, sizeof jingle_bells / sizeof jingle_bells[0], (MUSIC_RATE_HZ * 60UL) / (176UL * 4UL)}};

/* Passo de fase das 12 notas a partir de dó 6 (1046,5 Hz): f x 65536 / 15625 */
static const uint16_t top_octave[12] = {4389, 4650, 4927, 5220, 5530, 5859, 6207, 6577, 6968, 7382, 7821, 8286};

/* Um período do timbre: fundamental com um pouco do 3º e do 4º harmônicos */
static const int8_t wave[64] = {
    0, 20, 39, 55, 68, 77, 82, 83, 81, 77, 72, 67, 62, 60, 59, 61,
    65, 69, 75, 80, 84, 86, 87, 85, 81, 75, 67, 57, 47, 35, 24, 12,
    0, -12, -24, -35, -47, -57, -67, -75, -81, -85, -87, -86, -84, -80, -75, -69,
    -65, -61, -59, -60, -62, -67, -72, -77, -81, -83, -82, -77, -68, -55, -39, -20};

#define MELODY_LEVEL 18000U
#define BASS_LEVEL   9000U
#define DECAY_EVERY  32U /* amostras entre reduções do volume */

static uint16_t pitch_step(uint32_t pitch)
{
    const uint32_t octave = pitch / 12U; /* 7 = oitava de dó 6 */
    const uint32_t base = top_octave[pitch % 12U];
    return (uint16_t)((octave >= 7U) ? (base << (octave - 7U)) : (base >> (7U - octave)));
}

static void strike(music_t *m, uint32_t pitch, uint32_t level)
{
    voice_t *v = &m->voice[m->next_voice];
    m->next_voice = (m->next_voice + 1U) % MUSIC_VOICES;
    v->phase = 0U;
    v->step = pitch_step(pitch);
    v->level = (uint16_t)level;
}

void music_init(music_t *m)
{
    *m = (music_t){.song = 0U};
}

void music_start(music_t *m, uint32_t song)
{
    m->song = song % MUSIC_SONGS;
    m->index = 0U;
    m->samples = 1U;
    m->tail = 0U;
    m->playing = true;
}

void music_stop(music_t *m)
{
    m->playing = false;
    m->tail = 0U;
    for (uint32_t i = 0U; i < MUSIC_VOICES; i++) {
        m->voice[i].level = 0U;
    }
}

void music_beep(music_t *m)
{
    if (!m->playing) {
        strike(m, (uint32_t)A5, MELODY_LEVEL);
        m->index = songs[m->song].count;
        m->samples = 0U;
        m->tail = MUSIC_RATE_HZ / 2UL;
        m->playing = true;
    }
}

static void sequence(music_t *m)
{
    if (m->tail != 0U) {
        m->tail--;
        if (m->tail == 0U) {
            music_stop(m);
        }
        return;
    }
    m->samples--;
    if (m->samples != 0U) {
        return;
    }
    if (m->index >= songs[m->song].count) {
        m->tail = MUSIC_RATE_HZ; /* deixa a última nota soar */
        return;
    }
    const note_t *n = &songs[m->song].notes[m->index];
    if (n->pitch != 0U) {
        strike(m, n->pitch, MELODY_LEVEL);
    }
    if (n->bass != 0U) {
        strike(m, n->bass, BASS_LEVEL);
    }
    m->samples = n->length * songs[m->song].unit;
    m->index++;
}

uint8_t music_sample(music_t *m)
{
    if (!m->playing) {
        return (uint8_t)MUSIC_MID;
    }
    sequence(m);
    m->divider = (m->divider + 1U) % DECAY_EVERY;
    int32_t sum = 0;
    for (uint32_t i = 0U; i < MUSIC_VOICES; i++) {
        voice_t *v = &m->voice[i];
        if (v->level != 0U) {
            v->phase = (uint16_t)(v->phase + v->step);
            sum += (int32_t)wave[v->phase >> 10] * (int32_t)v->level;
            if (m->divider == 0U) {
                v->level = (uint16_t)(v->level - (v->level >> 8) - ((v->level < 256U) ? 1U : 0U));
            }
        }
    }
    sum = (sum >> 15) + (int32_t)MUSIC_MID;
    if (sum < 0) {
        sum = 0;
    }
    return (sum > 255) ? 255U : (uint8_t)sum;
}

uint32_t music_length(uint32_t song)
{
    uint32_t total = 0U;
    for (uint32_t i = 0U; i < songs[song % MUSIC_SONGS].count; i++) {
        total += songs[song % MUSIC_SONGS].notes[i].length;
    }
    return total;
}
