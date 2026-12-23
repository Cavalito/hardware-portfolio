/* Estados, malhas e proteções do acionamento: sem acesso a hardware. */
#ifndef DRIVE_H
#define DRIVE_H

#include <stdbool.h>
#include <stdint.h>

#include "foc.h"
#include "limits.h"

typedef enum {
    DRIVE_STARTUP = 0, /* o driver de gate ainda não foi configurado */
    DRIVE_READY = 1,   /* ponte desligada, esperando comando */
    DRIVE_ALIGN = 2,   /* mede a posição dos polos em relação ao encoder */
    DRIVE_RUN = 3,
    DRIVE_FAULT = 4
} drive_state_t;

typedef enum {
    MODE_NONE = 0,
    MODE_TORQUE = 1,   /* corrente q, em mA */
    MODE_SPEED = 2,    /* velocidade, em 0,1 rpm */
    MODE_POSITION = 3, /* posição, 16384 por volta */
    MODE_FOLLOW = 4    /* segue a posição de outro nó */
} drive_mode_t;

enum {
    FAULT_DRIVER = 1U << 0,      /* nFAULT do DRV8323 */
    FAULT_OVERCURRENT = 1U << 1,
    FAULT_UNDERVOLTAGE = 1U << 2,
    FAULT_OVERVOLTAGE = 1U << 3,
    FAULT_ENCODER = 1U << 4,
    FAULT_COMMAND = 1U << 5,     /* sem comando no prazo */
    FAULT_TEMPERATURE = 1U << 6,
    FAULT_DRIVER_SETUP = 1U << 7, /* registradores do DRV8323 não conferem */
    FAULT_STALL = 1U << 8,
    FAULT_CURRENT_SENSE = 1U << 9,
    FAULT_FOLLOW = 1U << 10,     /* o nó seguido parou de falar */
    FAULT_ALIGN = 1U << 11,
    FAULT_CLOCK = 1U << 12
};

typedef struct {
    bool valid;
    int8_t direction;       /* 1 ou -1: sentido do encoder em relação às fases */
    float offset;           /* ângulo elétrico com o encoder em zero */
} calibration_t;

typedef struct {
    bool enable;
    bool clear;
    uint8_t mode;
    uint8_t follow;         /* nó seguido */
    float current_limit;    /* A */
    int32_t setpoint;
} drive_command_t;

typedef struct {
    /* medidas */
    abc_t current;
    float vbus;
    float celsius;
    dq_t idq;
    tracker_t rotor;
    uint32_t encoder_misses;
    /* estado */
    volatile drive_state_t state;
    volatile uint32_t faults;
    uint32_t last_faults;
    bool armed;             /* já houve comando com enable = 0 desde o último bloqueio */
    drive_command_t command;
    uint32_t command_ms;
    calibration_t calibration;
    bool calibration_new;   /* pede para gravar na flash */
    /* referências e malhas */
    float speed_ref;
    float iq_ref;
    float id_ref;
    float limit_forward, limit_reverse;
    pi_ctrl_t pi_d, pi_q, pi_speed;
    uint32_t divider;
    float align_time;
    int32_t align_start;
    float vd, vq;
    float input_current;    /* A, estimada */
    float input_limit;      /* A de fase */
    current_budget_t budget;
    brake_t brake;
    uint32_t stall_ms;
    /* nó seguido */
    int32_t follow_counts, follow_base, own_base;
    float follow_speed;
    uint32_t follow_ms;
    uint32_t follow_age_ms;
    bool follow_seen, follow_locked;
    /* saídas */
    abc_t duty;
    bool bridge_on;
    bool brake_on;
} drive_t;

void drive_init(drive_t *d, const calibration_t *calibration);
void drive_setup_done(drive_t *d, bool ok);
void drive_fault(drive_t *d, uint32_t faults);
/* A cada leitura dos ADCs, 30 kHz. */
void drive_sample(drive_t *d, abc_t current, float vbus);
/* Malha de corrente, 15 kHz. counts: ângulo do encoder, já atrasado de um período. */
bool drive_rotor_valid(const drive_t *d);
void drive_control(drive_t *d, bool encoder_ok, uint16_t counts);
/* A cada 1 ms. */
void drive_slow(drive_t *d, uint32_t now_ms, float celsius);
void drive_set_command(drive_t *d, const drive_command_t *command, uint32_t now_ms);
void drive_follow_update(drive_t *d, int32_t counts, float speed, uint32_t now_ms);

#endif
