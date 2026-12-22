# Firmware da fonte USB-C PD

Firmware do STM32G031K8T6 em C11, com acesso direto aos registradores (CMSIS, sem HAL).

> **Não foi testado em placa.** O código compila sem avisos e a lógica sem hardware passou nos testes descritos em [Testes](#testes), mas nenhuma placa foi montada. A referência é a PCB REV B.

## O que faz

- Pede 5, 9, 12, 15 ou 20 V ao carregador pelo CH224K e confere o resultado medindo o VBUS.
- Liga a saída só com a tensão correta e com o corte por sobrecorrente do INA226 programado e conferido.
- Mostra tensão, corrente, potência, limite e estado em um OLED SSD1306 de 128x64.
- Desliga a saída por sobrecorrente, subtensão, sobretensão, corrente ou tensão vinda da carga e perda de medição.
- Aceita comandos por um console serial.

## Uso

| Ação no encoder | Saída desligada | Saída ligada |
|---|---|---|
| Girar | escolhe a tensão | sem efeito |
| Clicar | pede a tensão escolhida; se já é a atual, liga a saída | desliga no aperto |
| Segurar 1 s | ajusta o limite em passos de 0,1 A; clicar confirma | desliga no aperto |

Depois de uma falha, clicar volta a negociar. A saída nunca religa sozinha.

| LED | Significado |
|---|---|
| Estado (PA11) | piscando devagar: negociando; aceso: pronta ou ligada; piscando rápido: falha |
| Saída (PA12) | aceso com a saída ligada |

Console em J3, 115200 8N1, 3,3 V: `ajuda`, `status`, `tensao 5|9|12|15|20`, `limite <mA>`, `liga`, `desliga`, `limpa`. Os comandos seguem as mesmas regras do encoder.

## Proteções

| Condição | Limiar | Tempo |
|---|---|---|
| Corte rápido (ALERT do INA226) | 110 % do limite, no máximo 3,3 A | cerca de 2,7 ms, um ciclo de medição |
| Sobrecorrente | acima do limite | 0,5 s |
| Subtensão na saída | abaixo de 80 %, desfaz em 85 % | 50 ms, após 100 ms de partida |
| Sobretensão na saída | acima de 110 % + 0,1 V, desfaz em 107 % | 15 ms |
| Corrente reversa | abaixo de -0,2 A | 50 ms |
| VBUS fora da faixa (90 % a 110 % + 0,1 V) | com a saída desligada | 100 ms |
| INA226 sem resposta ou sem a programação | | cerca de 50 ms; programação conferida a cada 0,5 s |

O watchdog reinicia o MCU em cerca de 0,5 s se o laço principal parar. Reset, HardFault e exceções não previstas deixam a saída desligada e o pedido em 5 V.

Limites iniciais: 9 V 1,67 A; 12 V 1,5 A; 15 V 1,8 A; 20 V 2,25 A; em 5 V, o valor anunciado no pino CC, que só é aceito depois de 0,5 s estável: o PD 3.0 troca esse anúncio por instantes durante a comunicação. O limite volta ao inicial a cada troca de tensão e não fica gravado.

## Compilar

É preciso ter no PATH o GNU Arm Embedded Toolchain (usado: 14.2), CMake 3.20 ou mais novo e Ninja.

```
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

Saída em `build/`: `usb_pd_bench.elf`, `.hex` e `.bin`. Com `-Os`: 9244 bytes de flash (64 KB) e 2860 bytes de RAM (8 KB), já com 1 KB reservado para a pilha.

## Gravar por SWD

Ligue um ST-LINK em J2 e alimente a placa. Grave antes de encaixar o display: o plugue pode encostar nele.

```
STM32_Programmer_CLI -c port=SWD -w build/usb_pd_bench.hex -v -rst
```

ou

```
openocd -f interface/stlink.cfg -f target/stm32g0x.cfg -c "program build/usb_pd_bench.elf verify reset exit"
```

Na primeira vez, use uma fonte de bancada com limite de corrente e nenhuma carga. Confira o OUT_EN em 0 antes de ligar a saída.

## Organização

| Arquivo | Função |
|---|---|
| `Inc/board.h`, `Src/board.c` | pinos, relógio, saída, interrupção do ALERT, watchdog |
| `Src/supply.c` | máquina de estados e proteções, sem hardware |
| `Src/convert.c`, `Src/text.c` | conversões e texto, sem hardware |
| `Src/cc_filter.c` | corrente anunciada no CC, sem hardware |
| `Src/adc.c`, `Src/i2c.c` | periféricos, com tempo limite em toda espera |
| `Src/ina226.c`, `Src/pd.c`, `Src/ssd1306.c` | INA226, CH224K e display |
| `Src/input.c`, `Src/console.c`, `Src/ui.c` | encoder, console serial, tela e LEDs |
| `startup/`, `linker/`, `cmake/` | partida, mapa de memória e compilador |
| `Drivers/CMSIS/` | cabeçalhos oficiais da Arm e da ST |

## Testes

`tests/test_logic.c` cobre as conversões, o filtro do CC, o texto e a máquina de estados (102 verificações). No computador, com um compilador C nativo:

```
cmake -S tests -B build/tests
cmake --build build/tests
ctest --test-dir build/tests
```

As 102 verificações passaram com o código compilado para Cortex-M0+ e executado em um interpretador de instruções local. Os comandos acima, com compilador nativo, ainda não foram executados. Os módulos que acessam periféricos só foram exercitados na [simulação](../Simula%C3%A7%C3%A3o), com periféricos modelados.

## Pinos

MCU: STM32G031K8T6 (LQFP-32).

| Pino | GPIO | Sinal | Configuração | Observação |
|---|---|---|---|---|
| 7 | PA0 | VBUS_ADC | ADC_IN0 | VBUS / 11 |
| 9 | PA2 | UART_TX | USART2_TX | depuração, J3 |
| 10 | PA3 | UART_RX | USART2_RX | depuração, J3 |
| 11 | PA4 | CC1_ADC | ADC_IN4 | por 47 kΩ: usar amostragem longa |
| 15 | PB0 | CC2_ADC | ADC_IN8 | por 47 kΩ: usar amostragem longa |
| 13 / 14 | PA6 / PA7 | ENC_A / ENC_B | TIM3_CH1 / CH2, modo encoder | filtro RC externo |
| 16 | PB1 | ENC_SW | entrada | ativo em nível baixo |
| 18 | PA8 | OUT_EN | saída push-pull | 1 liga a saída |
| 20 | PC6 | INA_ALERT_N | entrada com interrupção | ativo em nível baixo |
| 22 | PA11 | LED_ST | saída | 1 acende |
| 23 | PA12 | LED_OUT | saída | 1 acende |
| 24 / 25 | PA13 / PA14 | SWDIO / SWCLK | depuração | PA14 também é BOOT0 |
| 26 | PA15 | PD_PG_N | entrada | 0 = tensão negociada |
| 27 | PB3 | PD_CFG1 | **saída em dreno aberto** | nunca push-pull |
| 28 / 29 | PB4 / PB5 | PD_CFG2 / PD_CFG3 | saída push-pull | |
| 30 / 31 | PB6 / PB7 | I2C_SCL / I2C_SDA | I2C1 | INA226 em 0x40, OLED em 0x3C |

Livres: PA1, PA5, PA9, PA10, PB2, PB8, PB9, PC14 e PC15.

## Tensão pedida ao CH224K

| Tensão | CFG1 | CFG2 | CFG3 |
|---|---|---|---|
| 5 V | solto (1) | 0 | 0 |
| 9 V | 0 | 0 | 0 |
| 12 V | 0 | 0 | 1 |
| 15 V | 0 | 1 | 1 |
| 20 V | 0 | 1 | 0 |

Ajuste CFG2 e CFG3 **antes** de baixar CFG1. Ao trocar de tensão, solte CFG1 primeiro (volta a 5 V).

## Regras de segurança

1. Trocar de tensão só com a saída desligada.
2. Ligar a saída só se o VBUS medido bater com o pedido. Com carregador sem PD, o VBUS continua em 5 V.
3. Configurar o INA226 **antes** de ligar a saída: alerta de sobretensão no shunt (SOL) e **trava ligada (LEN = 1)**. Para 3,3 A o limite é 33 mV, ou 13200 no registrador (2,5 µV por bit). Sem essa configuração não existe corte por sobrecorrente. Sem a trava, a saída religa sozinha assim que a corrente cai e fica oscilando.
4. Ao receber o ALERT: baixar OUT_EN primeiro e só depois ler o registrador que solta a trava.
5. Limite de corrente: em 5 V, usar a tensão no pino CC (indica 0,5, 1,5 ou 3 A). Em PD, o CH224K não informa a corrente do carregador. Valores iniciais sugeridos: 9 V 1,67 A; 15 V 1,8 A; 20 V 2,25 A. O usuário pode subir até 3 A conforme a etiqueta do carregador. Os 12 V não são um nível padrão do PD atual e muitos carregadores não os oferecem.
6. O botão BOOT só funciona depois de gravar nBOOT_SEL = 0 nos option bytes. Com a flash vazia, o CI já entra no bootloader.

## Limitações

Verificado nos datasheets listados em `Datasheets/`: funções alternativas e canais de ADC dos pinos, calibração da referência interna, registradores do INA226, endereços I2C, tabela CFG do CH224K e passos do encoder.

Não confirmado, conferir na primeira placa:

- O manual de referência do STM32G0 (RM0444) não está entre os documentos listados. As sequências de ADC, I2C, TIM3, USART e IWDG usam os nomes do cabeçalho oficial, mas não foram conferidas com o manual. Isso inclui o canal 13 da referência interna.
- O comando 8Dh/14h, que liga o conversor de tensão do display, não aparece no datasheet do SSD1306 listado. Sem ele, a maioria dos módulos fica apagada.
- A orientação da imagem no display e o sentido do encoder podem sair invertidos. Ajuste `0xA1, 0xC8` em `ssd1306.c` e `DIRECTION` em `input.c`.
- Os limiares do pino CC (0,66 e 1,23 V) são os da especificação USB Type-C, que não está entre os documentos listados.
- O CH224K não especifica o tempo entre CFG2/CFG3 e CFG1. Foram usados 20 ms.

Do projeto:

- O CH224K não informa a corrente do carregador. Confira a etiqueta antes de subir o limite.
- Não há partida suave. Cargas com muita capacitância podem acionar o corte ao ligar.
- O corte rápido leva cerca de 2,7 ms. Em um curto franco, a fonte depende também da proteção do carregador e do fusível.
- O limite de corrente desliga a saída; não há modo de corrente constante.
- Muitos carregadores não oferecem 12 V. Nesse caso a fonte mostra "SEM NEGOCIACAO" e volta a 5 V.
