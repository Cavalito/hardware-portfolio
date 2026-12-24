/* Pinos da placa Snow Globe (REV A), STM32G031K8T6 em LQFP-32. */
#ifndef BOARD_H
#define BOARD_H

#include "stm32g0xx.h"

/* Porta A */
#define ACC_INT_PIN    0U /* interrupção do acelerômetro, ativa em 1 */
#define BUTTON_PIN     1U /* apertado lê 0; pull-up externo */
#define PGOOD_PIN      2U /* 0 com USB válido; pull-up externo */
#define CHG_PIN        3U /* 0 carregando; pull-up externo */
#define VBAT_ADC_CH    4U /* PA4: bateria / 2 */
#define TS_ADC_CH      5U /* PA5: termistor da célula */
#define USB_EN1_PIN    6U /* 1: limite de 500 mA no USB; 0: 100 mA */
#define CHG_DIS_PIN    7U /* 1: bloqueia a carga */
#define AUDIO_PIN      8U /* TIM1_CH1 */
#define AUDIO_AF       2U

/* Porta B */
#define LED_SDB_PIN    0U /* 1: driver da matriz ligado */
#define AMP_EN_PIN     1U /* 1: amplificador ligado */
#define I2C_SCL_PIN    6U
#define I2C_SDA_PIN    7U
#define I2C_AF         6U

#define ADDR_MATRIX    0x50U /* IS31FL3733, ADDR1 e ADDR2 em GND */
#define ADDR_ACCEL     0x19U /* LIS2DH12, SA0 em 1 */

#endif
