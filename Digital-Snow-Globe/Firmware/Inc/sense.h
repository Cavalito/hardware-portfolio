/* Conversor A/D: bateria e termistor, corrigidos pela referência interna. */
#ifndef SENSE_H
#define SENSE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t vbat_mv;
    uint32_t ts_mv;
} sense_t;

bool sense_start(void);
bool sense_read(sense_t *out);
void sense_stop(void);

#endif
