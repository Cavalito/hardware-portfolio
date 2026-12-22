# Caixa

Caixa para impressão 3D do nó CAN e RS-485, feita para a PCB REV B de 90 x 65 mm, com encaixe para trilho DIN de 35 mm. No centro da tampa, um cavalo com a crina em forma de raio.

**A caixa foi conferida só no computador: nenhuma peça foi impressa.**

[![Caixa montada](montada.png)](https://cavalito.github.io/hardware-portfolio/CAN-RS485-IO-Node/Mec%C3%A2nica/montagem.html)

## Ver a montagem

**[Abrir a montagem 3D](https://cavalito.github.io/hardware-portfolio/CAN-RS485-IO-Node/Mec%C3%A2nica/montagem.html)**

Clique em **Montar**. Dá para girar o modelo, trocar a cor, ver por dentro com o **Raio X** e abrir a vista explodida.

![Vista explodida](explodida.png)

## Peças para imprimir

| Arquivo | Quantidade | Tamanho (mm) | Cor sugerida |
|---|---|---|---|
| `base.stl` | 1 | 95,8 x 70,8 x 10,1 | grafite |
| `tampa.stl` | 1 | 95,8 x 70,8 x 13,6 | grafite |
| `tampinha.stl` | 1 | 20,9 x 7,7 x 4,2 | vermelho |
| `suporte_trilho.stl` | 1 | 9,6 x 42,5 x 28,0 | preto |
| `mordente.stl` | 1 | 8,4 x 9,0 x 12,0 | cinza |
| `cavalo.stl` | 1 | 15,1 x 20,5 x 1,4 | branco |
| `raio.stl` | 1 | 9,2 x 19,7 x 1,4 | amarelo |
| `guia_redonda.stl` | 5 | 2,1 de diâmetro x 11,9 | transparente |
| `guia_chata.stl` | 3 | 11,9 x 2,3 x 0,9 | transparente |

Os STL já estão na posição de impressão. Os STEP servem para editar em outro CAD.

Sugestão: PETG, camada de 0,2 mm e 3 perímetros. O suporte e o mordente ficam melhores com 5 perímetros. As guias redondas também podem ser cortadas de fibra ou vareta de acrílico de 2 mm.

## Outros materiais

- 4 parafusos M3 x 10 para fechar a caixa e 4 M3 x 8 para o suporte.
- 1 parafuso M3 x 20 e 1 porca M3 para o mordente.
- 8 insertos de latão M3 para plástico, com 4 mm de comprimento, para furo de 4,0 mm.

## Montagem

1. Coloque os insertos na tampa e no fundo da base com o ferro de solda.
2. Cole o cavalo, o raio e as guias de luz na tampa.
3. Grave o firmware e ajuste os jumpers: eles ficam dentro da caixa.
4. Apoie a placa na base, feche a tampa e aperte os parafusos por baixo.
5. Coloque a porca no suporte, encaixe o mordente e parafuse o suporte no fundo.
6. Ajuste a chave de endereço pela janela, aperte RESET pelo furo e feche com a tampinha.
7. Prenda o gancho na aba de cima do trilho e aperte o mordente na de baixo.

## Conferência

O modelo foi comparado com 129 volumes da placa (medidas dos datasheets e do pick and place): nenhuma colisão, e as malhas dos STL estão fechadas.

## Medir antes de imprimir

- **Bornes:** altura de 10,0 mm no modelo. Confira a dos que forem comprados.
- **Trilho:** o encaixe foi feito para trilho de 35 mm com chapa de 1 mm.
- **Inserto:** confira o furo recomendado pelo fabricante.
- **Temperatura:** o aquecimento com as quatro saídas em carga dentro da caixa não foi calculado nem medido.

## Alterar

As medidas ficam no início de `fonte/caixa.py` (Python com `build123d` e `shapely`):

```
python caixa.py       # gera STEP e STL
python conferir.py    # procura colisões
python montagem.py    # gera a página
```
