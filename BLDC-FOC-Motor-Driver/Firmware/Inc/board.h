/* Pinos da placa. Funções alternativas: tabela 13 do datasheet DS12589. */
#ifndef BOARD_H
#define BOARD_H

#define SYSTEM_CLOCK_HZ 170000000UL
#define HSE_HZ          16000000UL

/* Medidas: IA e IB em ADC1/ADC2, IC e VBUS em ADC1 */
#define IA_PIN          0U /* PA0, ADC1_IN1, COMP3_INP */
#define IB_PIN          1U /* PA1, ADC2_IN2, COMP1_INP */
#define VBUS_PIN        2U /* PA2, ADC1_IN3 */
#define IC_PIN          3U /* PA3, ADC1_IN4, COMP2_INP */
#define TEMP_PIN        0U /* PB0, ADC1_IN15 */

/* Encoder: SPI1 */
#define ENC_CS_PORT     GPIOA
#define ENC_CS_PIN      4U
#define ENC_SCK_PIN     5U
#define ENC_MISO_PIN    6U
#define ENC_MOSI_PIN    7U
#define ENC_AF          5U
#define EXT_CS_PORT     GPIOB
#define EXT_CS_PIN      1U

/* DRV8323: SPI3, habilitação, calibração e falha */
#define DRV_CS_PORT     GPIOA
#define DRV_CS_PIN      15U
#define DRV_SCK_PIN     3U
#define DRV_MISO_PIN    4U
#define DRV_MOSI_PIN    5U
#define DRV_AF          6U
#define DRV_EN_PORT     GPIOB
#define DRV_EN_PIN      2U
#define DRV_CAL_PORT    GPIOC
#define DRV_CAL_PIN     13U
#define DRV_FAULT_PORT  GPIOB
#define DRV_FAULT_PIN   12U /* TIM1_BKIN */
#define DRV_FAULT_AF    6U

/* PWM: TIM1 */
#define PWM_AF          6U
#define PWM_CH3N_AF     4U /* só PB15 difere */

/* Freio: 1 liga o resistor */
#define BRAKE_PORT      GPIOB
#define BRAKE_PIN       9U

/* LEDs acendem em nível baixo: PC14 e PC15 só absorvem corrente */
#define LED_PORT        GPIOC
#define LED_RUN_PIN     14U
#define LED_FLT_PIN     15U

/* CAN: FDCAN1 */
#define CAN_PORT        GPIOA
#define CAN_RX_PIN      11U
#define CAN_TX_PIN      12U
#define CAN_AF          9U
#define CAN_STB_PORT    GPIOB
#define CAN_STB_PIN     7U /* 1 = espera */

/* Console: USART3 */
#define CONSOLE_PORT    GPIOB
#define CONSOLE_TX_PIN  10U
#define CONSOLE_RX_PIN  11U
#define CONSOLE_AF      7U

/* Leitura de VREFINT gravada na fábrica com VDDA = 3,0 V a 30 graus C */
#define VREFINT_CAL     (*(const volatile uint16_t *)0x1FFF75AAUL)

/* Escalas para VDDA = 3,3 V; limits_supply() dá a correção */
#define CURRENT_SCALE   (3.3f / 4096.0f / 0.05f)  /* A por contagem: 5 mohm, 10 V/V */
#define VBUS_SCALE      (3.3f / 4096.0f * (106.8f / 6.8f))

#endif
