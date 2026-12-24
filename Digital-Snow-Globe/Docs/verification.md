# Verificação

Tudo aqui foi feito no computador. **Nada foi montado nem medido.**

## Esquemático

| Conferência | Resultado |
|---|---|
| ERC do Altium | 0 fatais, 0 erros, 11 avisos |
| Netlist do Altium contra tabela escrita das pinagens dos datasheets | 559 pinos de 210 peças, 0 divergências |
| Folhas vistas em PDF gerado pelo Altium | as 5 |

Os 11 avisos do ERC são do mesmo tipo: um pino IO do microcontrolador ligado a um port ou pino de sentido definido. O tipo do pino está certo e o aviso é aceito.

Não houve simulação elétrica do circuito (SPICE).

## Placa

DRC do Altium com 0 violações. Conectividade, curtos, folgas, furos, plano e serigrafia foram medidos por script só com os Gerbers e a furação, com os resultados em [pcb.md](pcb.md).

Não foram feitos: simulação térmica ou de emissão, nem revisão dos Gerbers por um fabricante.

## Firmware e simulação

| Conferência | Resultado |
|---|---|
| Compilação com avisos tratados como erro | 0 avisos; 10 KB de flash e 3,5 KB de RAM |
| Testes da lógica, no código do Cortex-M0+ em um interpretador | 2.940 verificações, 0 falhas |
| Cenários automáticos com o binário real | 34 de 34 |
| Corrente dos LEDs em 5 minutos de uso | até 46,6 mA; limite de projeto de 50 mA |
| Volta mais longa do laço principal | 48 ms em uso; com o globo desligado no USB, uma volta a cada 100 ms, de propósito; o watchdog atua em 2 s |
| Pilha usada | 608 bytes dos 2 KB reservados |

O simulador modela a placa a partir dos mesmos datasheets usados no firmware. Um erro de leitura desses documentos apareceria nos dois lados e passaria sem ser visto.

Os testes da pasta `Firmware/tests` ainda não foram compilados com um compilador de computador.

## Caixa

213 volumes da placa e dos componentes soltos comparados com as peças da caixa em 12.167 pares, sem colisão, incluindo o caminho de montagem, o giro da cúpula, o curso do botão e o plugue USB. Malhas dos STL fechadas. Nada foi impresso.

## A medir no primeiro protótipo

- corrente de carga e temperatura do carregador;
- corrente dormindo, que é a conta com mais parcelas pequenas;
- sentido dos eixos do sensor, com a placa na mão;
- brilho, conforto visual no escuro e uniformidade entre LEDs;
- volume e timbre do alto-falante dentro da base.
