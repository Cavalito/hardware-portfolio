# Verificação do esquemático

Conferências de projeto, feitas no Altium Designer 25.8.1. Nada foi simulado nem medido em bancada.

| Verificação | Resultado |
|---|---|
| ERC | 0 erros, 17 avisos, justificados abaixo |
| Portas e entradas de folha | 0 ocorrências |
| Pinos contra os datasheets | 106 pinos de 16 peças, nenhuma divergência |

## Avisos do ERC

| Aviso | Qtd. | Justificativa |
|---|---|---|
| "contains IO Pin and Input/Output Port" | 15 | O pino é bidirecional no símbolo (GPIO do STM32 ou SCL do OLED) e a porta indica o sentido real do sinal. Mantido porque a seta ajuda a leitura. |
| "has no driving source" em NetR4_1 e NetR7_1 | 2 | CFG2 e CFG3 do CH224K são acionados pelo MCU através de R4 e R7. O ERC não enxerga a fonte atrás de um resistor. |

Nenhum aviso foi silenciado. As marcas de "No ERC" estão só em pinos sem uso: 9 GPIOs, dados e SBU do USB-C, pinos 6, 7 e 8 do SWD e o pino NC do BAT54.

## Pinos conferidos

| Peça | Pino | Nome no datasheet | Nome no símbolo | Rede no Altium |
|---|---|---|---|---|
| U1 | 0 | GND | GND | GND |
| U1 | 1 | VDD | VDD | VDD_PD |
| U1 | 2 | CFG2 | CFG2 | NetR4_1 |
| U1 | 3 | CFG3 | CFG3 | NetR7_1 |
| U1 | 4 | DP | DP | NetU1_4 |
| U1 | 5 | DM | DM | NetU1_4 |
| U1 | 6 | CC2 | CC2 | NetD2_2 |
| U1 | 7 | CC1 | CC1 | NetD2_1 |
| U1 | 8 | VBUS | VBUS | NetR2_1 |
| U1 | 9 | CFG1 | CFG1 | PD_CFG1 |
| U1 | 10 | PG | PG | PD_PG_N |
| U2 | 1 | FB | FB | +3V3 |
| U2 | 2 | EN | EN | VBUS |
| U2 | 3 | VIN | VIN | VBUS |
| U2 | 4 | GND | GND | GND |
| U2 | 5 | SW | SW | NetC5_2 |
| U2 | 6 | BST | BST | NetC5_1 |
| U3 | 1 | PB9 | PB9 | NetU3_1 |
| U3 | 2 | PC14 | PC14 | NetU3_2 |
| U3 | 3 | PC15 | PC15 | NetU3_3 |
| U3 | 4 | VDD | VDD/VDDA | +3V3 |
| U3 | 5 | VSS | VSS/VSSA | GND |
| U3 | 6 | NRST | PF2-NRST | NRST |
| U3 | 7 | PA0 | PA0 | VBUS_ADC |
| U3 | 8 | PA1 | PA1 | NetU3_8 |
| U3 | 9 | PA2 | PA2 | UART_TX |
| U3 | 10 | PA3 | PA3 | UART_RX |
| U3 | 11 | PA4 | PA4 | CC1_ADC |
| U3 | 12 | PA5 | PA5 | NetU3_12 |
| U3 | 13 | PA6 | PA6 | ENC_A |
| U3 | 14 | PA7 | PA7 | ENC_B |
| U3 | 15 | PB0 | PB0 | CC2_ADC |
| U3 | 16 | PB1 | PB1 | ENC_SW |
| U3 | 17 | PB2 | PB2 | NetU3_17 |
| U3 | 18 | PA8 | PA8 | OUT_EN |
| U3 | 19 | PA9 | PA9 | NetU3_19 |
| U3 | 20 | PC6 | PC6 | INA_ALERT_N |
| U3 | 21 | PA10 | PA10 | NetU3_21 |
| U3 | 22 | PA11 | PA11 | LED_ST |
| U3 | 23 | PA12 | PA12 | LED_OUT |
| U3 | 24 | PA13 | PA13-SWDIO | SWDIO |
| U3 | 25 | PA14 | PA14-BOOT0 | SWCLK |
| U3 | 26 | PA15 | PA15 | PD_PG_N |
| U3 | 27 | PB3 | PB3 | PD_CFG1 |
| U3 | 28 | PB4 | PB4 | PD_CFG2 |
| U3 | 29 | PB5 | PB5 | PD_CFG3 |
| U3 | 30 | PB6 | PB6 | I2C_SCL |
| U3 | 31 | PB7 | PB7 | I2C_SDA |
| U3 | 32 | PB8 | PB8 | NetU3_32 |
| U4 | 1 | A1 | A1 | GND |
| U4 | 2 | A0 | A0 | GND |
| U4 | 3 | ALERT | ALERT | INA_ALERT_N |
| U4 | 4 | SDA | SDA | I2C_SDA |
| U4 | 5 | SCL | SCL | I2C_SCL |
| U4 | 6 | VS | VS | +3V3 |
| U4 | 7 | GND | GND | GND |
| U4 | 8 | VBUS | VBUS | VOUT |
| U4 | 9 | IN- | IN- | NetC13_1 |
| U4 | 10 | IN+ | IN+ | NetC13_2 |
| D2 | 1 | IO1 | IO1 | NetD2_1 |
| D2 | 2 | IO2 | IO2 | NetD2_2 |
| D2 | 3 | GND | GND | GND |
| Q1 | 1 | S | S | NetD4_1 |
| Q1 | 2 | S | S | NetD4_1 |
| Q1 | 3 | S | S | NetD4_1 |
| Q1 | 4 | G | G | NetD4_2 |
| Q1 | 5 | D | D | NetQ1_5 |
| Q1 | 6 | D | D | NetQ1_5 |
| Q1 | 7 | D | D | NetQ1_5 |
| Q1 | 8 | D | D | NetQ1_5 |
| Q2 | 1 | S | S | NetD4_1 |
| Q2 | 2 | S | S | NetD4_1 |
| Q2 | 3 | S | S | NetD4_1 |
| Q2 | 4 | G | G | NetD4_2 |
| Q2 | 5 | D | D | VOUT |
| Q2 | 6 | D | D | VOUT |
| Q2 | 7 | D | D | VOUT |
| Q2 | 8 | D | D | VOUT |
| Q3 | 1 | G | G | NetD5_1 |
| Q3 | 2 | S | S | GND |
| Q3 | 3 | D | D | NetQ3_3 |
| D5 | 1 | A | A | NetD5_1 |
| D5 | 2 | NC | NC | NetD5_2 |
| D5 | 3 | K | K | INA_ALERT_N |
| D1 | 1 | K | K | VBUS |
| D1 | 2 | A | A | GND |
| D4 | 1 | K | K | NetD4_1 |
| D4 | 2 | A | A | NetD4_2 |
| D6 | 1 | K | K | VOUT |
| D6 | 2 | A | A | GND |
| RS1 | 1 | I+ | I+ | VBUS |
| RS1 | 2 | S+ | S+ | NetR18_2 |
| RS1 | 3 | S- | S- | NetR19_2 |
| RS1 | 4 | I- | I- | NetQ1_5 |
| SW3 | A | A | A | NetR25_1 |
| SW3 | B | B | B | NetR26_1 |
| SW3 | C | C | C | GND |
| SW3 | 1 | SW1 | SW1 | NetR27_1 |
| SW3 | 2 | SW2 | SW2 | GND |
| SW3 | MP | MP | MP | GND |
| J5 | 1 | GND | GND | GND |
| J5 | 2 | VCC | VCC | +3V3 |
| J5 | 3 | SCL | SCL | I2C_SCL |
| J5 | 4 | SDA | SDA | I2C_SDA |
| J4 | 1 | + | + | VOUT |
| J4 | 2 | - | - | GND |

J1 (USB-C): VBUS em A4/B9 e B4/A9, GND em A1/B12 e B1/A12, CC1 em A5 e CC2 em B5. SW1 e SW2: o desenho da Omron mostra 1-2 unidos e 3-4 unidos.
