# Verificação do esquemático

Conferências de projeto, feitas no Altium Designer. Nada foi montado nem medido em bancada.

| Conferência | Resultado |
|---|---|
| ERC | 0 erros, 18 avisos, justificados abaixo |
| Hierarquia | 5 folhas filhas, 0 problemas |
| Esquemático contra a placa | componentes, footprints, redes e pinos iguais |

A pinagem de todos os componentes ainda não foi comparada pino a pino com os datasheets. J8 (Qwiic) foi conferido com o desenho da JST. D8 (SM712) e J4 (U.FL) devem ser conferidos antes da fabricação.

## Avisos do ERC

**13 avisos *Nets with possible connection problems*.** Todos envolvem o ESP32-C3 (U3). No símbolo, os GPIOs são do tipo *I/O*, porque a direção só é definida pelo firmware. O Altium avisa quando um pino *I/O* encontra um port ou pino com direção definida.

| Rede | Avisos | Direção no ESP32-C3 |
|---|---|---|
| BOOST_EN | 1 | saída |
| SENS_EN_N | 1 | saída |
| I2C_SCL | 1 | saída |
| LORA_TX | 1 | saída |
| LORA_RX | 2 | entrada |
| RS485_TX | 1 | saída |
| RS485_DE | 1 | saída |
| RS485_RX | 2 | entrada |
| RAIN | 1 | entrada |
| SOIL_AN | 1 | entrada analógica |
| VBAT_SENSE | 1 | entrada analógica |

**5 avisos *Nets with no driving source*.** São redes definidas por resistor ou capacitor, que o ERC não reconhece como fonte.

| Rede | Quem define o nível |
|---|---|
| EN | R11 e C8 |
| FB_BOOST | divisor R23 e R24 |
| LORA_BOOT0 | R17, a GND |
| LORA_RST | C13 e o pull-up interno do módulo |
| TS | R6 |

## Pinos sem ligação

São 38, todos com a marca *No ERC*:

| Pino | Motivo |
|---|---|
| J1-A8 e J1-B8 (SBU) | não usados em USB 2.0 |
| U1-15 (ITERM) | aberto: corrente de término padrão, 10 % da carga |
| U2-4, U5-6 (NC) | sem função |
| U3-4, 7, 9, 10, 15, 17, 24, 25, 28, 29, 32 a 35 (NC) | sem ligação interna |
| U4-3 a 6, 9, 10, 13 a 16, 19, 20, 25 a 27, 29 a 32 | GPIOs livres do RAK3172 |
