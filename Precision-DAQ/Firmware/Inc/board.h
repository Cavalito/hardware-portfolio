/* Pinos da placa Precision DAQ (REV A), STM32G031K8T6 em LQFP-32. */
#ifndef BOARD_H
#define BOARD_H

#include "stm32g0xx.h"

#define VIN_SENSE_PORT   GPIOA
#define VIN_SENSE_PIN    0U
#define VIN_SENSE_ADC_CH 0U

/* SPI1 do conversor, do lado da lógica do isolador. */
#define ADC_PORT         GPIOA
#define ADC_CS_PIN       4U
#define ADC_SCK_PIN      5U
#define ADC_MISO_PIN     6U
#define ADC_MOSI_PIN     7U
#define ADC_AF           0U

/* Habilitação da alimentação isolada: dreno aberto, com pull-up externo.
   Em 1 liga; o isolador também puxa para 0 quando detecta falha. */
#define ISO_EN_PORT      GPIOB
#define ISO_EN_PIN       0U

#define RS_TX_PORT       GPIOB
#define RS_TX_PIN        6U
#define RS_TX_AF         0U
#define RS_RX_PORT       GPIOB
#define RS_RX_PIN        7U
#define RS_RX_AF         0U
#define RS_DE_PORT       GPIOB
#define RS_DE_PIN        3U
#define RS_DE_AF         4U

/* LEDs ativos em 0. */
#define LED_PORT         GPIOA
#define LED_COM_PIN      8U
#define LED_FLT_PIN      9U

/* Botão SERVICE: apertado lê 0. */
#define SERVICE_PORT     GPIOB
#define SERVICE_PIN      4U

#endif
