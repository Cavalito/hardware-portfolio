# PCB (REV B)

90 x 65 mm, 4 camadas, todos os componentes na face superior. **Protótipo ainda não fabricado nem testado.**

![Face superior](img/pcb-top.png)
![Face inferior](img/pcb-bottom.png)

## Camadas

| Camada | Uso |
|---|---|
| L1 | Componentes, sinais e potência |
| L2 | [Plano de GND](img/pcb-l2-gnd.png), sem trilhas |
| L3 | [Plano de +3V3](img/pcb-l3-3v3.png), sem trilhas |
| L4 | Sinais, GND e +24V |

Empilhamento de 1,6 mm típico, gravado na placa. Confirme com o fabricante. O arquivo `GP1` (L2) é negativo: mostra a ausência de cobre.

## Layout

- Bornes nas bordas, com a entrada do fio para fora: alimentação e saídas em cima, CAN e RS-485 à direita, entradas embaixo.
- Quatro canais de entrada em colunas iguais, ao lado do borne.
- CANH e CANL com 15,99 mm; RS485_A e RS485_B com 15,02 mm, do transceptor ao borne. A impedância dos pares não foi calculada.
- U6 com 6 furos térmicos ligados direto ao plano de GND.

## Regras

| Regra | Valor |
|---|---|
| Folga de sinal | 0,2 mm |
| Redes de 24 V, entradas, saídas e PE contra tudo | 0,4 mm |
| Entrada de 24 V contra +3V3 | 0,6 mm |
| Largura de +24V e saídas | 0,8 mm ou polígono |
| Furo a furo | 0,5 mm |
| Ponte de máscara | 0,1 mm |

Exceções, por limite do encapsulamento: 0,2 mm junto aos pads de U1 e U6, e 0,36 mm entre os pads de U5.

## Isolação das entradas

O optoacoplador dá separação **funcional**, não isolação de segurança: o plano de GND passa por baixo dele.

## Calor, por cálculo

| Peças | 24 V | 36 V | Limite |
|---|---|---|---|
| 8 resistores de 2,2 kΩ das entradas | 37 mW cada | 103 mW cada | 250 mW |
| 4 resistores de 15 kΩ dos LEDs | 32 mW cada | 77 mW cada | 250 mW |

## Verificação

| Verificação | Resultado |
|---|---|
| DRC | 0 violações |
| Gerbers, rede a rede | 0 abertas, 0 curtos |
| Furos de GND | 260 de 260 ligados ao plano L2 |
| Pads contra o esquemático | 356 pinos, nenhuma diferença |

## Antes de fabricar

- Confirmar o empilhamento com o fabricante.
- Conferir os footprints com as peças na mão, em especial U1, U6, Q1, F1, L1, SW3 e os bornes.
- Medir no protótipo a temperatura de U6 com 4 x 0,5 A e a dos resistores de entrada em 36 V.

Ao sincronizar a placa no Altium, não aceite a remoção das classes de rede: as regras dependem delas.
