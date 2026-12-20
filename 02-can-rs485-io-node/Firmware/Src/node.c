#include "node.h"

#include <string.h>

void node_init(node_t *node)
{
    (void)memset(node, 0, sizeof(*node));
    node->timeout_ms = NODE_TIMEOUT_MS;
}

void node_filter_inputs(node_t *node, uint8_t raw)
{
    for (uint32_t i = 0U; i < NODE_CHANNELS; i++) {
        const uint32_t bit = 1UL << i;
        if (((raw ^ node->inputs) & bit) == 0U) {
            node->input_count[i] = 0U;
            continue;
        }
        node->input_count[i]++;
        if (node->input_count[i] >= NODE_INPUT_FILTER_MS) {
            node->input_count[i] = 0U;
            node->inputs = (uint8_t)(node->inputs ^ bit);
        }
    }
}

void node_set_vin(node_t *node, bool valid, uint32_t vin_mv)
{
    if (!valid) {
        node->vin_valid = false;
        node->vin_mv = 0U;
        node->vin_ok = false;
        return;
    }
    if (!node->vin_valid) {
        node->vin_mv = vin_mv;
        node->vin_valid = true;
    } else {
        node->vin_mv = (node->vin_mv * 3U + vin_mv + 2U) / 4U;
    }
    if (node->vin_mv < NODE_VIN_OFF_MV) {
        node->vin_ok = false;
    } else if (node->vin_mv >= NODE_VIN_ON_MV) {
        node->vin_ok = true;
    }
}

void node_set_flag(node_t *node, uint8_t flag, bool on)
{
    node->fixed_flags = (uint8_t)(on ? (node->fixed_flags | flag) : (node->fixed_flags & ~flag));
}

void node_message_received(node_t *node, uint32_t now_ms)
{
    node->alive = true;
    node->last_valid_ms = now_ms;
}

bool node_command(node_t *node, uint8_t mask, uint8_t value)
{
    const uint8_t next =
        (uint8_t)(((node->command & ~mask) | (value & mask)) & NODE_CHANNEL_MASK);
    if (next == 0U) {
        node->command = 0U;
        if (!node->fault_active) {
            node->fault_latched = false;
        }
        return true;
    }
    if (node->fault_latched || !node->vin_ok) {
        return false;
    }
    node->command = next;
    return true;
}

void node_update(node_t *node, uint32_t now_ms, bool fault_active, uint32_t trips)
{
    /* Com a entrada baixa, o próprio driver se desliga: não conta como falha. */
    const bool tripped = (trips != node->trips_seen) || fault_active;
    node->trips_seen = trips;
    node->fault_active = fault_active;
    if (tripped && node->vin_ok && !node->fault_latched) {
        node->fault_latched = true;
        if (node->fault_count < UINT16_MAX) {
            node->fault_count++;
        }
    }

    if (node->alive && ((now_ms - node->last_valid_ms) >= node->timeout_ms)) {
        node->alive = false;
    }

    node->enabled = node->alive && node->vin_ok && !node->fault_latched;
    if (!node->enabled) {
        /* Depois de um bloqueio, nada religa sem um comando novo. */
        node->command = 0U;
    }
    node->outputs = node->command;
}

uint8_t node_flags(const node_t *node)
{
    uint32_t flags = node->fixed_flags;
    if (node->fault_latched) {
        flags |= NODE_FLAG_FAULT;
    }
    if (!node->vin_ok) {
        flags |= NODE_FLAG_UNDERVOLTAGE;
    }
    if (!node->alive) {
        flags |= NODE_FLAG_TIMEOUT;
    }
    return (uint8_t)flags;
}
