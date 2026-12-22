/* CampoNode v3 - mapa de pinos (Esbocos/02_Mapa_GPIO.md e esquematico) */
#pragma once
#include "driver/gpio.h"

#define PIN_VBAT_ADC   GPIO_NUM_0  /* ADC1_CH0, divisor 470k/470k -> VBAT/2 */
#define PIN_SOIL_ADC   GPIO_NUM_1  /* ADC1_CH1, sensor capacitivo (J6) */
#define PIN_RAIN       GPIO_NUM_2  /* pluviometro, pull-up 10k externo, ativo em 0. Strapping! */
#define PIN_BOOST_EN   GPIO_NUM_3  /* 1 = liga o boost 12 V (Q3 -> Q2) */
#define PIN_RS485_RX   GPIO_NUM_4  /* SP3485 RO */
#define PIN_RS485_TX   GPIO_NUM_5  /* SP3485 DI */
#define PIN_RS485_DE   GPIO_NUM_6  /* SP3485 DE + /RE */
#define PIN_I2C_SCL    GPIO_NUM_7  /* SHT40 + Qwiic, pull-up 4k7 */
#define PIN_I2C_SDA    GPIO_NUM_8  /* strapping (precisa de 1 no boot: pull-up garante) */
#define PIN_LED_BTN    GPIO_NUM_9  /* BOOT (SW2 para GND) + LED azul para +3V3: LED acende em 0 */
#define PIN_SENS_EN_N  GPIO_NUM_10 /* 0 = liga 3V3_SENS (Q1 P-MOS), pull-up externo */
#define PIN_LORA_TX    GPIO_NUM_21 /* TXD0 -> RX do RAK3172 */
#define PIN_LORA_RX    GPIO_NUM_20 /* RXD0 <- TX do RAK3172 */

#define VBAT_DIVIDER_NUM 2 /* 470k/470k */
#define VBAT_DIVIDER_DEN 1

#define SHT40_ADDR 0x44
