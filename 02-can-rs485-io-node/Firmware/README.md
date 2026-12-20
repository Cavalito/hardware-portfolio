# Firmware

Firmware do nó de E/S para o STM32G0B1CBT6, em C11, com acesso direto aos registradores (CMSIS) e sem HAL. A placa de referência é a REV B (`Hardware/NoIO_V2.PcbDoc`).

> **Não foi testado em placa.** A placa não foi fabricada. O código compila sem avisos e a lógica pura passou nos testes descritos abaixo, mas nenhum periférico foi exercitado.

## O que faz

- Lê as 4 entradas, com filtro de 5 ms, e comanda as 4 saídas por Modbus RTU (RS-485) ou por CAN.
- Mede a tensão de entrada, corrigida pela referência interna do microcontrolador.
- Desliga as saídas quando:
  - o DRV8803 indica falha (por interrupção, antes de o laço principal rodar);
  - a entrada cai abaixo de 8,4 V (volta a permitir em 8,8 V) ou a medida falha;
  - passa o tempo limite sem mensagem válida (2 s de fábrica);
  - há reset, travamento (watchdog de cerca de 0,5 s), exceção do processador ou parada do cristal.
- Depois de um bloqueio, **nada religa sozinho**: é preciso um comando novo. A falha do DRV8803 fica memorizada até o mestre mandar desligar tudo.
- Mostra o estado em texto no J3, a cada segundo.

## Chave DIP

Chave fechada (ON) vale 1. A leitura é feita só na partida. O texto "ON=0" na placa indica o nível elétrico do pino (chave fechada liga o pino ao GND); o firmware inverte essa leitura.

| Posições | Função | Aberta | Fechada |
|---|---|---|---|
| 1 a 6 | endereço, com a posição 1 valendo 1 e a 6 valendo 32 | | |
| 7 | taxa | 19200 bit/s (Modbus) ou 250 kbit/s (CAN) | 115200 bit/s (Modbus) ou 500 kbit/s (CAN) |
| 8 | protocolo | Modbus RTU | CAN |

Endereços válidos: 1 a 63. Com endereço 0, o nó não usa nenhum barramento e mantém as saídas desligadas.

## Modbus RTU

8 bits de dados, paridade par, 1 bit de parada. O fim do quadro é o silêncio de 3,5 caracteres (1,75 ms em 115200 bit/s). Os endereços abaixo começam em 0, como aparecem no quadro.

| Tipo | Endereço | Conteúdo | Funções |
|---|---|---|---|
| Bobinas | 0 a 3 | comando de DO1 a DO4 | 01, 05, 0F |
| Entradas discretas | 0 a 3 | DI1 a DI4 | 02 |
| Entradas discretas | 4 a 7 | saídas de fato ligadas, DO1 a DO4 | 02 |
| Registradores de entrada | 0 | tensão de entrada, em 10 mV | 04 |
| | 1 | entradas, bits 0 a 3 | 04 |
| | 2 | saídas ligadas, bits 0 a 3 | 04 |
| | 3 | estado (tabela abaixo) | 04 |
| | 4 | número de falhas do DRV8803 | 04 |
| | 5 e 6 | segundos ligado, parte alta e parte baixa | 04 |
| | 7 | versão (0x0100 = 1.0) | 04 |
| Registradores de escrita | 0 | comando das saídas, bits 0 a 3 | 03, 06, 10 |
| | 1 | tempo limite, de 100 a 60000 ms; volta a 2000 no reset | 03, 06, 10 |

- **Exceções:** 01 função desconhecida, 02 endereço, 03 valor ou tamanho, 04 saídas bloqueadas por falha ou tensão baixa.
- **Broadcast** (endereço 0): as escritas são executadas, sem resposta.
- Qualquer pedido válido para o nó, inclusive de leitura, renova o tempo limite.

Exemplo, ligar DO1 no endereço 1: `01 05 00 00 FF 00 8C 3A`.

### Bits de estado

| Bit | Significado |
|---|---|
| 0 | falha do DRV8803 memorizada |
| 1 | tensão de entrada baixa ou medida inválida |
| 2 | tempo limite de comunicação |
| 3 | endereço 0 na chave |
| 4 | o cristal não partiu |
| 5 | CAN em bus-off |
| 6 | a última partida veio do watchdog |

## CAN

