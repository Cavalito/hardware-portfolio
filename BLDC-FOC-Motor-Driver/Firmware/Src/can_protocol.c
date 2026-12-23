#include "can_protocol.h"

#define RPM_PER_RAD_S 9.5492966f

static void put16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static uint32_t get16(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, v);
    put16(p + 2, v >> 16);
}

static int16_t to_i16(float v)
{
    return (int16_t)foc_clamp(v, -32767.0f, 32767.0f);
}

bool canp_command(const can_frame_t *frame, uint8_t node, drive_command_t *command)
{
    const bool everyone = frame->id == CANP_ID_COMMAND;
    if ((!everyone && (frame->id != (CANP_ID_COMMAND + node))) || (frame->length != 8U)) {
        return false;
    }
    const uint8_t flags = frame->data[0];
    const bool enable = (flags & 1U) != 0U;
    if ((frame->data[1] > (uint8_t)MODE_FOLLOW) || (flags > 3U) || (everyone && enable)) {
        return false;
    }
    *command = (drive_command_t){
        .enable = enable,
        .clear = (flags & 2U) != 0U,
        .mode = frame->data[1],
        .current_limit = (float)get16(&frame->data[2]) * 0.01f,
        .setpoint = (int32_t)(get16(&frame->data[4]) | (get16(&frame->data[6]) << 16)),
    };
    if (command->mode == (uint8_t)MODE_FOLLOW) {
        if ((command->setpoint < 1) || (command->setpoint > (int32_t)CANP_NODE_MAX) ||
            (command->setpoint == (int32_t)node)) {
            return false;
        }
        command->follow = (uint8_t)command->setpoint;
    }
    return true;
}

bool canp_motion(const can_frame_t *frame, uint8_t node, int32_t *counts, float *speed)
{
    if ((node == 0U) || (frame->id != (CANP_ID_MOTION + node)) || (frame->length != 8U)) {
        return false;
    }
    *counts = (int32_t)(get16(&frame->data[0]) | (get16(&frame->data[2]) << 16));
    *speed = (float)(int16_t)get16(&frame->data[4]) * (1.0f / RPM_PER_RAD_S);
    return true;
}

void canp_build_motion(const drive_t *d, uint8_t node, can_frame_t *frame)
{
    frame->id = (uint16_t)(CANP_ID_MOTION + node);
    frame->length = 8U;
    put32(&frame->data[0], (uint32_t)tracker_counts(&d->rotor));
    put16(&frame->data[4], (uint16_t)to_i16(d->rotor.speed * RPM_PER_RAD_S));
    put16(&frame->data[6], (uint16_t)to_i16(d->bridge_on ? (d->idq.q * 100.0f) : 0.0f));
}

void canp_build_status(const drive_t *d, uint8_t node, can_frame_t *frame)
{
    frame->id = (uint16_t)(CANP_ID_STATUS + node);
    frame->length = 8U;
    frame->data[0] = (uint8_t)((uint32_t)d->state | (d->brake_on ? 0x10U : 0U) | (d->brake.blocked ? 0x20U : 0U) |
                               (d->calibration.valid ? 0x40U : 0U) | (d->budget.peak_used ? 0x80U : 0U));
    frame->data[1] = d->command.mode;
    put16(&frame->data[2], d->faults);
    put16(&frame->data[4], (uint32_t)(d->vbus * 100.0f));
    frame->data[6] = (uint8_t)(int8_t)foc_clamp(d->celsius, -100.0f, 127.0f);
    frame->data[7] = (uint8_t)(int8_t)foc_clamp(d->input_current * 10.0f, -127.0f, 127.0f);
}
