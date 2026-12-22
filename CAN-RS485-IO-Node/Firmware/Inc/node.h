/* Estado do nó e regras das saídas. Sem acesso a hardware. */
#ifndef NODE_H
#define NODE_H

#include <stdbool.h>
#include <stdint.h>

#define NODE_CHANNELS        4U
#define NODE_CHANNEL_MASK    0x0FU
#define NODE_VERSION         0x0100U /* 1.0 */

#define NODE_INPUT_FILTER_MS 5U
/* O DRV8803 só é garantido a partir de 8,2 V. */
#define NODE_VIN_OFF_MV      8400U
#define NODE_VIN_ON_MV       8800U
#define NODE_TIMEOUT_MIN_MS  100U
#define NODE_TIMEOUT_MAX_MS  60000U
#define NODE_TIMEOUT_MS      2000U

enum {
    NODE_FLAG_FAULT = 0x01U,        /* falha do DRV8803 memorizada */
    NODE_FLAG_UNDERVOLTAGE = 0x02U, /* entrada baixa ou medida inválida */
    NODE_FLAG_TIMEOUT = 0x04U,      /* sem comando válido no prazo */
    NODE_FLAG_CONFIG = 0x08U,       /* endereço 0 na chave DIP */
    NODE_FLAG_CLOCK = 0x10U,        /* cristal não partiu */
    NODE_FLAG_BUS_OFF = 0x20U,      /* CAN em bus-off */
    NODE_FLAG_WATCHDOG = 0x40U      /* a última partida veio do watchdog */
};

typedef struct {
    /* entradas */
    uint8_t inputs;
    uint8_t input_count[NODE_CHANNELS];
    /* saídas */
    uint8_t command;
    uint8_t outputs; /* o que está de fato ligado */
    bool enabled;
    /* condições */
    bool fault_latched;
    bool fault_active;
    uint16_t fault_count;
    uint32_t trips_seen;
    uint32_t vin_mv;
    bool vin_valid;
    bool vin_ok;
    bool alive;
    uint32_t last_valid_ms;
    uint16_t timeout_ms;
    uint8_t fixed_flags; /* CONFIG, CLOCK, BUS_OFF e WATCHDOG */
    uint32_t uptime_s;
} node_t;

void node_init(node_t *node);
/* Chamar a cada 1 ms. */
void node_filter_inputs(node_t *node, uint8_t raw);
void node_set_vin(node_t *node, bool valid, uint32_t vin_mv);
void node_set_flag(node_t *node, uint8_t flag, bool on);

/* Registra uma mensagem válida do mestre. */
void node_message_received(node_t *node, uint32_t now_ms);

/* Muda os canais de mask para value. Devolve false se houver bloqueio.
   Um comando que deixa tudo desligado é sempre aceito e rearma a falha. */
bool node_command(node_t *node, uint8_t mask, uint8_t value);

/* Aplica as regras e atualiza enabled e outputs. */
void node_update(node_t *node, uint32_t now_ms, bool fault_active, uint32_t trips);

uint8_t node_flags(const node_t *node);

#endif
