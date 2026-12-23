# Simulação do firmware

Dois módulos e um mestre no mesmo cabo CAN. Cada módulo executa o firmware compilado, com a placa, o encoder e o motor em volta modelados.

[![Simulador](simulador.png)](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Simula%C3%A7%C3%A3o/simulador.html)

## Como abrir

1. **[Abra o simulador](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Simula%C3%A7%C3%A3o/simulador.html)** no navegador.
2. Clique em **Rodar demonstração** ou use os controles.

A página traz uma legenda com o significado de cada sigla.

## O que dá para testar

- Velocidade, posição e torque, com o motor girando na tela e os gráficos de corrente, velocidade e VBUS.
- Um módulo seguindo o outro direto pelo cabo.
- Atrito, volante pesado, peso puxando e eixo travado.
- Defeitos: encoder ou ímã solto, cabo CAN solto ou em curto, falha do driver, curto entre fases, tensão baixa, placa quente, falta do resistor de freio e cristal parado.
- Tempo real ou 10, 100 e 1000 vezes mais lento. Se o computador não acompanhar, a tela mostra o ritmo.

## Resultados

Os 49 cenários automáticos passaram. Alguns deles:

| Situação | Resultado na simulação |
|---|---|
| Velocidade de 300 a 3000 rpm | erro de até 0,2 % |
| Reversão de 2000 para -2000 rpm | 214 ms |
| Módulo 2 seguindo o módulo 1 a 600 rpm | diferença de −2,1° a 1,5°, conforme a defasagem entre os relógios dos dois |
| 20 A pedidos com o eixo travado | 20 A por 2 s, depois 9,5 A |
| Encoder solto a 2000 rpm | ponte desligada em 0,41 ms |
| Curto entre duas fases | ponte desligada em 25 a 100 µs, com pico de 27 a 40 A, conforme o instante |
| Mestre desligado | pontes desligadas em 161 ms |
| Freada de 3000 rpm com volante e resistor | 0,42 s, VBUS até 30,5 V |
| A mesma freada sem resistor | ainda a 1532 rpm após 9 s, VBUS até 31,8 V |
| 28 V na entrada, com os 3,3 V em 3,16 ou 3,41 V | VBUS lido com erro de até 0,02 V |
| 28 V com todas as tolerâncias somadas | lê 29,1 V, liga e o freio solta depois da freada |
| Núcleo parado pelo depurador a 1500 rpm | corrente zero em até 3 ms; ao continuar, volta a girar |

Para repetir, abra o console do navegador na página e execute `rodarCenarios()`. Leva cerca de 50 s.

## Erros do firmware que a simulação mostrou

Todos corrigidos no firmware, não no modelo:

- o limite de 8 A na entrada oscilava e fazia o VBUS variar mais de 2 V;
- sem encoder, o módulo continuava anunciando no CAN uma velocidade que não existia, e quem o seguisse giraria atrás dela;
- quem seguia outro módulo usava a posição recebida sem compensar o atraso da mensagem;
- a redução por temperatura era ignorada quando o mestre pedia um limite menor de corrente.

Outros foram achados na leitura do código e ganharam um cenário ou aviso no modelo: o depurador era desligado na partida, VBUS e corrente supunham exatos 3,3 V, o cache não era limpo depois de apagar a flash e o PWM seguia com o núcleo parado.

## Limites

O firmware é o real. O processador tem a duração das instruções estimada. A ponte, o motor e a fonte usam tensão média, em passos de um quarto do período do PWM ou menos: não há ondulação de chaveamento, ruído elétrico, aquecimento nem saturação do motor. O motor é um exemplo. O mestre é um programa da página, não faz parte do projeto. **A simulação não substitui o teste em bancada.**

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| [simulador.html](simulador.html) | página pronta, com tudo embutido |
| [fonte/nucleo.js](fonte/nucleo.js) | processador: traduz as instruções do Cortex-M4 em blocos |
| [fonte/placa.js](fonte/placa.js) | periféricos, DRV8323, encoder, ponte, motor e fonte |
| [fonte/rede.js](fonte/rede.js) | cabo CAN, mestre e os dois módulos |
| [fonte/tela.js](fonte/tela.js), [fonte/pagina.html](fonte/pagina.html) | tela |
| [fonte/cenarios.js](fonte/cenarios.js) | cenários automáticos |
| [fonte/foc.bin](fonte/foc.bin) | firmware compilado |
| [fonte/montar.py](fonte/montar.py) | gera a página: `python montar.py foc.bin` |
