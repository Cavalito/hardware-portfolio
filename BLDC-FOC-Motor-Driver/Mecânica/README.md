# Caixa

Caixa para impressão 3D do driver FOC (placa de 80 x 64 mm), fixada na traseira do motor. O encoder da placa lê o ímã do eixo por uma abertura no fundo. No centro da tampa, um cavalo com a crina em forma de raio.

**A caixa foi conferida só no computador: nenhuma peça foi impressa.**

[![Caixa montada](montada.png)](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Mec%C3%A2nica/montagem.html)

## Ver a montagem

**[Abrir a montagem 3D](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Mec%C3%A2nica/montagem.html)**

Clique em **Montar**. Dá para girar o modelo, trocar a cor, ver por dentro com o **Raio X** e abrir a vista explodida.

![Vista explodida](explodida.png)

## Peças para imprimir

| Arquivo | Quantidade | Tamanho (mm) | Cor sugerida |
|---|---|---|---|
| `base.stl` | 1 | 85,8 x 69,8 x 9,8 | grafite |
| `tampa.stl` | 1 | 85,8 x 69,8 x 14,6 | grafite |
| `adaptador_motor.stl` | 1 | 84,2 x 68,2 x 6,0 | cinza |
| `porta_ima.stl` | 1 | 11,2 de diâmetro x 8,6 | cinza |
| `cavalo.stl` | 1 | 14,3 x 19,5 x 1,4 | branco |
| `raio.stl` | 1 | 8,7 x 18,7 x 1,4 | amarelo |
| `guia_led.stl` | 3 | 12,9 x 2,3 x 0,9 | transparente |

Os STL já estão na posição de impressão. Os STEP servem para editar em outro CAD.

Material: a placa e o motor esquentam. Use ASA, ABS ou PC na placa adaptadora e no porta-ímã; PETG amolece perto de 80 °C e PLA não serve. Camada de 0,2 mm e 4 perímetros.

## Outros materiais

- 4 parafusos M3 x 25 de cabeça cilíndrica, para fechar a caixa.
- 4 parafusos M3 x 8, para prender a placa adaptadora no motor.
- 4 insertos de latão M3 para plástico, com 4 mm de comprimento, para furo de 4,0 mm.
- 1 ímã N35H de 8 x 3 mm com magnetização **diametral** (não axial).

## Encoder e ímã

| Medida | Valor |
|---|---|
| Centro do encoder na placa | (40; 32) mm |
| Encapsulamento ao ímã | 2,0 mm |
| Face de baixo da placa ao ímã | 3,2 mm |
| Abertura no fundo da caixa | 16 mm |

- O desalinhamento entre ímã e encoder deve ficar abaixo de 0,5 mm. Centralize a placa adaptadora pelo eixo antes de apertar.
- O eixo de aço fica a 1,1 mm do ímã e pode enfraquecer o campo. Confira pela leitura de magnitude e de AGC do AS5047P e ajuste a altura do porta-ímã.

## Montagem

1. Coloque os insertos na placa adaptadora com o ferro de solda.
2. Cole o ímã no porta-ímã e prenda o conjunto no eixo traseiro, com adesivo próprio para eixos.
3. Parafuse a placa adaptadora no motor.
4. Cole o cavalo, o raio e as guias de luz na tampa.
5. Apoie a base e a placa eletrônica, feche a tampa e aperte os quatro parafusos M3 x 25.
6. Ligue os fios pelos lados e aperte os bornes pelos furos da tampa.

RESET e BOOT são acionados pelos furos, com uma ponta de até 2,5 mm. SWD, UART, encoder externo e o jumper de 120 Ω têm janela própria.

## Resistor de freio

O resistor fica **fora** da caixa, sobre metal, longe de plástico e de cabos. Ele pode receber cerca de 100 W em pulsos.

## Conferência

O modelo foi comparado com 144 volumes da placa (medidas máximas dos datasheets e do pick and place), parafusos, ímã e motor: nenhuma colisão em 4.069 pares, e as malhas dos STL estão fechadas.

## Medir antes de imprimir

- **Motor:** o modelo é um exemplo de 57 mm com eixo traseiro de 6,35 mm e quatro furos M3 em quadrado de 32 mm. Mude `EIXO_D`, `MOTOR_FUROS` e `PLACA_MOTOR` para o seu motor.
- **Bornes:** altura de 10,0 mm no modelo.
- **Inserto:** confira o furo recomendado pelo fabricante.
- **Temperatura:** o aquecimento dentro da caixa não foi calculado nem medido. Em carga contínua, comece com a tampa aberta e meça os MOSFETs e Q1.

## Alterar

As medidas ficam no início de `fonte/caixa.py` (Python com `build123d` e `shapely`):

```
python caixa.py       # gera STEP e STL
python conferir.py    # procura colisões
python montagem.py    # gera a página
```
