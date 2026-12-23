# Caixa

Caixa para impressão 3D da placa de aquisição (82 x 51,5 mm). No centro da tampa, um cavalo com a crina em forma de raio.

**A caixa foi conferida só no computador: nenhuma peça foi impressa.**

[![Caixa montada](montada.png)](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Mec%C3%A2nica/montagem.html)

## Ver a montagem

**[Abrir a montagem 3D](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Mec%C3%A2nica/montagem.html)**

Clique em **Montar**. Dá para girar o modelo, trocar a cor, ver por dentro com o **Raio X** e abrir a vista explodida.

![Vista explodida](explodida.png)

## Peças para imprimir

| Arquivo | Quantidade | Tamanho (mm) | Cor sugerida |
|---|---|---|---|
| `base.stl` | 1 | 87,8 x 57,3 x 9,8 | grafite |
| `tampa.stl` | 1 | 87,8 x 57,3 x 13,6 | grafite |
| `cavalo.stl` | 1 | 15,1 x 20,5 x 1,4 | branco |
| `raio.stl` | 1 | 9,2 x 19,7 x 1,4 | amarelo |
| `guia_led.stl` | 3 | 11,9 x 2,3 x 0,9 | transparente |

Os STL já estão na posição de impressão. Os STEP servem para editar em outro CAD. PETG, camada de 0,2 mm e 4 perímetros.

## Outros materiais

- 4 parafusos M3 x 16 de cabeça cilíndrica.
- 4 insertos de latão M3 para plástico, com 4 mm de comprimento, para furo de 4,0 mm.

## Isolação

Cada parafuso prende em um inserto separado, e o fundo da base é fechado. **Não ligue os parafusos entre si com uma chapa metálica**: dois ficam do lado dos sensores e dois do lado da rede.

## Montagem

1. Coloque os insertos na base com o ferro de solda.
2. Cole o cavalo, o raio e as guias de luz na tampa.
3. Apoie a placa na base, feche a tampa e aperte os quatro parafusos.
4. Ligue os fios pelos lados e aperte os bornes pelos furos da tampa.

SERVICE é acionado pelo furo, com uma ponta de até 2,5 mm. SWD e o jumper de 120 Ω têm janela própria.

## Conferência

O modelo foi comparado com 119 volumes da placa (medidas máximas dos datasheets e do pick and place), parafusos e insertos: nenhuma colisão em 1.890 pares, e as malhas dos STL estão fechadas.

## Medir antes de imprimir

- **Bornes:** altura de 10,0 mm no modelo.
- **Inserto:** confira o furo recomendado pelo fabricante.
- **Termopar:** a caixa muda a temperatura em volta do borne. Calibre a junta fria com a tampa fechada.
- Não há fixação para trilho nem parede.

## Alterar

As medidas ficam no início de `fonte/caixa.py` (Python com `build123d`, `shapely`, `trimesh`, `numpy` e `Pillow`):

```
python caixa.py       # gera STEP e STL
python conferir.py    # procura colisões
python montagem.py    # gera a página
```
