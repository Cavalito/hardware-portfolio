# Simulação do firmware

Três módulos e um mestre no mesmo cabo, em RS-485 ou CAN. Cada módulo executa o firmware compilado, instrução por instrução, com a placa em volta modelada.

**[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/CAN-RS485-IO-Node/Simula%C3%A7%C3%A3o/simulador.html)**

[![Tela do simulador](simulador.png)](https://cavalito.github.io/hardware-portfolio/CAN-RS485-IO-Node/Simula%C3%A7%C3%A3o/simulador.html)

## Como abrir

1. Abra o [simulador](https://cavalito.github.io/hardware-portfolio/CAN-RS485-IO-Node/Simula%C3%A7%C3%A3o/simulador.html) no computador ou no celular.
2. Clique em **Rodar demonstração** ou use os controles.

Para usar sem internet, baixe o [simulador.html](simulador.html) (**Download raw file**) e abra no navegador.

A página traz uma legenda com o significado de cada sigla.

## O que dá para testar

- Entradas, saídas, chave de endereço e RESET de cada módulo.
- A entrada de um módulo acionando a saída do próximo, com o mestre fazendo a ponte.
- Tempo real, 10 ou 100 vezes mais lento, com os bits no cabo.
- Cabo solto ou em curto, mensagem com erro, curto na saída, alimentação baixa ou invertida e cristal parado.

## Resultados

Os 46 cenários automáticos passaram. Alguns deles:

| Situação | Resultado na simulação |
|---|---|
| Entrada de um módulo até a saída do outro, RS-485 | 48 a 212 ms |
| O mesmo em CAN | 6 a 7 ms |
| Mestre desligado | saídas desligam em até 2 s |
| Curto na saída | corte em 9 a 16 µs |

Para repetir, abra o console do navegador na página e execute `rodarCenarios()`.

## Limites

O firmware é o real. Fonte, cargas, optoacopladores, DRV8803 e cabo são modelos aproximados. No firmware atual um módulo não comanda o outro direto. O mestre é um programa da página, não faz parte do projeto. **A simulação não substitui o teste em bancada.**

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| [simulador.html](simulador.html) | página pronta, com tudo embutido |
| [fonte/motor.js](fonte/motor.js) | processador, periféricos e placa |
| [fonte/rede.js](fonte/rede.js) | cabo, mestre e os três módulos |
| [fonte/tela.js](fonte/tela.js), [fonte/pagina.html](fonte/pagina.html) | tela |
| [fonte/cenarios.js](fonte/cenarios.js) | cenários automáticos |
| [fonte/noio.bin](fonte/noio.bin) | firmware compilado |
| [fonte/montar.py](fonte/montar.py) | gera a página: `python montar.py noio.bin` |
