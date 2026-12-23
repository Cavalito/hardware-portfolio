/* Endereço do nó e alinhamento do encoder na última página da flash. */
#ifndef SETTINGS_H
#define SETTINGS_H

#include "drive.h"

typedef struct {
    uint8_t node;               /* 1 a 63 */
    calibration_t calibration;
} settings_t;

settings_t settings_load(void);
/* O núcleo para por cerca de 25 ms: só com a ponte desligada. */
bool settings_save(const settings_t *s);

#endif
