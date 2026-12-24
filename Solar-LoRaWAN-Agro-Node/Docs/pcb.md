# PCB (v3)

50 x 48 mm, 4 camadas, 41 componentes na face superior e 54 na inferior, contando furos, fiduciais e pontos de teste. **Protótipo ainda não fabricado nem testado.**

![Face superior](img/pcb-top.png)
![Face inferior](img/pcb-bottom.png)

## Camadas

| Camada | Uso | Cobre |
|---|---|---|
| L1 | Componentes, sinais, RF e GND | 35 µm |
| L2 | [Plano de GND](img/pcb-l2-gnd.png), sem trilhas | 15 µm |
| L3 | [Plano de +3V3](img/pcb-l3-3v3.png), com três sinais lentos | 15 µm |
| L4 | Componentes, sinais e GND | 35 µm |

Empilhamento de 1,59 mm: 0,21 mm entre L1 e L2, 1,065 mm entre L2 e L3, 0,21 mm entre L3 e L4. Confirme com o fabricante. O arquivo `GP1` (L2) é negativo: mostra a ausência de cobre.

Os sinais em L3 são RS485_TX, RS485_DE e um trecho de I2C_SCL. O polígono de +3V3 continua em uma só região.

## Layout

- Bornes na borda inferior, USB-C e bateria à esquerda, Qwiic e antena à direita. A boca do Qwiic (J8) fica voltada para a borda, com a posição conferida no desenho da JST.
- Antena do ESP32-C3 na borda superior, sem cobre em nenhuma camada sob ela.
- RAK3172 girado para deixar o pino de RF junto de C14, R18, C15 e do conector U.FL.
- MT3608, L1, D7 e C18 juntos, sobre o plano de GND.
- SHT40 na borda direita, longe do carregador e do boost.
- Capacitores de desacoplamento na face inferior, sob os pinos que atendem.
- 258 vias de 0,6 mm com furo de 0,3 mm, 67 delas de costura de GND. **Nenhuma via em pad**, exceto as térmicas sob U1 e U3.

## Regras

| Regra | Valor |
|---|---|
| Folga geral | 0,15 mm (6 mil) |
| RS-485, sensores e entrada solar contra tudo | 0,25 mm (10 mil) |
| RF contra tudo | 0,30 mm (12 mil) |
| Polígonos de GND externos | 0,25 mm (10 mil) |
| Largura da trilha de RF | 0,36 a 0,41 mm |
| Largura preferida de alimentação | 0,5 mm (20 mil) |
| Furo a furo | 0,25 mm (10 mil) |
| Ponte de máscara | 0,09 mm (3,5 mil) |

A largura de RF parte de uma estimativa de 50 Ω em microstrip, com 0,21 mm até o GND. Recalcule com o empilhamento do fabricante.

## Verificação

| Verificação | Resultado |
|---|---|
| DRC | 0 violações |
| Roteamento | 55 redes, nenhuma ligação aberta |
| Placa contra o esquemático | componentes, footprints, redes e pinos iguais |
| Vias em pads | nenhuma, exceto as térmicas de U1 e U3 |

## Antes de fabricar

- Confirmar o empilhamento e a ponte de máscara de 0,09 mm com o fabricante.
- Conferir com as peças na mão os footprints de U4, D8, J2, J4 e dos bornes.
- Conferir se o fundo do RAK3172 tem máscara: há GND sob o módulo.
- Ajustar a abertura de máscara dos três fiduciais da face inferior para 2 mm.

Três footprints foram corrigidos direto na placa: furos M3 (origem do pad), ESP32-C3 (região de cobre sem rede) e RAK3172 (texto "RF"). Corrija-os na biblioteca antes de usar *Update From PCB Libraries*.

Ao sincronizar a placa no Altium, não aceite a remoção das classes de rede: as regras dependem delas.
