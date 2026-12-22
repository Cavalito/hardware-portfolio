#pragma once
#include <stdbool.h>
#include <stdint.h>

void hw_init(void);

/* alimentacao dos sensores */
void hw_sens_power(bool on);  /* 3V3_SENS: SP3485, sensor de solo */
void hw_boost_power(bool on); /* +12 V para a sonda RS-485 */
void hw_rs485_hiz(void);      /* IO4/5/6 em alta impedancia (antes de desligar 3V3_SENS) */
void hw_prepare_sleep(void);  /* tudo desligado e pinos seguros para o deep-sleep */

/* LED azul (compartilha o IO9 com o botao BOOT) */
void hw_led(bool on);
void hw_led_blink(int times, int on_ms, int off_ms);
bool hw_button_pressed(void); /* le o BOOT soltando o LED por um instante */

/* ADC calibrado, media de n amostras, em mV no pino */
int hw_adc_mv(int channel, int samples);
uint16_t hw_vbat_mv(void);
uint16_t hw_soil_mv(void);

bool hw_rain_level(void); /* true = bascula fechada (pino em 0) */
