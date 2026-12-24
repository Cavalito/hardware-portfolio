# Simulação do firmware

Um globo de neve que você pega com o mouse ou o dedo e sacode. Quem move a neve é o firmware compilado da placa, com o sensor, o driver dos LEDs, o carregador e a bateria em volta modelados.

[![Simulador](simulador.png)](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Simula%C3%A7%C3%A3o/simulador.html)

## Como abrir

1. **[Abra o simulador](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Simula%C3%A7%C3%A3o/simulador.html)** no navegador, no computador ou no celular.
2. Arraste o globo depressa para sacudir, ou devagar para inclinar.
3. Clique em **Música** para ouvir. O som só começa depois desse clique.

A página traz uma legenda com o significado de cada sigla.

## O que dá para testar

- Inclinar, sacudir e deixar parado até dormir.
- Carga da bateria, com a passagem do tempo acelerada.
- Temperatura da célula e tensão do carregador USB.
- Defeitos: sensor, matriz, termistor, barramento preso e programa travado.

## Resultados

Os 34 cenários automáticos passaram. Alguns deles:

| Situação | Resultado na simulação |
|---|---|
| Ligar | neve na tela em 20 ms |
| 16 inclinações diferentes | neve a no máximo cerca de 8° do lado de baixo |
| Sacudir | a neve assenta em cerca de 2 s; os 48 flocos continuam lá |
| Parado na bateria | brilho cai de 50 para 16 mA aos 30 s; dorme aos 91 s |
| Dormindo | 17 µA com os valores típicos dos datasheets |
| Sacudir dormindo | acende em 45 ms |
| Música | cerca de 60 mA no total |
| Carga pelo USB, em uso | 221 mA na célula, 241 mA do USB |
| Desligado no USB | apagado; carrega a 25 °C e para a 47 °C e a 5 °C |
| Desligado, tirar e recolocar o USB | dorme sem o USB e liga quando ele volta |
| Tirar o USB com música tocando | nada para nem reinicia |
| 12 V no USB | entrada bloqueada |
| Barramento I2C preso | solto em 27 ms |
| Programa travado | o watchdog reinicia em 2,0 s |

Para repetir, clique em **Rodar cenários** na página ou execute `rodarCenarios()` no console. Leva de um a três minutos.

## Erros do firmware que a simulação mostrou

- Ao desligar pelo toque longo, a placa acordava na hora, porque o botão ainda estava apertado.
- Desligada no USB, a placa dormia e a carga seguia sem vigiar a temperatura da célula.

Os dois foram corrigidos no firmware, não no modelo.

## Limites

O firmware é o real. A duração das instruções é estimada. O carregador, a célula e o consumo seguem os valores típicos dos datasheets, com uma curva simples de tensão da bateria. Não há aquecimento, envelhecimento nem ruído elétrico. O som sai do mesmo PWM da placa, mas quem toca é o alto-falante do seu computador. **A simulação não substitui o teste em bancada.**

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| [simulador.html](simulador.html) | página pronta, com tudo embutido |
| [fonte/nucleo.js](fonte/nucleo.js) | processador Cortex-M0+ |
| [fonte/placa.js](fonte/placa.js) | periféricos, sensor, driver dos LEDs, carregador e bateria |
| [fonte/tela.js](fonte/tela.js), [fonte/pagina.html](fonte/pagina.html) | tela |
| [fonte/cenarios.js](fonte/cenarios.js) | cenários automáticos |
| [fonte/globe.bin](fonte/globe.bin) | firmware compilado |
| [fonte/montar.py](fonte/montar.py) | gera a página: `python montar.py globe.bin` |
