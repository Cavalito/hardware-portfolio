/* Pinos da placa, relógio, saída e watchdog. */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32g0xx.h"

#define BOARD_CLOCK_HZ 16000000U /* HSI16 direto, sem PLL */

/* Porta A */
#define PIN_VBUS_ADC    0U  /* ADC_IN0, VBUS / 11 */
#define PIN_UART_TX     2U  /* USART2, AF1 */
#define PIN_UART_RX     3U  /* USART2, AF1 */
#define PIN_CC1_ADC     4U  /* ADC_IN4, por 47 k */
#define PIN_ENC_A       6U  /* TIM3_CH1, AF1 */
#define PIN_ENC_B       7U  /* TIM3_CH2, AF1 */
#define PIN_OUT_EN      8U  /* 1 liga a saída */
#define PIN_LED_ST      11U
#define PIN_LED_OUT     12U
#define PIN_PD_PG_N     15U /* 0 = tensão negociada */

/* Porta B */
#define PIN_CC2_ADC     0U  /* ADC_IN8, por 47 k */
#define PIN_ENC_SW      1U  /* 0 = apertado */
#define PIN_PD_CFG1     3U  /* dreno aberto, nunca push-pull */
#define PIN_PD_CFG2     4U
#define PIN_PD_CFG3     5U
#define PIN_I2C_SCL     6U  /* I2C1, AF6 */
#define PIN_I2C_SDA     7U  /* I2C1, AF6 */

/* Porta C */
#define PIN_INA_ALERT_N 6U  /* 0 = sobrecorrente */

#define PIN_HIGH(pin)   (1UL << (pin))
#define PIN_LOW(pin)    (1UL << ((pin) + 16U))

typedef enum { GPIO_IN = 0, GPIO_OUT = 1, GPIO_AF = 2, GPIO_ANALOG = 3 } gpio_mode_t;

void board_init(void);
void gpio_mode(GPIO_TypeDef *port, uint32_t pin, gpio_mode_t mode);
void gpio_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af);

uint32_t board_millis(void);
void board_delay_us(uint32_t us);

void board_watchdog_start(void);
void board_watchdog_feed(void);
/* Causa do último reset, para o console. */
const char *board_reset_cause(void);

/* Liga a saída. Recusa se houver alerta de sobrecorrente pendente. */
bool board_output_on(void);
void board_output_off(void);
bool board_output_is_on(void);

/* Trava de alerta: a interrupção arma, e só o rearme do INA226 limpa. */
bool board_alert_latched(void);
bool board_alert_clear(void); /* falso se o pino ainda estiver em 0 */

void board_led_status(bool on);
void board_led_output(bool on);

/* Desliga a saída, volta ao pedido de 5 V e reinicia o MCU. */
void board_panic(void) __attribute__((noreturn));

#endif
