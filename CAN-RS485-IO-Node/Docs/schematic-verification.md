# Verificação do esquemático

Conferências de projeto, feitas no Altium Designer. Nada foi montado nem medido em bancada.

| Conferência | Resultado |
|---|---|
| ERC | 0 erros, 19 avisos, justificados abaixo |
| Hierarquia | 5 folhas filhas, 0 problemas |
| Pinos comparados com os datasheets | 209 pinos, 0 divergências |

## Avisos do ERC

Os 19 avisos são do tipo *Nets with possible connection problems* e todos envolvem o microcontrolador (U2). No símbolo, os pinos de GPIO são do tipo *I/O*, porque a direção só é definida pelo firmware. A matriz padrão do Altium avisa quando um pino *I/O* encontra um port ou pino com direção definida. A matriz foi mantida como veio, sem silenciar avisos.

| Rede | Pino de U2 | Encontra | Direção esperada no MCU |
|---|---|---|---|
| CAN_RX | 47 | port de entrada | entrada |
| CAN_RX | 47 | U3-4 (RXD, saída) | entrada; U3 é a única saída da rede |
| CAN_TX | 48 | port de saída | saída |
| CAN_STB | 1 | port de saída | saída |
| RS485_RX | 14 | port de entrada | entrada |
| RS485_RX | 14 | U4-1 (R, saída) | entrada; U4 é a única saída da rede |
| RS485_TX | 13 | port de saída | saída |
| RS485_DE | 12 | port de saída | saída |
| VIN_SENSE | 11 | port de entrada | entrada analógica |
| DI1_N | 22 | port de entrada | entrada |
| DI2_N | 23 | port de entrada | entrada |
| DI3_N | 24 | port de entrada | entrada |
| DI4_N | 25 | port de entrada | entrada |
| DO1 | 30 | port de saída | saída |
| DO2 | 31 | port de saída | saída |
| DO3 | 19 | port de saída | saída |
| DO4 | 20 | port de saída | saída |
| DO_EN_N | 26 | port de saída | saída |
| DO_FAULT_N | 21 | port de entrada | entrada |

Consequência para o firmware: CAN_RX (pino 47) e RS485_RX (pino 14) nunca devem ser configurados como saída.

## Pinos sem ligação

São 14, todos com a marca *No ERC*:

| Pino | Motivo |
|---|---|
| U1-2 (PGOOD) | indicação não usada |
| U2-2, 3, 18, 27, 28, 33, 34, 38, 40 | GPIOs livres |
| U6-15 (NC) | sem ligação interna |
| J2-6 (SWO) | o Cortex-M0+ não tem SWO |
| J2-7 e J2-8 | posição de chave e NC do conector |
