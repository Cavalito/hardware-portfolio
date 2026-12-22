/* Corrente anunciada no pino CC, sem as variações da comunicação PD.
 * Sem acesso a hardware. */
#ifndef CC_FILTER_H
#define CC_FILTER_H

#include <stdint.h>

/* O PD 3.0 troca o anúncio do CC por instantes para ordenar as mensagens. */
#define CC_STABLE_MS 500U

typedef struct {
    uint32_t limit_ma;     /* valor em uso */
    uint32_t candidate_ma; /* último valor lido */
    uint32_t since_ms;     /* desde quando ele não muda */
} cc_filter_t;

/* Começa no menor anúncio, 0,5 A. */
void cc_filter_init(cc_filter_t *f, uint32_t now_ms);
/* Recebe uma leitura e devolve o limite: só muda após CC_STABLE_MS sem variação. */
uint32_t cc_filter_update(cc_filter_t *f, uint32_t cc_mv, uint32_t now_ms);

#endif
