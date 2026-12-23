/* Limites da placa e parâmetros do motor. Troque os do motor pelo seu. */
#ifndef PARAMS_H
#define PARAMS_H

/* Tempos */
#define PWM_HZ              30000.0f
#define TICK_S              (1.0f / PWM_HZ)       /* leitura dos ADCs e do encoder */
#define CONTROL_S           (2.0f * TICK_S)       /* malha de corrente, 15 kHz */
#define SPEED_DIVIDER       15U                   /* malha de velocidade, 1 kHz */
#define SPEED_S             (CONTROL_S * (float)SPEED_DIVIDER)

/* Limites da placa */
#define CURRENT_CONT_A      10.0f   /* pico por fase, contínuo */
#define CURRENT_PEAK_A      20.0f   /* pico por fase, até 2 s */
#define CURRENT_PEAK_S      2.0f
#define CURRENT_TRIP_A      25.0f   /* desliga por software */
#define CURRENT_COMP_A      26.0f   /* desliga por comparador: corrente saindo da placa */
#define CURRENT_SUM_A       4.0f    /* soma das três fases: deveria ser zero */
#define INPUT_CURRENT_A     8.0f
#define INPUT_GAIN          0.3f    /* A de fase por A de entrada, a cada 1 ms */
#define DUTY_MAX            0.92f   /* deixa 1,3 us para medir a corrente */

#define VBUS_MIN_V          9.0f
#define VBUS_START_V        10.0f
#define VBUS_START_MAX_V    29.2f   /* 28 V lidos com todos os erros somados dão 29,1 V */
#define VBUS_TRIP_V         34.0f
#define BRAKE_ON_V          29.7f
#define BRAKE_OFF_V         29.2f
#define REGEN_START_V       30.0f   /* começa a reduzir a corrente de frenagem */
#define REGEN_STOP_V        31.0f   /* abaixo do limiar nominal do comparador, 31,7 V */
#define BRAKE_OHM           10.0f
#define BRAKE_WATT          25.0f
#define BRAKE_JOULE         75.0f   /* cerca de 1 s com o resistor ligado sem parar */

#define TEMP_DERATE_C       80.0f
#define TEMP_TRIP_C         100.0f
#define TEMP_OPEN_C         -50.0f  /* abaixo disso o NTC está solto */
#define NTC_BETA            3610.0f

#define COMMAND_TIMEOUT_MS  200U
#define FOLLOW_TIMEOUT_MS   50U
#define FOLLOW_DELAY_MS     1.0f    /* da medida no outro nó até o uso aqui, em média */
#define STALL_MS            1500U
#define STALL_SPEED         3.0f    /* rad/s */

/* Motor de exemplo: 24 V, 4 pares de polos, valores por fase */
#define MOTOR_POLE_PAIRS    4U
#define MOTOR_R             0.20f   /* ohm */
#define MOTOR_L             0.00025f /* H */
#define MOTOR_FLUX          0.0076f /* Wb, pico */
#define MOTOR_MAX_SPEED     420.0f  /* rad/s mecânicos, cerca de 4000 rpm */

/* Malha de corrente: banda de 600 Hz, com o polo do motor cancelado */
#define CURRENT_BW          (2.0f * 3.14159265f * 600.0f)
#define CURRENT_KP          (MOTOR_L * CURRENT_BW)
#define CURRENT_KI          (MOTOR_R * CURRENT_BW)

/* Malhas mecânicas, para inércia total de cerca de 6e-5 kg m2 */
#define PLL_BW              500.0f
#define SPEED_KP            0.08f   /* A por rad/s */
#define SPEED_KI            1.2f
#define SPEED_ACCEL         2000.0f /* rad/s2 */
#define POSITION_KP         15.0f
#define FOLLOW_KP           25.0f

/* Alinhamento do encoder */
#define ALIGN_CURRENT_A     5.0f
#define ALIGN_RAMP_S        0.25f
#define ALIGN_HOLD_S        0.25f
#define ALIGN_TURN_S        0.60f

#endif
