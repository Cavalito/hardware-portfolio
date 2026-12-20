#include "config.h"

config_t config_from_dip(uint8_t closed)
{
    config_t config;
    config.address = closed & 0x3FU;
    config.fast = (closed & 0x40U) != 0U;
    config.protocol = ((closed & 0x80U) != 0U) ? PROTOCOL_CAN : PROTOCOL_MODBUS;
    config.valid = config.address != 0U;
    return config;
}

uint32_t config_bitrate(const config_t *config)
{
    if (config->protocol == PROTOCOL_CAN) {
        return config->fast ? 500000U : 250000U;
    }
    return config->fast ? 115200U : 19200U;
}
