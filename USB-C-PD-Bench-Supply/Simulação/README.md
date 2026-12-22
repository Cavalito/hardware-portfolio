# Simulação do firmware

Página que executa o firmware compilado da fonte, instrução por instrução, com a placa em volta modelada. O display, os LEDs e o console mostram o que o próprio firmware produz.

**[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Simula%C3%A7%C3%A3o/simulador.html)**

[![Tela do simulador](simulador.png)](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Simula%C3%A7%C3%A3o/simulador.html)

## Como abrir

1. Abra o [simulador](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Simula%C3%A7%C3%A3o/simulador.html) no computador ou no celular.
2. Clique em **Rodar demonstração** ou use o encoder e os controles.

Para usar sem internet, baixe o [simulador.html](simulador.html) (**Download raw file**) e abra no navegador.

A página traz uma legenda com o significado de cada sigla.

## O que dá para testar

- Escolher a tensão, ajustar o limite de corrente e ligar a saída.
- Trocar o carregador: PD de 30, 65 e 100 W, USB-C sem PD e USB comum.
- Aplicar carga, curto, capacitor de 470 µF ou uma fonte externa na saída.
- Tirar o cabo, o medidor ou o display.

## Resultados

Os 33 cenários automáticos passaram. Alguns deles:

| Situação | Resultado na simulação |
|---|---|
| Pedir 5, 9, 12, 15 e 20 V e ligar | saída ligada em todas |
| Carregador sem a tensão pedida | acusa a falha e volta a 5 V |
| 2,4 A com limite de 2,25 A | desliga em 0,5 s |
| 3 A com o mesmo limite | corta em 4,4 ms |
| Curto na saída, 36 repetições | desliga em até 2,7 ms |
| Capacitor de 470 µF em 12 e 20 V | a proteção atua e a saída não liga |

Em 29 dos 36 curtos, a tensão caiu tanto que a placa reiniciou antes do corte pelo INA226. A saída ficou desligada em todos.

Para repetir, abra o console do navegador na página e execute `rodarCenarios()`.

## Limites

O firmware é o real. O carregador, o CH224K, o INA226, a chave de saída, o cabo e a carga são modelos aproximados, com valores típicos. Aquecimento, ruído, indutância e erros de montagem ficam de fora. **A simulação não substitui o teste em bancada.**

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| [simulador.html](simulador.html) | página pronta, com tudo embutido |
| [fonte/motor.js](fonte/motor.js) | processador, periféricos e modelo da placa |
| [fonte/pagina.html](fonte/pagina.html) | tela |
| [fonte/cenarios.js](fonte/cenarios.js) | cenários automáticos |
| [fonte/usb_pd_bench.bin](fonte/usb_pd_bench.bin) | firmware compilado |
| [fonte/montar.py](fonte/montar.py) | gera a página: `python montar.py usb_pd_bench.bin` |
