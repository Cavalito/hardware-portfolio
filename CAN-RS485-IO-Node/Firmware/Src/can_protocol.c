#include "can_protocol.h"

#include <string.h>

bool canp_handle(node_t *node, uint8_t address, const can_frame_t *frame)
{
    if ((frame->id != CANP_ID_COMMAND) && (frame->id != CANP_ID_COMMAND + address)) {
        return false;
    }
    const uint8_t value = frame->data[0];
    const uint8_t mask = frame->data[1];
    if ((frame->length != 2U) || (((uint32_t)value | mask) > NODE_CHANNEL_MASK)) {
        return false;
    }
    /* Máscara 0 só renova o tempo limite. */
    if (mask != 0U) {
        (void)node_command(node, mask, value);
    }
    return true;
}

void canp_build_state(const node_t *node, uint8_t address, can_frame_t *frame)
{
    const uint32_t vin = node->vin_mv / 10U;
    (void)memset(frame, 0, sizeof(*frame));
    frame->id = (uint16_t)(CANP_ID_STATE + address);
    frame->length = 6U;
    frame->data[0] = node->inputs;
    frame->data[1] = node->outputs;
    frame->data[2] = node_flags(node);
    frame->data[3] = (uint8_t)node->fault_count;
    frame->data[4] = (uint8_t)vin;
    frame->data[5] = (uint8_t)(vin >> 8);
}

void canp_build_heartbeat(const node_t *node, uint8_t address, can_frame_t *frame)
{
    (void)memset(frame, 0, sizeof(*frame));
    frame->id = (uint16_t)(CANP_ID_HEARTBEAT + address);
    frame->length = 8U;
    frame->data[0] = node->enabled ? 1U : 0U;
    frame->data[1] = node_flags(node);
    frame->data[2] = (uint8_t)(NODE_VERSION >> 8);
    frame->data[3] = (uint8_t)(NODE_VERSION & 0xFFU);
    for (uint32_t i = 0U; i < 4U; i++) {
        frame->data[4U + i] = (uint8_t)(node->uptime_s >> (8U * i));
    }
}

bool canp_state_due(const canp_schedule_t *schedule, const node_t *node, uint32_t now_ms)
{
    if (!schedule->started) {
        return true;
    }
    const uint32_t elapsed = now_ms - schedule->state_ms;
    if (elapsed >= CANP_STATE_PERIOD_MS) {
        return true;
    }
    const bool changed = (schedule->sent_inputs != node->inputs) ||
                         (schedule->sent_outputs != node->outputs) ||
                         (schedule->sent_flags != node_flags(node));
    return changed && (elapsed >= CANP_STATE_MIN_GAP_MS);
}

void canp_state_sent(canp_schedule_t *schedule, const node_t *node, uint32_t now_ms)
{
    schedule->started = true;
    schedule->state_ms = now_ms;
    schedule->sent_inputs = node->inputs;
    schedule->sent_outputs = node->outputs;
    schedule->sent_flags = node_flags(node);
}
