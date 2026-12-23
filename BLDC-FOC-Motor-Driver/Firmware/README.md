# Firmware

Firmware do driver FOC para o STM32G431CBT6, em C11, com acesso direto aos registradores (nomes do CMSIS) e sem HAL.

> **Não foi testado em placa.** A placa não foi fabricada. O código compila sem avisos, a lógica pura passou nos testes e o binário rodou no [simulador](../Simula%C3%A7%C3%A3o), mas nenhum periférico real foi exercitado.

## O que faz

- Controla o motor por FOC: mede as correntes 30 mil vezes por segundo e corrige a tensão 15 mil vezes por segundo.
- Aceita comandos de torque, velocidade ou posição pelo CAN.
- Pode **seguir outro módulo direto pelo cabo**, sem o mestre repassar a posição.
- Descobre sozinho o sentido e o ângulo zero do encoder na primeira vez que liga, e guarda o resultado na flash.
- Limita a corrente de fase, a de entrada e a frenagem, e comanda o resistor de freio.
- Desliga a ponte em qualquer falha. **Nada religa sozinho**: o mestre precisa mandar desligar e limpar a falha, e só depois ligar.

## Antes de ligar um motor

Os parâmetros em `Inc/params.h` são de um **motor de exemplo**: 24 V, 4 pares de polos, 0,2 Ω, 0,25 mH e 7,6 mWb por fase. Troque pelos do seu motor e ajuste os ganhos de velocidade para a sua inércia.

Na primeira vez, o eixo gira cerca de um quarto de volta para o alinhamento. Deixe-o livre.

## Limites

| Grandeza | Valor |
|---|---|
| Corrente de fase, pico | 10 A contínuos; até 20 A por 2 s, depois 9,5 A |
| Desligamento por corrente | 25 A pelo programa; 26 A por comparador, sem passar pelo programa (24,9 a 26,9 A conforme os 3,3 V) |
| Corrente de entrada | 8 A, estimada pela potência entregue ao motor |
| Tensão para ligar | 10 a 29,2 V medidos, para aceitar 28 V reais com qualquer tolerância |
| Desligamento por tensão | abaixo de 9 V ou acima de 34 V |
| Freio | liga em 29,7 V e desliga em 29,2 V; 25 W em média, para resistor de 10 Ω |
| Frenagem do motor | reduzida de 30 a 31 V |
| Temperatura da placa | reduz a corrente de 80 a 100 °C e desliga em 100 °C |

O comparador de corrente vê só a corrente que sai da placa pela fase. O outro sentido depende da medida por programa e da proteção do DRV8323.

## Falhas

O número da falha aparece no CAN e no console.

| Bit | Valor | Causa |
|---|---|---|
| 0 | 1 | nFAULT do DRV8323 |
| 1 | 2 | sobrecorrente |
| 2 | 4 | tensão baixa |
| 3 | 8 | tensão alta |
| 4 | 16 | encoder sem leitura válida ou ímã ausente |
| 5 | 32 | 200 ms sem comando pelo CAN |
| 6 | 64 | temperatura alta ou sensor solto |
| 7 | 128 | o DRV8323 não aceitou a configuração |
| 8 | 256 | motor travado por 1,5 s |
| 9 | 512 | a soma das três correntes não dá zero |
| 10 | 1024 | 50 ms sem ouvir o módulo seguido |
| 11 | 2048 | alinhamento do encoder sem sucesso |
| 12 | 4096 | o cristal não partiu |

## CAN

CAN clássico a 500 kbit/s, identificador de 11 bits, byte baixo primeiro. `N` é o número do módulo, de 1 a 63 (1 de fábrica).

