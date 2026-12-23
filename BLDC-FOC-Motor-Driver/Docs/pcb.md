# PCB: placa compacta de 80 x 64 mm (REV A)

> **Nada foi fabricado, montado nem testado.** A verificação foi por DRC, ERC, leitura dos Gerbers em script e comparação com o esquemático. Correntes e temperaturas são contas, não medidas.

![Face superior](img/pcb-top.png)
![Face inferior](img/pcb-bottom.png)

As faces são desenhadas a partir dos Gerbers. Na vista 3D, do Altium, os corpos são caixas com dimensões aproximadas.

![Vista 3D](img/pcb-3d.png)

## Placa

- 80 x 64 mm (51 cm²), cantos de 2 mm, ocupação de 43% somando as duas faces. O tamanho é definido pelos três capacitores de barramento, pela fileira de seis MOSFETs com seus shunts, pelos bornes nas bordas e pelo encoder no centro dos furos.
- 4 camadas: L1 componentes, potência e sinais; [L2 plano de GND](img/pcb-l2-gnd.png), sem nenhuma trilha; [L3 VBUS, +3V3 e GND](img/pcb-l3-vbus.png); L4 sinais e GND.
- Empilhamento gravado na placa, 1,586 mm: cobre de 35 µm nas externas e 15,2 µm nas internas, prepreg de 0,21 mm, núcleo de 1,065 mm. **Confirme com o fabricante.**
- 488 vias de 0,3/0,6 mm, todas tampadas pela máscara. Via em pad só nas áreas térmicas: 16 no U1 (GND, ligação direta à L2) e 15 na aba do Q1, com cobre na L4.
- Furos M3 em (4; 4), (76; 4), (4; 60) e (76; 60) mm.
- Bornes nas bordas: J1 (alimentação) em cima, J3 (freio) e J4 (CAN) à esquerda, J2 (motor) à direita. Cada via tem o nome do sinal na serigrafia.

## Encoder e montagem no motor

- O centro do U5 fica em (40; 32) mm, no centro exato dos quatro furos de fixação.
- Só U5, C40 e C41 ficam na face inferior. O terminal passante mais próximo do eixo é o do JP1, a 29 mm; as pontas de solda dos bornes e barras ficam perto das bordas e precisam de espaço na montagem.
- O AS5047P pede de 35 a 70 mT na superfície do chip, num círculo de 1,1 mm de raio. O datasheet usa como referência um ímã N35H de 8 x 3 mm e especifica a não linearidade com 0,5 mm de desalinhamento e distância de 2,0 mm.
- O TSSOP-14 tem até 1,2 mm de altura: com 2,0 mm entre o encapsulamento e o ímã, a face do ímã fica a cerca de 3,2 mm da placa. É um ponto de partida; confirme pela leitura de campo do próprio chip.

## Regras

| Regra | Valor |
|---|---|
| Folga de sinal | 0,2 mm |
| VBUS, entrada, freio, fases, gates altos, bomba de carga e nó do buck contra tudo | 0,4 mm |
| Entrada antes e depois do fusível e do Q1 contra +3V3 | 0,6 mm |
| Plano L2 em volta de furos | 0,4 mm nas redes acima; 0,2 mm nas demais |
| Furo a furo | 0,5 mm; menor medido, 0,525 mm |
| Cobre até a borda | 0,5 mm, medido |
| Ponte de máscara | 0,1 mm, com expansão de 0,05 mm |
| Serigrafia | 0,1 mm entre textos; 0,15 mm até a máscara |

### Exceções à folga de 0,4 mm

Todas valem 0,198 mm e são limitadas ao lugar em que o encapsulamento não deixa 0,4 mm. Nenhuma regra foi desligada.

| Exceção | Onde vale | Motivo |
|---|---|---|
| Pads de U1 e U3 | cobre que chega a esses pads | passo de 0,5 mm do VQFN; U3 é SOT-23-6 |
| Saída do U1 | retângulo de x 34,85 a 47,75 e y 31,1 a 44,95 mm | VBUS, bomba de carga, fases e gates saem em pinos vizinhos |
| GH e SH da mesma fase, entre si | a placa toda | diferença de tensão limitada à do gate, cerca de 11 V |
| CPH, CPL e VCP entre si | a placa toda | capacitores da bomba de carga, colados ao U1 |
| BUCK_SW e BUCK_CB entre si | a placa toda | capacitor de bootstrap, cerca de 5 V |

