/* Mensagens CAN do nó. Sem acesso a hardware. */
#ifndef CAN_PROTOCOL_H
#define CAN_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#include "can.h"
#include "node.h"

#define CANP_ID_COMMAND   0x100U /* + endereço; 0x100 vale para todos os nós */
#define CANP_ID_STATE     0x180U
#define CANP_ID_HEARTBEAT 0x700U

#define CANP_STATE_PERIOD_MS     500U
#define CANP_STATE_MIN_GAP_MS    5U
#define CANP_HEARTBEAT_PERIOD_MS 1000U

typedef struct {
    bool started;
    uint32_t state_ms;
    uint32_t heartbeat_ms;
    uint8_t sent_inputs;
    uint8_t sent_outputs;
    uint8_t sent_flags;
} canp_schedule_t;

/* Executa um comando. Devolve true se a mensagem é válida para este nó. */
bool canp_handle(node_t *node, uint8_t address, const can_frame_t *frame);
void canp_build_state(const node_t *node, uint8_t address, can_frame_t *frame);
void canp_build_heartbeat(const node_t *node, uint8_t address, can_frame_t *frame);

/* O estado sai quando algo muda e também de tempos em tempos. */
bool canp_state_due(const canp_schedule_t *schedule, const node_t *node, uint32_t now_ms);
void canp_state_sent(canp_schedule_t *schedule, const node_t *node, uint32_t now_ms);

#endif