| Identificador | Sentido | Conteúdo dos 8 bytes |
|---|---|---|
| 0x100 + N | para o módulo | byte 0: bit 0 liga, bit 1 limpa a falha; byte 1: modo; 2 e 3: corrente máxima em 0,01 A; 4 a 7: valor pedido |
| 0x100 | para todos | o mesmo, mas só é aceito para desligar |
| 0x180 + N | do módulo, a cada 5 ms | 0 a 3: posição, 16384 por volta; 4 e 5: rpm; 6 e 7: Iq em 0,01 A |
| 0x280 + N | do módulo, a cada 50 ms | 0: estado e avisos; 1: modo; 2 e 3: falhas; 4 e 5: VBUS em 10 mV; 6: temperatura em °C; 7: corrente de entrada em 0,1 A |

| Modo | Valor pedido |
|---|---|
| 1, torque | corrente em mA |
| 2, velocidade | décimos de rpm |
| 3, posição | 16384 por volta, na mesma conta da mensagem 0x180 |
| 4, seguir | número do módulo a seguir |

- **Estados:** 0 partida, 1 pronto, 2 alinhando, 3 girando, 4 falha.
- **Avisos no byte 0:** 0x10 freio ligado, 0x20 freio bloqueado pelo limite de energia, 0x40 encoder alinhado, 0x80 pico de corrente esgotado.
- O mestre precisa repetir o comando a cada 200 ms no máximo, inclusive para quem está seguindo outro módulo.
- Depois do reset, o módulo ignora "ligar" até receber um "desligar".
- Sem encoder válido, o módulo para de enviar a mensagem de movimento. Quem o segue desliga em 50 ms.

## Console

J6, 115200 bit/s, 8N1, 3,3 V. Mostra o estado a cada 0,5 s e aceita:

| Comando | Efeito |
|---|---|
| `no 5` | grava o número do módulo e reinicia |
| `alinhar` | apaga o alinhamento; o próximo "ligar" refaz |
| `driver` | mostra os registradores de falha do DRV8323 |

Os três só funcionam com o motor desligado.

## LEDs

| LED | Indicação |
|---|---|
| RUN | pisca com o programa rodando; mais rápido com o motor ligado |
| FAULT | aceso em falha |

## Compilar

Precisa de `arm-none-eabi-gcc`, CMake e Ninja no PATH. Compilado com a versão 14.2.