CAN clássico, identificador de 11 bits. Com o relógio de 64 MHz, o bit tem 32 tq, amostra em 87,5 % e SJW de 4 tq. `N` é o endereço do nó.

| Identificador | Sentido | Tamanho | Conteúdo |
|---|---|---|---|
| 0x100 + N | para o nó | 2 | byte 0: valor das saídas; byte 1: máscara dos canais a mudar |
| 0x100 | para todos | 2 | o mesmo |
| 0x180 + N | do nó | 6 | entradas, saídas ligadas, estado, falhas (8 bits baixos), tensão em 10 mV (byte baixo primeiro) |
| 0x700 + N | do nó | 8 | 1 se as saídas estão permitidas, estado, versão (2 bytes), segundos ligado (byte baixo primeiro) |

- O estado sai quando algo muda, com 5 ms ou mais entre mensagens, e a cada 500 ms. O heartbeat sai a cada 1 s.
- Máscara 0 não muda nada e só renova o tempo limite. Um comando com tamanho ou bits inválidos é ignorado.
- Um comando recusado por bloqueio não tem resposta própria: confira as saídas na mensagem de estado.
- Após um bus-off, o nó espera 1 s e tenta voltar.

## LEDs

| LED | Indicação |
|---|---|
| RUN | pisca a cada segundo com o programa rodando |
| ERR | aceso se algum dos bits 0 a 5 do estado está ativo, inclusive sem comunicação |
| COM | pisca a cada mensagem válida |

## Compilar

Precisa de `arm-none-eabi-gcc`, CMake e Ninja no PATH. Compilado com a versão 14.2.

