# Caixa

Caixa para impressão 3D da fonte de bancada USB-C PD, feita para a PCB REV B de 70 x 50 mm. No centro da tampa, um cavalo com a crina em forma de raio.

**A caixa foi conferida só no computador: nenhuma peça foi impressa.**

[![Caixa montada](montada.png)](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Mec%C3%A2nica/montagem.html)

## Ver a montagem

**[Abrir a montagem 3D](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Mec%C3%A2nica/montagem.html)**

Clique em **Montar**. Dá para girar o modelo, trocar a cor, ver por dentro com o **Raio X** e abrir a vista explodida.

![Vista explodida](explodida.png)

## Peças para imprimir

| Arquivo | Quantidade | Tamanho (mm) | Cor sugerida |
|---|---|---|---|
| `base.stl` | 1 | 75,8 x 55,8 x 10,1 | grafite |
| `tampa.stl` | 1 | 75,8 x 55,8 x 17,4 | grafite |
| `botao.stl` | 1 | 16 de diâmetro x 14,7 | preto |
| `cavalo.stl` | 1 | 18,9 x 25,6 x 1,4 | branco |
| `raio.stl` | 1 | 11,5 x 24,6 x 1,4 | amarelo |
| `guia_de_luz.stl` | 3 | 2,1 de diâmetro x 15,8 | transparente |

Os STL já estão na posição de impressão. Os STEP servem para editar em outro CAD.

Sugestão: PETG, camada de 0,2 mm, 3 perímetros e 20 % de preenchimento. Imprima antes o cavalo e o raio e teste o encaixe na tampa. As guias de luz também podem ser cortadas de fibra ou vareta de acrílico de 2 mm.

## Outros materiais

- 4 parafusos M3 x 10, cabeça cilíndrica com sextavado interno.
- 4 insertos de latão M3 para plástico, com 4 mm de comprimento, para furo de 4,0 mm.
- 4 pés de borracha de 8 mm.

## Montagem

1. Coloque os insertos na tampa com o ferro de solda.
2. Cole o cavalo, o raio e as guias de luz na tampa.
3. Grave o firmware: o conector J2 fica dentro da caixa.
4. Apoie a placa na base e encaixe o display em J5.
5. Feche a tampa e aperte os parafusos por baixo.
6. Encaixe o botão no eixo do encoder.

## Conferência

O modelo foi comparado com 88 volumes da placa (medidas dos datasheets e do pick and place): nenhuma colisão, e as malhas dos STL estão fechadas.

## Medir antes de imprimir

- **Display:** a posição da tela e a altura variam entre módulos. A janela tem 26 x 16 mm, com folga, e o modelo usa um módulo de 27,3 x 27,3 mm em soquete de 8,5 mm. Ajuste `TELA` e `ALT` se preciso.
- **Plugue USB-C:** a abertura tem 12,8 x 6,8 mm. Plugues mais grossos não entram até o fim.
- **Inserto:** confira o furo recomendado pelo fabricante.
- **Temperatura:** o aquecimento a 3 A dentro da caixa não foi calculado nem medido.

## Alterar

As medidas ficam no início de `fonte/caixa.py` (Python com `build123d` e `shapely`):

```
python caixa.py       # gera STEP e STL
python conferir.py    # procura colisões
python montagem.py    # gera a página
```
