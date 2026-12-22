#pragma once
#include <stdbool.h>
#include <stdint.h>

/* SHT40 no I2C (alimentado em +3V3 permanente) */
bool sht40_read(int16_t *t_c100, uint16_t *rh_c100);
/* lista enderecos presentes no I2C (Qwiic); devolve quantos achou */
int i2c_scan(uint8_t *found, int max);

/* sonda Modbus RTU no SP3485 (3V3_SENS e 12 V ja ligados) */
bool modbus_read(uint32_t baud, uint8_t addr, uint16_t start, uint8_t count, uint16_t *regs);
