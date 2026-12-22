/* Significado da chave DIP. Sem acesso a hardware. */
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { PROTOCOL_MODBUS, PROTOCOL_CAN } protocol_t;

typedef struct {
    uint8_t address;     /* 1 a 63; 0 é inválido */
    protocol_t protocol; /* posição 8: aberta = Modbus, fechada = CAN */
    bool fast;           /* posição 7: fechada = taxa alta */
    bool valid;
} config_t;

/* closed: bit em 1 = chave fechada; bit 0 = posição 1. */
config_t config_from_dip(uint8_t closed);
uint32_t config_bitrate(const config_t *config);

#endif
