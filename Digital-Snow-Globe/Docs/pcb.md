# PCB: placa redonda de 58 mm (REV A)

> **Nada foi fabricado, montado nem testado.** A verificação foi por DRC, ERC, leitura dos Gerbers em script e comparação com o esquemático.

![Face da frente](img/pcb-top.png)
![Face de trás](img/pcb-bottom.png)

As faces são desenhadas a partir dos Gerbers; a de trás aparece vista por trás. Na vista 3D, os corpos são caixas com dimensões aproximadas.

![Vista 3D](img/pcb-3d.png)

## Placa

- 58 mm de diâmetro, 210 peças: LEDs e termistor na frente, o resto atrás.
- 4 camadas: [L1 LEDs e linhas](img/pcb-l1.png); [L2 plano de terra](img/pcb-l2-gnd.png), sem trilhas; [L3 alimentação, colunas dos LEDs e terra](img/pcb-l3.png); [L4 peças, sinais e terra](img/pcb-l4.png).
- Empilhamento gravado na placa, 1,586 mm: cobre de 35 µm nas externas e 15,2 µm nas internas, prepreg de 0,21 mm, núcleo de 1,065 mm. **Confirme com o fabricante.**
- 356 vias. Dois furos de 2,7 mm para parafuso M2,5.
- Montada no globo, a base esconde a parte de baixo da placa. A bandeira e os textos só aparecem com o globo aberto.

## Regras

| Regra | Valor |
|---|---|
| Largura e folga mínimas | 0,2 mm (o DRC aceita 0,199 por arredondamento) |
| Potência | 0,254 a 0,8 mm |
| Via | furo de 0,3 mm, coroa de 0,6 mm |
| Furo a furo | 0,5 mm |
| Cobre à borda | 0,5 mm |
| Serigrafia até a abertura da máscara | 0,15 mm nos textos |

## Conferência dos arquivos de fabricação

Um script lê só os Gerbers e a furação e refaz as contas:

| Conferência | Resultado |
|---|---|
| Redes interrompidas | 0 de 104 |
| Redes em curto | 0 |
| Menor folga entre redes diferentes | 0,199 mm |
| Plano de terra (L2) | uma só área, ligada aos 135 furos de terra |
| Furos | 362 metalizados e 4 sem metal, todos com par no projeto |
| Menor distância entre furos | 0,515 mm |
| Cobre à borda | 0,512 mm |
| Menor faixa de máscara | 0,100 mm |
| Serigrafia sobre pad | nenhuma; menor distância de 0,105 mm |
| Peças na BOM e no pick and place | as mesmas 210 |

Os desenhos de montagem estão em [assembly.pdf](assembly.pdf).

## Antes de fabricar

- **Nos LEDs, o pino 1 é o cátodo.** São 137: confirme com a montadora o sentido no pick and place.
- As vias sob U1 e U4 são abertas. Peça para tampar ou aceite um pouco de solda no outro lado.
- A faixa de máscara de 0,100 mm entre os pinos do carregador pede verde e um fabricante que a aceite.
