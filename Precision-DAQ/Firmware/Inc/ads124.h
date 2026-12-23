/* ADS124S08 na SPI1, atrás do isolador. */
#ifndef ADS124_H
#define ADS124_H

#include <stdbool.h>
#include <stdint.h>

#include "plan.h"

typedef enum { READ_OK, READ_CRC, READ_BUS } read_t;

void ads124_init(void);
/* Pede o reset; o chip aceita comandos depois de 1 ms. */
bool ads124_reset(void);
/* Confere a identificação e limpa o aviso de partida. */
bool ads124_check(void);
/* Grava a configuração, inicia uma conversão e confere os registradores. */
bool ads124_start(const plan_t *plan);
/* O pino de dados avisa o fim da conversão; o DRDY não atravessa o isolador. */
bool ads124_ready(void);
read_t ads124_read(int32_t *code, uint8_t *status);
/* Solta o barramento, antes de cortar a alimentação isolada. */
void ads124_release(void);

#endif
