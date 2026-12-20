/* Escravo Modbus RTU sobre o estado do nó. Sem acesso a hardware. */
#ifndef MODBUS_H
#define MODBUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "node.h"

#define MODBUS_MAX_FRAME 256U

uint16_t modbus_crc(const uint8_t *data, size_t length);

/* Trata um quadro completo. Devolve o tamanho da resposta em reply, ou 0 quando
   não há resposta. *valid indica um pedido bem formado para este nó. */
size_t modbus_handle(node_t *node, uint8_t address, const uint8_t *request, size_t length,
                     uint8_t reply[MODBUS_MAX_FRAME], bool *valid);

#endif