Fora do retângulo do U1, as únicas folgas menores que 0,4 mm medidas nos Gerbers são entre GH e SH da mesma fase (menor, 0,241 mm).

A folga do plano L2 vinha do modelo do Altium em 0,508 mm e deixava ilhas de cobre soltas entre vias. Passou para os valores da tabela, iguais aos das outras camadas.

## Potência

### Fases

Largura medida nos Gerbers, dos terminais dos MOSFETs até o borne J2. A meta de 5 mm de [calculations.md](calculations.md) é atendida nas três fases, na B somando as duas faces:

| Fase | L1 | L4 | Resistência até o J2 |
|---|---|---|---|
| A | 7,5 mm | não usa | 1,3 mΩ |
| B | 4,6 mm | 4,5 mm, com 12 vias | 1,0 mΩ |
| C | 7,5 mm | não usa | 1,3 mΩ |

Nos próprios terminais do Q8 (fonte, fase C) o cobre se estreita para 3,6 mm, num trecho de cerca de 1 mm limitado pelo encapsulamento e pela trilha do gate. Pela IPC-2221, 10 A contínuos esquentam cerca de 10 °C nos 7,5 mm. Com motor travado, uma fase pode ficar parada no valor de pico: **o limite de 10 A de pico por fase precisa ser confirmado com termômetro em bancada**, e 20 A só por até 2 s.

### Entrada

| Caminho | Largura mínima na L1 | Reforço |
|---|---|---|
| J1 a F1 | 4,2 mm | nenhum; trecho de menos de 4 mm de comprimento, abaixo da meta |
| F1 a Q1 | 6,3 mm | L4 na aba do Q1 |
| Q1 aos capacitores | 4,3 mm | L3 e L4 |

### VBUS, dos capacitores aos MOSFETs altos

O barramento usa três camadas: tronco na L1, área de cerca de 28 mm de largura na L3 e, na L4, área de 7 mm que sai dos capacitores e vai até a meia ponte C. As meias pontes A e B têm ilhas na L4 ligadas à L3 pelas vias. São 18 vias junto dos capacitores e, em cada meia ponte, 18 (A), 10 (B) e 11 (C).

Conta para o pico de 20 A, com a corrente toda passando por um só MOSFET alto e ciclo de trabalho de 100% (pior caso). A malha resistiva foi resolvida sobre o cobre dos Gerbers a 75 °C, com 35 µm nas externas, 15,2 µm na L3 e 20 µm de metalização nas vias:

| Destino | Resistência | Queda a 20 A | Perda a 20 A | Via mais carregada |
|---|---|---|---|---|
| Q8 (fase C) | 1,0 mΩ | 20 mV | 0,4 W | 3,8 A |
| Q6 (fase B) | 1,1 mΩ | 21 mV | 0,4 W | 3,0 A |
| Q4 (fase A) | 2,3 mΩ | 45 mV | 0,9 W | 3,9 A |

- Ponto mais estreito: tronco da L1 com 1,9 mm entre o contorno do U1 e os capacitores das meias pontes. No pior caso passam 5,5 A por ele; o resto vai pela L3. A 20 A isso dá 80 A/mm² no cobre, ou cerca de 40 °C por segundo se nenhum calor saísse dali: em 2 s, até 80 °C. É um limite superior, porque o cobre em volta e as outras camadas conduzem calor. **É o motivo de o pico ser limitado a 2 s.**
- Em regime de 10 A de pico, o mesmo trecho leva 2,8 A (cerca de 5 °C pela IPC-2221) e a L3 leva 7,3 A (cerca de 10 °C).
- A via mais carregada, com 3,9 A, dissipa 20 mW, e a diferença de temperatura entre o meio e as pontas fica abaixo de 1 °C: quem define a temperatura é o cobre ligado a ela.
- A resistência do retorno pelo GND não entrou nessa conta.

### Comutação e medição de corrente

- Em cada meia ponte, o cerâmico de 100 nF fica a 5,8 mm do dreno do MOSFET alto, de centro a centro, e a 4,9 mm do terminal de GND do shunt. O retorno é pela L2, logo abaixo.
- Shunts com ligação Kelvin: as trilhas de medida saem do lado de dentro dos pads por net ties (NT1 a NT6) e vão ao U1 lado a lado.

