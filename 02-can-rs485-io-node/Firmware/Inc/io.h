/* Entradas, saídas, LEDs, chave DIP e falha do DRV8803. */
#ifndef IO_H
#define IO_H

#include <stdbool.h>
#include <stdint.h>

/* Primeira chamada do programa: deixa as saídas desligadas. */
void io_init(void);

/* Lê a chave e desliga os pull-ups. Bit em 1 = chave fechada. */
uint8_t io_read_dip(void);

/* Bits 0 a 3 = DI1 a DI4, 1 = entrada energizada. */
uint8_t io_read_inputs(void);

/* Desliga as saídas sem depender de nenhum estado do programa. */
void io_outputs_kill(void);

/* Aplica as saídas, a menos que tenha ocorrido um disparo posterior a seen_trips. */
void io_outputs_apply(bool enable, uint8_t mask, uint32_t seen_trips);

bool io_fault_active(void);
/* Número de vezes que a interrupção de falha desligou as saídas. */
uint32_t io_fault_trips(void);

void io_leds(bool run, bool err, bool com);

#endif