```
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

Com `-Os`, usa 13,3 KB dos 128 KB de flash e 3 KB de RAM.

## Gravar por SWD

Ligue um ST-Link ao J5, com a placa alimentada e **o motor desconectado**, e use o OpenOCD:

```
openocd -f interface/stlink.cfg -f target/stm32g4x.cfg -c "program build/foc.elf verify reset exit"
```

## Organização

| Arquivo | Conteúdo |
|---|---|
| `Inc/board.h`, `params.h` | pinos; limites e parâmetros do motor |
| `Src/main.c` | partida, interrupção de controle e laço principal |
| `Src/system.c` | relógio, base de tempo e watchdog |
| `Src/bridge.c` | PWM, ADC, comparadores e parada da ponte |
| `Src/drv8323.c`, `encoder.c`, `can.c`, `console.c`, `settings.c` | periféricos e configuração na flash |
| `Src/foc.c` | transformadas, controladores e estimador de velocidade |
| `Src/drive.c`, `limits.c` | estados, malhas, falhas e limites |
| `Src/can_protocol.c` | mensagens |
| `Inc/registers.h` | combinações de bits sem nome próprio no cabeçalho da ST |
| `Drivers/CMSIS/` | cabeçalhos da ST e da Arm |
| `tests/` | testes da lógica que não depende do hardware |

## Testes

`tests/` cobre transformadas, PWM, controladores, estimador, limites, freio, estados, falhas, mensagens e a virada da contagem de posição: 1.357 verificações. Com um compilador para o computador:

```
cmake -S tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests
```

Esse caminho ainda não foi executado. As verificações passaram com o código compilado para o Cortex-M4 e executado em um interpretador de instruções, que não simula periféricos nesse teste.

## Pinagem

Funções alternativas da tabela 13 do datasheet DS12589.

| Pino | Rede | Função | AF |
|---|---|---|---|
| PA0 | IA | ADC1_IN1 e COMP3 | analógica |
| PA1 | IB | ADC2_IN2 e COMP1 | analógica |
| PA3 | IC | ADC1_IN4 e COMP2 | analógica |
| PA2 | VBUS | ADC1_IN3 | analógica |
| PB0 | temperatura | ADC1_IN15 | analógica |
| (interno) | VREFINT | ADC1_IN18, mede VDDA | |
| PA8, PA9, PA10 | INHA, INHB, INHC | TIM1_CH1 a CH3 | AF6 |
| PB13, PB14, PB15 | INLA, INLB, INLC | TIM1_CH1N a CH3N | AF6, AF6, AF4 |
| PB12 | nFAULT | TIM1_BKIN | AF6 |
| PA4 | ENC_CS | GPIO | |
| PA5, PA6, PA7 | ENC_SCK, MISO, MOSI | SPI1 | AF5 |
| PB1 | EXT_CS | GPIO, sempre em 1 | |
| PA15 | DRV_CS | GPIO | |
| PB3, PB4, PB5 | DRV_SCK, MISO, MOSI | SPI3 | AF6 |
| PB2 | ENABLE do DRV8323 | GPIO | |
| PC13 | CAL do DRV8323 | GPIO | |
| PB9 | BRAKE | GPIO, 1 liga o resistor | |
| PA11, PA12 | CAN_RX, CAN_TX | FDCAN1 | AF9 |
| PB7 | CAN_STB | GPIO, 1 = espera | |
| PB10, PB11 | UART_TX, UART_RX | USART3 | AF7 |
| PC14, PC15 | LEDs RUN e FAULT | GPIO, acendem em 0 | |

## Cuidados

- **Ordem de partida:** a ponte só é liberada depois de o firmware gravar e reler os registradores do DRV8323. Ele volta aos valores de fábrica sempre que ENABLE vai a zero.
- **Desligamento:** nFAULT e os comparadores cortam o PWM no próprio temporizador, com o programa parado ou não.
- **Medidas com VDDA variável:** a cada 1 ms o firmware lê a referência interna do STM32 e corrige as escalas de tensão e de corrente.
- **Depurador:** parar o núcleo congela o TIM1 e o watchdog. Segundo o RM0440 (29.3.34), as saídas são desligadas como se MOE fosse a zero e, com OSSI em 1, ficam em nível baixo: os seis MOSFETs abrem e o eixo gira solto. **Ao continuar, o motor volta a ser acionado na hora**; para evitar isso, mande desligar antes de parar. O pino do freio fica como estava: se o resistor estava ligado, continua ligado. Desligue a alimentação ou continue logo.
- **PB4** tem pull-down de UCPD no reset. O firmware o desliga antes de usar o SPI3.
- **Trocou o motor, o ímã ou a posição da placa:** use `alinhar` no console.

## Limitações

- A configuração dos periféricos foi escrita a partir do manual RM0440, e o simulador também. Um erro de leitura do manual pode não aparecer nele.
- Só CAN clássico. O transceptor aceita CAN FD, mas o firmware não usa. Quadros FD no cabo geram erro.
- Dois módulos com o mesmo número não são detectados.
- O encoder externo do J7 não é usado.
- Não há enfraquecimento de campo: a velocidade máxima é a que a tensão permite, cerca de 3900 rpm no motor de exemplo a 24 V.
- A posição recomeça do ângulo do encoder a cada reset: as voltas não são guardadas.
- A posição tem 32 bits e dá a volta depois de 131.072 voltas, 44 min a 3000 rpm. Os modos posição e seguir atravessam a virada, mas o alvo é sempre alcançado pelo caminho mais curto na contagem.
- Se o cristal não partir, a ponte fica desligada, o CAN não é iniciado e só o console funciona.
