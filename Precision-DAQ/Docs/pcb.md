# PCB: placa de 82 x 51,5 mm (REV A)

> **Nada foi fabricado, montado nem testado.** A verificação foi por DRC, ERC, leitura dos Gerbers em script e comparação com o esquemático.

![Face superior](img/pcb-top.png)
![Face inferior](img/pcb-bottom.png)

As faces são desenhadas a partir dos Gerbers; a inferior aparece vista por baixo. Na vista 3D, os corpos são caixas com dimensões aproximadas.

![Vista 3D](img/pcb-3d.png)

## Placa

- 82 x 51,5 mm, 106 peças, todas na face superior.
- 4 camadas: [L1 peças e sinais](img/pcb-l1.png); [L2 plano de terra](img/pcb-l2-gnd.png), sem trilhas; [L3 terra no campo e +3V3 na lógica](img/pcb-l3.png); [L4 sinais e terra](img/pcb-l4.png).
- Empilhamento gravado na placa, 1,586 mm: cobre de 35 µm nas externas e 15,2 µm nas internas, prepreg de 0,21 mm, núcleo de 1,065 mm. **Confirme com o fabricante.**
- 254 vias, todas tampadas pela máscara. Furos M3 em (4; 4), (78; 4), (4; 47,5) e (78; 47,5) mm.
- Bornes nas bordas: sensores à esquerda e em cima, alimentação e RS-485 à direita. Cada via tem o nome do sinal na serigrafia.

## Isolação

O campo fica à esquerda e a lógica à direita. Só o U3 atravessa a faixa.

| Distância entre os dois lados, medida nos Gerbers | Valor |
|---|---|
| Cobre, em L1, L2, L3 e L4 | 8,10 mm (x de 41,45 a 49,55 mm) |
| Cobre, projetando todas as camadas em uma só | 8,10 mm |
| Furos, de borda a borda | 10,22 mm |
| Cobre, furo ou serigrafia condutora dentro da faixa | nenhum |

- 8,1 mm é a distância do footprint que a TI recomenda para o ISOW7741. Quem limita é ele.
- A regra `Campo` × `Logica` do Altium cobra 8 mm entre qualquer rede de um lado e qualquer rede do outro.
- As coroas dos furos M3 não têm rede, mas ficam a 0,2 mm do terra do seu lado. **Não prenda os quatro furos em uma mesma chapa metálica**: ela viraria uma ponte sobre a isolação. Na [caixa](../Mec%C3%A2nica/README.md) cada parafuso prende em um inserto separado, dentro do plástico.

### Vizinhança do conversor CC-CC

A TI pede, nos pinos 11 e 12, capacitor de 10 nF a menos de 1 mm e nenhuma trilha ou plano a menos de 4 mm além das próprias peças. Medido nos Gerbers, a partir dos pads dos pinos 11 e 12:

| Cobre mais próximo que não faz parte do conversor | Distância |
|---|---|
| Plano de terra, em L1, L2, L3 e L4 | 4,04 mm |
| Sinais da SPI | 4,48 mm |
| Outras trilhas e vias | 4,02 mm |
| **Pad do pino 14 do próprio U3 e sua saída (VISO)** | **1,94 mm** |
| **Pad do pino 15 do próprio U3 e sua saída (AGND)** | **3,21 mm** |

- **Os 4 mm não valem para os pinos 14 e 15.** Eles são vizinhos no encapsulamento e precisam ser ligados. Cada um sai por uma trilha curta, para longe dos pinos 11 e 12, e só troca de camada depois dos 4 mm. O exemplo de layout da TI tem os mesmos pinos ao lado.
- O pino 13 liga no terra isolado do conversor, como a TI pede.
- Capacitores, até o pad mais próximo: 10 nF a 0,69 mm, os outros dois a 2,6 e 3,9 mm (a TI indica de 2 a 4 mm). Os ferrites ficam a 5,9 mm, na borda da zona livre.
- Do lado da lógica a TI não pede zona livre, só capacitores próximos.

## Regras

| Regra | Valor |
|---|---|
| Campo contra lógica | 8,0 mm; medido, 8,10 mm |
| Folga de sinal | 0,2 mm |
| Entrada, nó do buck e laços contra tudo | 0,4 mm |
| Entrada antes do diodo contra +3V3 | 0,6 mm |
| Plano em volta de furos de outra rede | nenhuma folga medida abaixo de 0,2 mm |
| Furo a furo | menor medido, 0,52 mm |
| Cobre até a borda | 0,5 mm, medido |

Exceções, de 0,198 mm, onde o encapsulamento não deixa mais: pads do U1, saída do U1 (sala `FANOUT_U1`) e o par do capacitor de bootstrap. Nenhuma regra foi desligada.

## Cuidados de layout

- **Junta fria:** RT1 e o borne do termopar ficam no canto inferior esquerdo, longe das peças quentes. U6, o limitador do laço 1, está a 22,8 mm de RT1, e a ilha de cobre dele, a 16,1 mm. O U7 está a 28,9 mm, o U3 a 35,4 mm e o buck a 56,7 mm. A estimativa do erro com os laços em curto está em [calculations.md](calculations.md#calor-na-junta-fria).
- **Sem rasgo na placa:** o plano de terra passa inteiro por baixo de RT1 e do borne e ajuda a deixar os dois na mesma temperatura.
- **LM317M:** a aba é a saída, então cada um tem a sua ilha de cobre em L1 e L4, ligadas por vias.
- **Filtros:** ficam entre as proteções e o conversor; os pares do RTD e do termopar andam juntos.
- **Referência:** R15 liga ao conversor por trilhas de medida próprias (R14 e R16).

## Verificação (23/12/2026)

| Verificação | Resultado |
|---|---|
| DRC | 0 em todas as regras |
| ERC | 0 erros; 9 avisos, explicados em [verification.md](verification.md) |
| Netlist | igual entre esquemático e placa |
| Gerbers L1 a L4, rede a rede | 89 redes, 0 abertas, 0 unidas |
| Furos de terra ligados ao plano | 172 de 172; nenhum furo de outra rede toca o plano |
| Furação | 271 metalizados e 4 não metalizados de 3,2 mm, todos no lugar do projeto |
| Pick and place | 106 posições, iguais à BOM |

- O `preview_eco` lista 4 classes de componente e 4 rooms a criar, e a remoção de 3 classes de rede e do room `FANOUT_U1`. **Não aceite as remoções**: a regra da isolação depende dessas classes.
- **Não use "Repour All".** Refaça os polígonos menores antes dos de terra e repita o DRC.

## Fabricação

`Hardware/Fabrication/` tem Gerbers, furação e pick and place, gerados depois do último salvamento da placa. `G1` e `G2` são as camadas internas. Nada foi enviado a fabricante. Para gerar de novo, use `PrecisionDAQ_Fabricacao.OutJob`.

## Antes de fabricar

- Confirmar o empilhamento com o fabricante e abrir os Gerbers no visualizador dele.
- Conferir estoque e código completo das peças da [BOM](../Hardware/BOM.csv).
- Conferir os footprints com as peças na mão: [footprints.md](footprints.md).
- Limpar bem a faixa de isolação depois da solda: resíduo de fluxo reduz a isolação e também cria fuga nas entradas.
