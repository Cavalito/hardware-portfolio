# Base e cúpula

Base para impressão 3D com cúpula transparente de 80 mm. Montado, o globo tem 91 mm de diâmetro e 91 mm de altura. Na frente da base, um cavalo com a crina em forma de raio.

**Foi conferido só no computador: nenhuma peça foi impressa.**

[![Globo montado](montada.png)](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Mec%C3%A2nica/montagem.html)

## Ver a montagem

**[Abrir a montagem 3D](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Mec%C3%A2nica/montagem.html)**

Clique em **Montar**. Dá para girar o modelo, trocar a cor, ver por dentro com o **Raio X** e abrir a vista explodida.

![Vista explodida](explodida.png)

## Peças para imprimir

| Arquivo | Tamanho (mm) | Material e cor sugeridos |
|---|---|---|
| `corpo.stl` | 91,2 x 91,2 x 28,2 | PETG vermelho |
| `chassi.stl` | 84,6 x 84,6 x 32,9 | PETG grafite |
| `tampa_bateria.stl` | 39,2 x 33,2 x 1,2 | PETG grafite |
| `botao.stl` | 6,6 x 8,0 x 27,1 | PETG branco |
| `cavalo.stl` | 13,2 x 17,9 x 1,4 | PETG branco |
| `raio.stl` | 8,0 x 17,2 x 1,4 | PETG amarelo |
| `cupula.stl` | 79,9 x 79,6 x 63,5 | resina transparente |

Uma de cada. Os STL já estão na posição de impressão. Os STEP servem para editar em outro CAD. PETG: camada de 0,2 mm e 4 perímetros.

### Por que a cúpula é impressa

A placa em pé tem 58 mm de largura, então a abertura precisa passar de 63 mm. Não encontrei uma bola transparente de 80 mm pronta com essa abertura confirmada em desenho. A cúpula foi feita para resina transparente, com paredes de 2 mm. Depois de curar, lixe com grão fino e passe verniz brilhante, senão ela fica fosca.

## Outros materiais

- 4 parafusos M3 x 8 de cabeça cilíndrica.
- 4 insertos de latão M3, com 4 mm de comprimento, para furo de 4,0 mm.
- 2 parafusos autoatarraxantes M2,5 x 8, para plástico.
- Célula LP503035 com proteção e conector JST PH de 2 vias.
- Alto-falante CES-20134-088PM com conector JST SH de 2 vias.
- Cola para o cavalo e o raio.

## Bateria

- A célula fica solta em um compartimento próprio, com 0,75 mm de cada lado e 1,8 mm de altura livre para inchar. **Não prenda com cola nem com parafuso.**
- Uma tampa de correr a separa da placa e das pontas dos componentes.
- O termistor passa pela janela da tampa e encosta na célula.
- **Confira a polaridade do conector com o multímetro antes de ligar.** O pino 1 é o positivo.
- Se a célula inchar, esquentar ou for furada, pare de usar e leve a um ponto de coleta.

## Montagem

1. Coloque os insertos no corpo com o ferro de solda e cole o cavalo e o raio no medalhão.
2. Encaixe o alto-falante no chassi, virado para a grade.
3. Coloque a célula no berço e corra a tampa.
4. Aparafuse a placa nas duas colunas, ligue os dois conectores e passe o termistor pela janela.
5. Desça o corpo, já com a haste do botão, e feche por baixo com os quatro M3.
6. Encaixe a cúpula e gire 30 graus até o batente.

O USB-C e o botão ficam atrás.

## Conferência

O modelo foi comparado com 213 volumes da placa e dos componentes (medidas máximas dos datasheets e do pick and place), parafusos, insertos e plugue USB: nenhuma colisão em 12.167 pares. Entram na conta o corpo descendo sobre a placa, a cúpula girando e o botão apertado. As malhas dos STL estão fechadas.

## Medir antes de imprimir

- **Célula:** até 36 x 30,5 x 5,4 mm. Meça a sua.
- **Plugue USB-C:** a abertura aceita capas de até 12,3 x 6,5 mm.
- **Inserto:** confira o furo recomendado pelo fabricante.
- **Encaixe da cúpula:** imprima primeiro só o colar, para acertar a folga da sua impressora.

## Limites

- O globo é de enfeite e de mão. Não resiste a queda nem a água, e tem peças pequenas: não é brinquedo para crianças pequenas.
- A linha de baixo dos LEDs aparece quando se olha um pouco de cima, a partir de cerca de 6 graus.

## Alterar

As medidas ficam no início de `fonte/caixa.py` (Python com `build123d`, `shapely`, `trimesh`, `numpy` e `Pillow`):

```
python caixa.py       # gera STEP e STL
python conferir.py    # procura colisões, leva cerca de 2 minutos
python montagem.py    # gera a página
```
