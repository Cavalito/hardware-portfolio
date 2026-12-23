# Simulação do firmware

Duas placas e um mestre Modbus no mesmo cabo RS-485. Cada placa executa o firmware compilado, com o conversor, a isolação e os sensores em volta modelados.

[![Simulador](simulador.png)](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Simula%C3%A7%C3%A3o/simulador.html)

## Como abrir

1. **[Abra o simulador](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Simula%C3%A7%C3%A3o/simulador.html)** no navegador.
2. Clique em **Rodar demonstração** ou use os controles.

A página traz uma legenda com o significado de cada sigla.

## O que dá para testar

- Temperatura do RTD, do termopar e do borne, corrente dos dois laços e tensão de entrada.
- Qualquer fio do RTD solto, RTD em curto, termopar aberto, junta fria rompida, laço aberto ou em curto.
- Alimentação isolada em curto ou alta, ruído na SPI, programa travado e falta de energia.
- Cabo solto, em curto ou com ruído, e mestre desligado.
- Tipo de sensor, média e calibração de dois pontos, como um mestre de verdade faria.
- Tempo real ou 10 e 100 vezes mais lento.

## Resultados

Os 42 cenários automáticos passaram. Alguns deles:

| Situação | Resultado na simulação |
|---|---|
| Varredura completa | 720 ms |
| PT100 de −200 a 850 °C | erro de até 0,17 °C sem calibração |
| Termopares K, J, T e N | erro de até 0,20 °C sem calibração |
| 4-20 mA | erro de até 6,0 µA sem calibração |
| PT100 calibrado em 100 e 300 Ω | erro de até 0,001 °C de −40 a 500 °C |
| Qualquer fio do RTD solto | aviso em até 0,37 s, nenhum valor falso |
| Fio solto por 0,3 s, em 48 instantes diferentes | maior desvio publicado: 0,06 °C |
| Laço em curto com 24 V | sobrecarga, com 37,6 mA no limitador |
| Alimentação isolada em curto | aviso em 0,4 s; volta sozinha em 1,2 s |
| Falta de energia durante a gravação | a cópia anterior da configuração continua valendo |
| Programa travado | o watchdog reinicia em 2,0 s |

**Os erros dessa tabela são de duas placas de exemplo**, com desvios fixos nas peças dentro da tolerância. O limite para uma placa qualquer está no orçamento de erro, em [calculations.md](../Docs/calculations.md).

Para repetir, abra o console do navegador na página e execute `rodarCenarios()`. Leva cerca de 30 s.

## Erros do firmware que a simulação mostrou

Corrigidos no firmware, não no modelo:

- a conversão era dada como terminada logo depois do início, porque o pino de dados ficava em 0;
- um fio solto por um instante, entre a medida e o teste, podia sair como temperatura de centenas de graus.

## Limites

O firmware é o real. A duração das instruções é estimada. O conversor segue registradores, tempos e avisos do datasheet, mas o filtro digital é uma média simples e o ruído é sorteado. Não há interferência no cabo do sensor, aquecimento nem envelhecimento. O mestre é um programa da página, não faz parte do projeto. **A simulação não substitui o teste em bancada.**

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| [simulador.html](simulador.html) | página pronta, com tudo embutido |
| [fonte/nucleo.js](fonte/nucleo.js) | processador Cortex-M0+ |
| [fonte/placa.js](fonte/placa.js) | periféricos, isolação, ADS124S08 e sensores |
| [fonte/rede.js](fonte/rede.js) | cabo RS-485, mestre e as duas placas |
| [fonte/tela.js](fonte/tela.js), [fonte/pagina.html](fonte/pagina.html) | tela |
| [fonte/cenarios.js](fonte/cenarios.js) | cenários automáticos |
| [fonte/daq.bin](fonte/daq.bin) | firmware compilado |
| [fonte/montar.py](fonte/montar.py) | gera a página: `python montar.py daq.bin` |
