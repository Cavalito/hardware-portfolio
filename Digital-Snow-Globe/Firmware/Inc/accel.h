/* Acelerômetro LIS2DH12. */
#ifndef ACCEL_H
#define ACCEL_H

#include <stdbool.h>
#include <stdint.h>

/* Medida contínua: 100 Hz, 10 bits, +-4 g. Falso se o sensor não responder. */
bool accel_start(void);
bool accel_read(int32_t mg[3]);
/* Baixo consumo a 25 Hz; o pino INT1 sobe quando algum eixo muda mais que 0,35 g. */
bool accel_sleep(bool wake_by_motion);

#endif
