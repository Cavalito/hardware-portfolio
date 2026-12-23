/* Driver de gate DRV8323RS pela SPI3. */
#ifndef DRV8323_H
#define DRV8323_H

#include <stdbool.h>
#include <stdint.h>

void drv_init(void);
/* Reinicia o driver, grava e relê a configuração. Leva 4 ms, com a ponte desligada. */
bool drv_setup(void);
void drv_calibrate(bool on);             /* curto-circuita as entradas dos amplificadores */
/* Registradores de falha: 0x00 na parte alta, 0x01 na baixa. */
uint32_t drv_read_faults(void);

#endif
