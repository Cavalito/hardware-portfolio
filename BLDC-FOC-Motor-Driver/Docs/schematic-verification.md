# Verificação

## Esquemático (2026-12-23, segunda revisão)

| Conferência | Resultado |
|---|---|
| Compilação / ERC do Altium | 0 erros, 0 fatais, 29 avisos |
| check_schematic (6 folhas) | 2 apontamentos de estilo no rótulo OSC_OUT, horizontal na ponta de um fio vertical; na vertical ele encosta em outro fio, então ficou assim |
| check_hierarchy | 0 apontamentos |
| Netlist do Altium contra a do gerador | mesma partição de pinos, 105 redes, 131 componentes |
| Netlist contra tabela escrita das pinagens dos datasheets | 405 pinos, 0 divergências |
| Códigos do fabricante, esquemático contra BOM | 131 componentes, 0 divergências |
| Componentes sem footprint | nenhum |
| Folhas vistas em PDF gerado pelo Altium | as 6 |

Mudanças em relação à primeira versão: LEDs de estado invertidos, R30 a R33 nas linhas do encoder, R34 e R35 na UART, C45 no comparador do freio, TLV3012B, shunt Vishay e capacitores de linha ativa. A placa já inclui todas.

### Avisos do ERC

- 26 "possible connection problems": os pinos do STM32 são do tipo IO e se ligam a ports de entrada ou saída (e, em CAN_RX e ENC_MISO, a um pino de saída).
- 3 "no driving source": redes formadas só por passivos e entradas (divisor do comparador, referência do TLV3012, nó OU do freio).

### O que não foi conferido

- Ganho, VDS, IDRIVE e tempo morto são configurações de firmware: não existem no esquemático.
- Nada foi montado. Não houve simulação elétrica do circuito (SPICE).

## Placa (2026-12-23)

Resultados em [pcb.md](pcb.md). DRC, netlist, trilhas, serigrafia e posição foram conferidos no Altium; conectividade, curtos, folgas, furos, plano de GND e larguras foram medidos por script só com os Gerbers e a furação.

Não foram feitos: simulação térmica, de EMI ou de integridade de sinal; revisão dos Gerbers por um fabricante; qualquer ensaio.

## Firmware e simulação (2026-12-23)

| Conferência | Resultado |
|---|---|
| Compilação com avisos tratados como erro | 0 avisos; 13,3 KB de flash e 3 KB de RAM |
| Endereços e bits de um cabeçalho transcrito do RM0440 contra os oficiais da ST e da Arm | 356 comparados pelo nome e 13 pelo valor, 0 divergências; o firmware usa os oficiais |
| Testes da lógica, no código do Cortex-M4 em um interpretador | 1.357 verificações, 0 falhas |
| Cenários automáticos com o binário real | 49 de 49 |
| Interrupção de controle mais longa | cerca de 11,5 µs estimados, de 33,3 µs disponíveis |
| Pilha usada | 472 bytes |

O simulador modela a placa a partir dos mesmos datasheets e do mesmo manual usados no firmware. Um erro de leitura desses documentos apareceria nos dois lados e passaria sem ser visto.

### Registradores que não começam em zero

Escritas inteiras foram comparadas com os valores de reset do RM0440:

| Registrador | Reset | O que o firmware faz |
|---|---|---|
| FLASH_ACR | 0x0004 0601 | altera só os campos necessários; DBG_SWEN continua em 1 |
| PWR_CR3, PWR_CR5, RCC_CR | 0x8000, 0x0100, 0x0500 | altera só os bits necessários |
| RCC_PLLCFGR, RCC_CFGR | 0x1000, 0x5 | escreve inteiro: multiplicador e fonte do relógio são os do projeto |
| ADC_CR | 0x2000 0000 | zera DEEPPWD de propósito, para ligar o ADC |
| ADC_CFGR | 0x8000 0000 | escreve inteiro e mantém JQDIS |
| SPI_CR2 | 0x0700 | escreve inteiro: quadro de 16 bits |
| TIM1_ARR, TIM1_AF1 | 0xFFFF, 0x1 | escreve inteiro e mantém BKINE |
| FDCAN_CCCR | 0x1 | escreve INIT, o mesmo valor |
| FLASH_CR | 0xC000 0000 | escreve depois de destravar; volta a travar no fim |
| DBGMCU | 0 | altera só os bits necessários |

O simulador começa com esses valores, no caso dos registradores que o modelo usa, e avisa se DBG_SWEN for a zero. Com a versão anterior do firmware ele acusa o defeito.

O modelo não reproduz a sessão do ST-Link nem o desligamento das saídas dentro do TIM1: segue o texto do manual.

## Caixa (2026-12-23)

144 volumes comparados em 4.069 pares, sem colisão. Nada foi impresso.
