/* Pinos da placa NoIO V2 (REV B), STM32G0B1CBT6 em LQFP-48. */
#ifndef BOARD_H
#define BOARD_H

#include "stm32g0xx.h"

#define VIN_SENSE_PORT   GPIOA
#define VIN_SENSE_PIN    0U
#define VIN_SENSE_ADC_CH 0U

#define RS485_PORT       GPIOA
#define RS485_DE_PIN     1U
#define RS485_TX_PIN     2U
#define RS485_RX_PIN     3U
#define RS485_AF         1U

#define LED_PORT         GPIOA
#define LED_RUN_PIN      4U
#define LED_ERR_PIN      5U
#define LED_COM_PIN      6U

#define DBG_PORT         GPIOA
#define DBG_TX_PIN       9U
#define DBG_RX_PIN       10U
#define DBG_AF           1U

/* Saídas: ativas em 1. A habilitação é ativa em 0. */
#define DO1_PORT         GPIOC
#define DO1_PIN          6U
#define DO2_PORT         GPIOC
#define DO2_PIN          7U
#define DO3_PORT         GPIOB
#define DO3_PIN          0U
#define DO4_PORT         GPIOB
#define DO4_PIN          1U
#define DO_EN_N_PORT     GPIOB
#define DO_EN_N_PIN      14U
#define DO_FAULT_N_PORT  GPIOB
#define DO_FAULT_N_PIN   2U

/* Entradas DI1 a DI4 em PB10 a PB13, ativas em 0. */
#define DI_PORT          GPIOB
#define DI_FIRST_PIN     10U

#define CAN_PORT         GPIOB
#define CAN_RX_PIN       8U
#define CAN_TX_PIN       9U
#define CAN_AF           3U
#define CAN_STB_PORT     GPIOC
#define CAN_STB_PIN      13U

/* Chave DIP: PA15, PB3 a PB7, PD1 e PD3. Fechada lê 0. */
#define DIP1_PORT        GPIOA
#define DIP1_PIN         15U
#define DIP2_6_PORT      GPIOB
#define DIP2_PIN         3U
#define DIP7_8_PORT      GPIOD
#define DIP7_PIN         1U
#define DIP8_PIN         3U

#endif
