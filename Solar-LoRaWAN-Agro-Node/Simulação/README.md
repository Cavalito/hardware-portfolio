# Simulação do firmware

Três CampoNode enviando por rádio ao mesmo gateway. Cada um executa o firmware compilado, instrução por instrução, com a placa, os sensores e a rede em volta modelados.

**[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/Solar-LoRaWAN-Agro-Node/Simula%C3%A7%C3%A3o/simulador.html)**

[![Tela do simulador](simulador.png)](https://cavalito.github.io/hardware-portfolio/Solar-LoRaWAN-Agro-Node/Simula%C3%A7%C3%A3o/simulador.html)

## Como abrir

1. Abra o [simulador](https://cavalito.github.io/hardware-portfolio/Solar-LoRaWAN-Agro-Node/Simula%C3%A7%C3%A3o/simulador.html) no computador ou no celular.
2. Clique em **Rodar demonstração** ou use os controles.

Para usar sem internet, baixe o [simulador.html](simulador.html) (**Download raw file**) e abra no navegador.

A página traz uma legenda com o significado de cada sigla.

## O que dá para testar

- Entrada na rede, leituras, sono e envio a cada 15 minutos, em tempo real ou acelerado.
- Chuva, sol e nuvens, com o painel carregando a bateria.
- Distância até o gateway, carga da bateria e seis defeitos por nó.
- Ordens do servidor: intervalo, status, envio confirmado, sonda e reinício.
- Console e botões BOOT e RESET.

## Resultados

Os 38 cenários automáticos rodaram como esperado. Três comportamentos do firmware merecem correção:

| Situação | O que acontece |
|---|---|
| Basculada entre a medição e o fim do envio | não chega ao servidor |
| Envio comum com o gateway fora do ar | a chuva do período se perde; com envio confirmado, é guardada |
| Contato do pluviômetro que repica por cerca de 3 ms ao abrir | pode contar em dobro; repiques curtos são filtrados pela placa |

Para repetir, abra o console do navegador na página e execute `rodarCenarios()`.

## Limites

O firmware e o decodificador são os reais. As funções do sistema da Espressif foram substituídas por equivalentes, e o Bluetooth não é simulado. RAK3172, sonda, sensores, alcance do rádio e consumo são modelos aproximados. **A simulação não substitui o teste em bancada.**

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| [simulador.html](simulador.html) | página pronta, com tudo embutido |
| [fonte/motor.js](fonte/motor.js) | processador e funções do sistema |
| [fonte/rede.js](fonte/rede.js) | placa, sensores, rádio, gateway e servidor |
| [fonte/tela.js](fonte/tela.js), [fonte/pagina.html](fonte/pagina.html) | tela |
| [fonte/cenarios.js](fonte/cenarios.js) | cenários automáticos |
| [fonte/firmware.bin](fonte/firmware.bin), [fonte/simbolos.json](fonte/simbolos.json) | firmware compilado e endereços das funções |
| [fonte/montar.py](fonte/montar.py) | gera a página: `python montar.py` |