```
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

Uso com `-Os`: cerca de 7,3 KB dos 128 KB de flash e 3,2 KB de RAM, dos quais 2 KB são reserva para a pilha.

## Gravar por SWD

Ligue um ST-Link ao J2, com a placa alimentada, e use o OpenOCD:

```
openocd -f interface/stlink.cfg -f target/stm32g0x.cfg -c "program build/noio.elf verify reset exit"
```

O J3 traz o texto de diagnóstico em 115200 bit/s, 8N1, nível de 3,3 V.

## Organização

| Arquivo | Conteúdo |
|---|---|
| `Inc/board.h` | todos os pinos |
| `Src/main.c` | partida e laço principal |
| `Src/system.c` | relógio, base de tempo, watchdog e parada segura |
| `Src/io.c`, `adc.c`, `rs485.c`, `can.c`, `console.c` | periféricos |
| `Src/node.c` | regras das saídas, filtro das entradas e bloqueios |
| `Src/modbus.c`, `can_protocol.c`, `config.c`, `measure.c` | protocolos, chave DIP e conversão |
| `tests/` | testes da lógica que não depende do hardware |

## Testes

`tests/` cobre a chave DIP, a conversão da tensão, o filtro, os bloqueios, o Modbus e o CAN: 98 verificações. Com um compilador para o computador:

```
cmake -S tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests
```

Esse caminho ainda não foi executado. As 98 verificações passaram com o código compilado para o Cortex-M0+ e executado em um interpretador de instruções no computador, que não simula periféricos.

## Pinagem

As funções alternativas vêm das tabelas 13 a 17 do datasheet DS13560.

| Pino | Porta | Rede | Função | AF | Configuração |
|---|---|---|---|---|---|
| 11 | PA0 | VIN_SENSE | ADC1_IN0 | analógica | VIN = leitura × 19 |
| 12 | PA1 | RS485_DE | USART2_RTS_DE | AF1 | DE por hardware, ativo em 1 |
| 13 | PA2 | RS485_TX | USART2_TX | AF1 | |
| 14 | PA3 | RS485_RX | USART2_RX | AF1 | pull-up interno: RX fica solto com DE = 1 |
| 15 | PA4 | LED_RUN | GPIO | saída | ativo em 1 |
| 16 | PA5 | LED_ERR | GPIO | saída | ativo em 1 |
| 17 | PA6 | LED_COM | GPIO | saída | ativo em 1 |
| 30 | PC6 | DO1 | TIM3_CH1 ou GPIO | AF1 | ativo em 1 |
| 31 | PC7 | DO2 | TIM3_CH2 ou GPIO | AF1 | ativo em 1 |
| 19 | PB0 | DO3 | TIM3_CH3 ou GPIO | AF1 | ativo em 1 |
| 20 | PB1 | DO4 | TIM3_CH4 ou GPIO | AF1 | ativo em 1 |
| 26 | PB14 | DO_EN_N | GPIO | saída | 0 habilita as saídas |
| 21 | PB2 | DO_FAULT_N | GPIO, EXTI2 | entrada | 0 indica falha; pull-up externo |
| 22 | PB10 | DI1_N | GPIO, EXTI10 | entrada | 0 = entrada ligada; pull-up externo |
| 23 | PB11 | DI2_N | GPIO, EXTI11 | entrada | idem |
| 24 | PB12 | DI3_N | GPIO, EXTI12 | entrada | idem |
| 25 | PB13 | DI4_N | GPIO, EXTI13 | entrada | idem |
| 47 | PB8 | CAN_RX | FDCAN1_RX | AF3 | |
| 48 | PB9 | CAN_TX | FDCAN1_TX | AF3 | |
| 1 | PC13 | CAN_STB | GPIO | saída lenta | 1 = standby; 0 = normal |
| 37 | PA15 | ADDR0 | GPIO | entrada, pull-up | posição 1 da DIP, bit 0 do endereço |
| 42 | PB3 | ADDR1 | GPIO | entrada, pull-up | posição 2 |
| 43 | PB4 | ADDR2 | GPIO | entrada, pull-up | posição 3 |
| 44 | PB5 | ADDR3 | GPIO | entrada, pull-up | posição 4 |
| 45 | PB6 | ADDR4 | GPIO | entrada, pull-up | posição 5 |
| 46 | PB7 | ADDR5 | GPIO | entrada, pull-up | posição 6, bit 5 do endereço |
| 39 | PD1 | ADDR6 | GPIO | entrada, pull-up | posição 7, taxa |
| 41 | PD3 | ADDR7 | GPIO | entrada, pull-up | posição 8, protocolo |
| 29 | PA9 | DBG_TX | USART1_TX | AF1 | console em J3 |
| 32 | PA10 | DBG_RX | USART1_RX | AF1 | console em J3, com pull-up interno |
| 35 | PA13 | SWDIO | SWDIO | AF0 | J2 |
| 36 | PA14 | SWCLK | SWCLK e BOOT0 | AF0 | J2 e botão SW2 |
| 8 | PF0 | OSC_IN | HSE | | cristal de 16 MHz |
| 9 | PF1 | OSC_OUT | HSE | | cristal de 16 MHz |
| 10 | PF2 | NRST | reset | | J2 e botão SW1 |

Sem uso: PA7, PA8, PA11, PA12, PB15, PC14, PC15, PD0 e PD2. Ficam analógicos, como saem do reset.

## Cuidados

- **Ordem de partida das saídas:** DO1 a DO4 em 0 e DO_EN_N em 1 antes de virarem saída. O DO_EN_N só vai a 0 quando não há bloqueio, e os canais mudam depois dele.
- **PC13:** fornece corrente muito baixa (3 mA, até 2 MHz). Serve para o STB, que é lento.
- **Botão de boot:** funciona só com o bit de opção `nBOOT_SEL` = 0. De fábrica ele vem em 1 e o pino é ignorado. O firmware não altera os bits de opção.
- **Pull-downs de UCPD:** PA8, PB15, PD0 e PD2 podem ter pull-down após o reset. Por isso não foram usados para sinais.
- **CAN:** o transceptor só sai do standby com o protocolo CAN escolhido.

## Limitações

- As sequências de partida dos periféricos não foram conferidas com o manual de referência RM0444. Foram usados o datasheet, os cabeçalhos CMSIS e, para a RAM de mensagens do FDCAN, o código público da ST.
- Cargas com pico de corrente alto, como lâmpadas ou capacitores, podem disparar a proteção do DRV8803. Não há nova tentativa automática.
- O intervalo de 1,5 caractere dentro de um quadro Modbus não é verificado: só o silêncio final e o CRC.
- O nó não aceita CAN FD. Quadros FD no mesmo barramento geram erro.
- Dois nós CAN com o mesmo endereço não são detectados.
- Se o cristal não partir, o nó usa o oscilador interno: o Modbus funciona e o CAN fica desligado.
- O texto do J3 só informa; não aceita comandos.
- O tempo limite e os contadores não são guardados na memória permanente.
