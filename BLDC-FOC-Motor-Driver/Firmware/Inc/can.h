/* FDCAN1 em modo CAN clássico, 500 kbit/s, identificadores de 11 bits. */
#ifndef CAN_H
#define CAN_H

#include "can_protocol.h"

bool can_init(uint8_t node);
/* Passa a receber também o movimento deste nó; 0 desliga. */
void can_listen(uint8_t node);
bool can_receive(can_frame_t *frame);
/* Devolve false se a fila de transmissão está cheia ou o barramento, fora. */
bool can_send(const can_frame_t *frame);
/* Recupera de bus-off e descarta quadros presos. */
void can_poll(uint32_t now_ms);
bool can_bus_off(void);

#endif
