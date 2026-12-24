# Caixa

Caixa de campo para impressão 3D do CampoNode (PCB de 50 x 48 mm), com vedação, bateria 18650 dentro e antena por fora. No centro da tampa, um cavalo com a crina em forma de raio.

**A caixa foi conferida só no computador: nenhuma peça foi impressa e a vedação não foi testada com água.**

[![Caixa montada](montada.png)](https://cavalito.github.io/hardware-portfolio/Solar-LoRaWAN-Agro-Node/Mec%C3%A2nica/montagem.html)

## Ver a montagem

**[Abrir a montagem 3D](https://cavalito.github.io/hardware-portfolio/Solar-LoRaWAN-Agro-Node/Mec%C3%A2nica/montagem.html)**

Clique em **Montar**. Dá para girar o modelo, trocar a cor, ver por dentro com o **Raio X** e abrir a vista explodida.

![Vista explodida](explodida.png)

## Peças para imprimir

| Arquivo | Quantidade | Tamanho (mm) | Cor sugerida |
|---|---|---|---|
| `base.stl` | 1 | 142,0 x 103,4 x 30,6 | branca |
| `tampa.stl` | 1 | 124,4 x 103,4 x 22,2 | branca |
| `cavalo.stl` | 1 | 28,3 x 38,4 x 1,4 | preto |
| `raio.stl` | 1 | 17,2 x 36,9 x 1,4 | amarelo |
| `alavanca_boot.stl` | 1 | 9,9 x 16,5 x 5,2 | qualquer |
| `alavanca_reset.stl` | 1 | 9,9 x 25,0 x 5,2 | qualquer |

Os STL já estão na posição de impressão. Os STEP servem para editar em outro CAD.

Sugestão: ASA, que resiste melhor ao sol, ou PETG. Camada de 0,2 mm e 4 perímetros. A cor clara esquenta menos. Antes da caixa inteira, teste o encaixe do cavalo, do raio e das alavancas.

## Outros materiais

- 4 prensa-cabos PG7 com porca e anel de borracha.
- 1 cabo U.FL para SMA fêmea de painel, com anel de vedação, e 1 antena de 915 MHz.
- 1 suporte para uma célula 18650, até 77,6 x 20,8 mm, e 1 célula com circuito de proteção.
- 1 plugue JST PH de 2 vias.
- 1 membrana adesiva respirável à prova d'água (ePTFE) de 12 mm.
- 40 cm de cordão de silicone de 2 mm.
- 4 parafusos M3 x 10 e 4 M3 x 6, com 8 insertos de latão M3 de 4 mm, para furo de 4,0 mm.
- 2 pedaços de filamento de 1,75 mm com 10 mm, como pinos das alavancas.

## Montagem

1. Coloque os insertos na base com o ferro de solda.
2. Prenda as duas alavancas com os pinos e cole a membrana por dentro.
3. Aperte os prensa-cabos e o conector da antena.
4. Cole o suporte da bateria no fundo, ainda sem a célula.
5. Se for usar o Qwiic (J8), encaixe o plugue antes de parafusar a placa: a parede fica perto e tem um rebaixo só para dobrar os fios.
6. Parafuse a placa e encaixe o cabo da antena em J4. **Ligue a antena antes de energizar.**
7. Passe os cabos e ligue os bornes: SOL em J3, CHUVA em J7, SOLO em J6 e SONDA em J5.
8. Confira a polaridade do plugue da bateria, coloque a célula e encaixe em J2.
9. Assente o cordão na canaleta e feche a tampa.

Com a tampa aberta, dá para usar o USB-C e tocar RESET e BOOT pelas alavancas.

## Instalação

- Prensa-cabos para baixo e antena para cima. As orelhas aceitam parafuso de 4 mm ou abraçadeira.
- Instale à sombra do painel. Sem o NTC, a placa não mede a temperatura da bateria, que não deve ser carregada acima de 45 °C.
- O sensor de ar fica numa câmara separada, com furos e membrana. Mesmo assim, o calor da caixa pode alterar a leitura.

## Conferência

O modelo foi comparado com 93 volumes da placa e com as peças compradas: nenhuma colisão, e as malhas dos STL estão fechadas. Os fios não entraram nessa conta.

## Medir antes de imprimir

- **Bornes:** o fabricante não está definido no projeto. O modelo usa 8,6 mm de altura.
- **Teclas RESET e BOOT:** o modelo usa 1,5 mm de altura, com 0,25 mm de folga até a alavanca.
- **Suporte da bateria, prensa-cabos e conector SMA:** variam entre fabricantes.

## Alterar

As medidas ficam no início de `fonte/caixa.py` (Python com `build123d` e `shapely`):

```
python caixa.py       # gera STEP e STL
python conferir.py    # procura colisões
python montagem.py    # gera a página
```
