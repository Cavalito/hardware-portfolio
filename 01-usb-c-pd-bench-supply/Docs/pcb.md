# PCB (REV B)

70 x 50 mm, 4 camadas, todos os componentes na face superior. **Protótipo ainda não fabricado nem testado.**

![Face superior](img/pcb-top.png)
![Face inferior](img/pcb-bottom.png)

## Camadas

| Camada | Uso |
|---|---|
| L1 | Componentes, sinais e polígonos de potência |
| L2 | Plano de GND, uma única peça de cobre |
| L3 | Plano de +3V3 |
| L4 | Sinais, GND e reforço de VBUS_SW e VOUT |

## Layout

- USB-C na borda esquerda e saída na direita, com a potência em linha: J1, F1, RS1, Q1, Q2, J4.
- Caminho de 3 A com cerca de 2,5 mm de cobre no ponto mais estreito, entre Q1 e Q2. Na saída do J1 vale a largura dos pads do conector.
- Ligação Kelvin do shunt RS1 até o INA226.
- Vias térmicas e de potência: 9 no pad do U1, 6 junto ao Q1 e 9 junto ao Q2.
- Capacitores do buck a menos de 2,5 mm do pino VIN.

## Regras

| Regra | Valor |
|---|---|
| Folga geral | 0,2 mm |
| Redes de potência contra tudo | 0,4 mm |
| Via | furo 0,3 mm, diâmetro 0,6 mm |
| Furo a furo | 0,5 mm |

Há exceções de 0,15 a 0,28 mm só junto aos pads de J1, U2 e U4, cujo passo não permite mais.

## Display OLED

A área reservada em J5 tem **28 x 28 mm** e fica sobre componentes baixos. Use um soquete de cerca de 8,5 mm de altura.

Módulos de 0,96" não têm tamanho único: os de 26 x 26 e 27 x 27 mm cabem, os de 30 x 30 e 33 x 33,5 mm não. A ordem dos pinos precisa ser GND, VCC, SCL, SDA. O plugue de gravação em J2 fica perto do módulo e pode encostar nele.

## Verificação

| Verificação | Resultado |
|---|---|
| DRC | 0 violações de folga, curto, largura, furo e serigrafia |
| Ponte de máscara | 55 avisos, ver abaixo |
| Gerbers, rede a rede | 0 abertas, 0 curtos |
| Furos de GND | todos ligados ao plano L2 |
| Pads contra o esquemático | 260 pinos, nenhuma diferença |

Os 55 avisos são entre pads vizinhos de passo fino (J1, U2, U3 e U4). A regra usa 10 mil, valor de fábrica do Altium; a menor ponte real é de 0,098 mm. Confirme com o fabricante se ele aceita esse valor.

## Antes de fabricar

- Conferir J1, SW3, J4, J2 e RS1 em impressão 1:1.
- Conferir Q1 e Q2: o datasheet do AO4485 não traz o desenho do encapsulamento, e foi usado o SOIC-8 JEDEC.
- Confirmar a ponte de máscara e a espessura do cobre com o fabricante.
- Medir a temperatura a 3 A no primeiro protótipo. Ela não foi simulada.

Ao sincronizar a placa no Altium, não aceite a remoção das classes de rede `Alta_tensao`, `Potencia_3A` e `Potencia_baixa`: as regras dependem delas.
