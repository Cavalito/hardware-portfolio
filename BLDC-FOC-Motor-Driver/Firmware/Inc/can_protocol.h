/* Mensagens CAN: identificador de 11 bits, byte baixo primeiro. */
#ifndef CAN_PROTOCOL_H
#define CAN_PROTOCOL_H

#include "drive.h"

#define CANP_ID_COMMAND   0x100U /* + nó; sozinho, vale para todos e só desliga */
#define CANP_ID_MOTION    0x180U /* + nó: posição, velocidade e corrente */
#define CANP_ID_STATUS    0x280U /* + nó: estado, falhas, tensão e temperatura */
#define CANP_MOTION_MS    5U
#define CANP_STATUS_MS    50U
#define CANP_NODE_MAX     63U

typedef struct {
    uint16_t id;
    uint8_t length;
    uint8_t data[8];
} can_frame_t;

/* Devolve true se o quadro é um comando válido para este nó. */
bool canp_command(const can_frame_t *frame, uint8_t node, drive_command_t *command);
/* Devolve true se o quadro é o movimento do nó pedido. */
bool canp_motion(const can_frame_t *frame, uint8_t node, int32_t *counts, float *speed);
void canp_build_motion(const drive_t *d, uint8_t node, can_frame_t *frame);
void canp_build_status(const drive_t *d, uint8_t node, can_frame_t *frame);

#endif
