/* I2C1 como mestre, 400 kHz, sem interrupção e com tempo limitado em cada espera. */
#ifndef I2C_H
#define I2C_H

#include <stdbool.h>
#include <stdint.h>

void i2c_init(void);
bool i2c_write(uint32_t address, uint8_t reg, const uint8_t *data, uint32_t count);
bool i2c_write_byte(uint32_t address, uint8_t reg, uint8_t value);
bool i2c_read(uint32_t address, uint8_t reg, uint8_t *data, uint32_t count);
/* Solta um escravo preso no meio de um byte e reinicia o periférico. */
void i2c_recover(void);

#endif
