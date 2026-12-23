/* Escravo Modbus RTU sobre o estado da aquisição. Sem acesso a hardware. */
#ifndef MODBUS_H
#define MODBUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "daq.h"

#define MODBUS_MAX_FRAME 256U

enum {
    INPUT_FLAGS = 0,
    INPUT_STATES = 1,       /* RTD, termopar, laço 1, laço 2, junta fria */
    INPUT_VALUES = 6,       /* cinco float, na mesma ordem */
    INPUT_RTD_OHMS = 16,
    INPUT_TC_MV = 18,
    INPUT_VIN = 20,         /* 10 mV */
    INPUT_AVDD = 21,        /* mV */
    INPUT_DVDD = 22,        /* mV */
    INPUT_ADC_TEMP = 23,    /* 0,1 °C, com sinal */
    INPUT_SCANS = 24,
    INPUT_ADC_ERRORS = 25,
    INPUT_UPTIME = 26,      /* segundos, 32 bits */
    INPUT_RESULT = 28,
    INPUT_VERSION = 29,
    INPUT_COUNT = 30
};

enum {
    HOLDING_ADDRESS = 0,
    HOLDING_BAUD = 1,
    HOLDING_RTD = 2,
    HOLDING_TC = 3,
    HOLDING_LOOPS = 4,
    HOLDING_AVERAGE = 5,
    HOLDING_CAL_CHANNEL = 6,
    HOLDING_CAL_REFERENCE = 7, /* float */
    HOLDING_COMMAND = 9,
    HOLDING_COUNT = 10
};

uint16_t modbus_crc(const uint8_t *data, size_t length);

/* Trata um quadro completo. Devolve o tamanho da resposta em reply, ou 0 quando
   não há resposta. *valid indica um pedido bem formado para esta placa. */
size_t modbus_handle(daq_t *d, uint8_t address, const uint8_t *request, size_t length,
                     uint8_t reply[MODBUS_MAX_FRAME], bool *valid);

#endif
