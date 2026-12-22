/* I2C1 mestre, até 400 kHz, com tempo limite em toda espera. */
#ifndef I2C_H
#define I2C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void i2c_init(void);
/* Envia prefix seguido de data (no total, até 255 bytes). */
bool i2c_write(uint8_t address, uint8_t prefix, const uint8_t *data, size_t length);
bool i2c_read_reg(uint8_t address, uint8_t reg, uint8_t *data, size_t length);

#endif
