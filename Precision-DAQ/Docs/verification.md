# Verificação

Tudo aqui foi feito no computador. **Nada foi montado nem medido.**

## Esquemático

| Conferência | Resultado |
|---|---|
| ERC do Altium | 0 fatais, 0 erros, 9 avisos |
| check_schematic, 5 folhas | 0 apontamentos |
| Netlist do Altium contra tabela escrita das pinagens dos datasheets | 89 redes, 317 pinos, 0 divergências |
| Folhas vistas em PDF gerado pelo Altium | as 5 |

Os 9 avisos do ERC são do mesmo tipo: um pino IO do microcontrolador ligado a um port ou pino de sentido definido (ADC_CS, ADC_MISO, ADC_MOSI, ADC_SCK, ISO_EN, RS_RX e VIN_SENSE). O tipo do pino está certo e o aviso é aceito.

Não houve simulação elétrica do circuito (SPICE).

## Placa

Resultados em [pcb.md](pcb.md). DRC e netlist foram conferidos no Altium. Conectividade, curtos, folgas, furos, plano e a faixa de isolação foram medidos por script só com os Gerbers e a furação.

O aquecimento da junta fria foi estimado por um modelo simples, descrito em [calculations.md](calculations.md#calor-na-junta-fria).

Não foram feitos: simulação térmica completa, de emissão ou de integridade de sinal; ensaio de tensão na isolação; revisão dos Gerbers por um fabricante.

## Firmware e simulação

| Conferência | Resultado |
|---|---|
| Compilação com avisos tratados como erro | 0 avisos; 24,7 KB de flash e 3,5 KB de RAM |
| Testes da lógica, no código do Cortex-M0+ em um interpretador | 754 verificações, 0 falhas |
| Polinômios dos termopares contra as tabelas do NIST, de 1 em 1 °C | 5.260 pontos; maior diferença de 0,5 µV, que é o arredondamento da tabela |
| PT100 contra a tabela da IEC 60751 | 18 pontos, de −200 a 850 °C; diferença dentro do arredondamento de 0,01 Ω |
| Cenários automáticos com o binário real | 42 de 42 |
| Volta mais longa do laço principal | 30 ms, durante a gravação na flash; o watchdog atua em 2 s |
| Pilha usada | 576 bytes dos 2 KB reservados |

O simulador modela a placa a partir dos mesmos datasheets usados no firmware. Um erro de leitura desses documentos apareceria nos dois lados e passaria sem ser visto. A equação do RTD e os polinômios dos termopares foram escritos de novo no simulador, mas vêm da mesma norma.

Os testes da pasta `Firmware/tests` ainda não foram compilados com um compilador de computador.

## Caixa

119 volumes da placa comparados com as peças da caixa em 1.890 pares, sem colisão. Malhas dos STL fechadas. Nada foi impresso.
