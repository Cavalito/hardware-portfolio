/* FDCAN1 em modo CAN clássico, com identificadores de 11 bits. */
#ifndef CAN_H
#define CAN_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t id;
    uint8_t length;
    uint8_t data[8];
} can_frame_t;

/* Aceita só os dois identificadores dados. fast = 500 kbit/s; senão, 250. */
bool can_init(bool fast, uint16_t accept_id1, uint16_t accept_id2);
bool can_receive(can_frame_t *frame);
/* Devolve false se a fila de transmissão está cheia ou o barramento, fora. */
bool can_send(const can_frame_t *frame);
/* Recupera de bus-off e descarta quadros presos. */
void can_poll(uint32_t now_ms);
bool can_bus_off(void);

#endif