| Fase | SP | SN |
|---|---|---|
| A | 20,5 mm, 2 vias | 20,2 mm, 2 vias |
| B | 17,8 mm, 2 vias | 19,8 mm, 2 vias |
| C | 15,7 mm, 2 vias | 13,4 mm, 2 vias |

Trilhas de gate, do U1 ao MOSFET: de 32 a 34 mm nos altos e de 19 a 36 mm nos baixos, com largura de 0,24 a 0,25 mm. A GLA é a mais longa, com 36 mm e 4 vias.

## Encoder e comparador do freio

- R30 a R33 ficam na face de cima, perto do U2: 10,0 mm (ENC_CS), 15,9 mm (EXT_CS), 8,2 mm (ENC_SCK) e 7,7 mm (ENC_MOSI) em linha reta até o pino. Como só definem o nível parado, a distância não é crítica. R31 é a mais afastada, para não encostar nos resistores do J7.
- C45 fica a 1,5 mm de trilha do pino 3 do U3, na mesma face e sem via; R7 a 2,8 mm.

## CAN

CANH e CANL têm **12,04 mm cada um, do U6 ao J4**, medidos nas trilhas, passando pelo D10. A diferença no plano é zero, abaixo do limite de 0,5 mm. CANL troca de camada uma vez para cruzar CANH e chegar ao borne, o que soma a espessura da placa, cerca de 1,5 mm na vertical (menos de 15 ps, contra um bit de 200 ns no CAN FD a 5 Mbit/s). As derivações para R29 e JP1 só conduzem com o terminador ligado. A impedância do par não foi calculada.

## Verificação (23/12/2026)

| Verificação | Resultado |
|---|---|
| DRC, com a placa recarregada do disco | 0 em todas as regras executadas |
| ERC | 0 erros; 29 avisos, explicados em [schematic-verification.md](schematic-verification.md) |
| Netlist | igual entre esquemático e placa |
| Gerbers L1 a L4, rede a rede | 105 redes, 0 abertas; únicas uniões entre redes são as 6 dos net ties |
| Furos de GND ligados à L2 | 212 de 212; nenhum furo de outra rede toca o plano |
| Furação | 509 metalizados e 4 não metalizados, todos no lugar do projeto |
| Trilhas | 1478 segmentos, todos a 0, 45 ou 90 graus; nenhum canto de 90 graus ou agudo |
| Contorno (GM1) | fechado, 80 x 64 mm |
| Corpos 3D | 122, todos na Mechanical 13 |
| Pick and place | 125 posições (122 em cima, 3 embaixo), sem `LG1` e sem net ties |

- A regra de distância entre componentes não entra no relatório do DRC. A distância entre corpos foi conferida por script, com mínimo de 0,25 mm; J1 e J3 ficam a 0,38 mm um do outro.
- O `preview_eco` lista 5 classes de componente e 5 rooms a criar, e a remoção de 4 classes de rede e do room `FANOUT_U1`. **Não aceite as remoções**: as regras de folga e de largura dependem delas.
- **Não use "Repour All".** Os polígonos de potência precisam ser refeitos antes dos de GND; fora de ordem, o GND ocupa o lugar deles. Depois de qualquer mudança, repita o DRC.
- Alguns designadores ficaram longe da peça por falta de espaço: C24, C29, C33 a C36, R17, R19, R20 e R30. Na dúvida, vale o [desenho de montagem](assembly.pdf).

## Fabricação

`Hardware/Fabrication/` tem Gerbers, furação e pick and place, gerados depois do último salvamento da placa. O `GP1` (plano de GND) é **negativo**: o que aparece no arquivo é a ausência de cobre. Nada foi enviado a fabricante.

Para gerar de novo, use `FocDrive_Fabricacao.OutJob`. Os arquivos saem em `Hardware/Project Outputs for FocDrive/Fabricacao/`; copie para `Hardware/Fabrication/`.

## Antes de fabricar

- Confirmar o empilhamento com o fabricante e abrir os Gerbers no visualizador dele.
- Conferir estoque e código completo das peças da [BOM](../Hardware/BOM.csv).
- Conferir os footprints com as peças na mão: [footprints.md](footprints.md).
- Vias tampadas só pela máscara nos pads térmicos podem puxar solda: combine o preenchimento com o montador.
