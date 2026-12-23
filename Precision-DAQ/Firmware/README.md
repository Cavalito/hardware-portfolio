# Firmware

Firmware da placa de aquisição para o STM32G031K8T6, em C11, com acesso direto aos registradores (CMSIS) e sem HAL.

> **Não foi testado em placa.** A placa não foi fabricada. O código compila sem avisos, a lógica passou nos testes abaixo e o binário rodou na [simulação](../Simula%C3%A7%C3%A3o/README.md). Nada disso substitui a bancada.

## O que faz

- Mede um RTD (PT100 ou PT1000), um termopar (K, J, T ou N) e dois laços de 4-20 mA com o ADS124S08.
- Mede a temperatura do borne e compensa a junta fria do termopar.
- Procura fio solto, curto e sobrecarga em cada varredura. **Canal com defeito não publica temperatura**: o valor vira NaN e o estado diz o motivo.
- Mede as tensões da própria placa e avisa se saírem da faixa.
- Responde por Modbus RTU no RS-485.
- Guarda configuração e calibração na flash, em duas cópias.
- Se o conversor parar de responder, desliga e religa a alimentação isolada e tenta de novo.

Uma varredura com tudo ligado leva 720 ms.

## Contas

| Sensor | Método | Faixa |
|---|---|---|
| PT100 | equação da IEC 60751; abaixo de 0 °C, por aproximações sucessivas | −200 a 850 °C |
| PT1000 | a mesma | −200 a 600 °C |
| Termopares | polinômios da ITS-90 (NIST SRD 60), invertidos por aproximações sucessivas | K −200 a 1372, J −200 a 1200, T −200 a 400, N −200 a 1300 °C |
| 4-20 mA | tensão sobre 49,9 Ω | 0 a 50 mA |

O RTD é ratiométrico: a mesma corrente passa pelo sensor e pelo resistor de 4,02 kΩ que serve de referência, então o valor exato da corrente não importa.

## Diagnóstico

| Defeito | Como aparece |
|---|---|
| Qualquer um dos 4 fios do RTD solto | 3, aberto |
| RTD em curto | 4 |
| Termopar solto | 3, aberto |
| Sensor de junta fria com defeito | 8 no termopar; os outros canais seguem |
| Laço abaixo de 1 mA | 3, aberto |
| Laço abaixo de 3,6 mA ou acima de 21 mA | 5 ou 6 (limites da NAMUR NE 43) |
| Laço acima de 30 mA | 7; o circuito limita perto de 37 mA |

- Um salto de cerca de 5 °C ou mais espera a leitura seguinte antes de sair. É o que impede um mau contato rápido de virar temperatura falsa. O preço é uma varredura de atraso nas subidas bruscas.
- **Termopar em curto não é detectável.** Ele passa a indicar a temperatura do ponto em curto.

## Modbus RTU

19200 bit/s de fábrica, 8 bits, paridade par, 1 parada, endereço 1. Funções 03, 04, 06 e 16. Sem broadcast. Os endereços começam em 0. Números com vírgula são float IEEE 754 em dois registradores, com a parte alta primeiro.

### Registradores de entrada (função 04)

| Endereço | Conteúdo |
|---|---|
| 0 | avisos (tabela abaixo) |
| 1 a 5 | estado de RTD, termopar, laço 1, laço 2 e junta fria |
| 6, 8 | temperatura do RTD e do termopar, float em °C |
| 10, 12 | corrente dos laços 1 e 2, float em mA |
| 14 | temperatura do borne, float em °C |
| 16 | resistência do RTD, float em Ω |
| 18 | tensão do termopar, float em mV |
| 20 | tensão de entrada, em 10 mV, depois do diodo |
| 21, 22 | tensões isoladas AVDD e DVDD, em mV |
| 23 | temperatura do conversor, em 0,1 °C |
| 24 | número de varreduras |
| 25 | erros de leitura do conversor |
| 26, 27 | segundos ligado |
| 28 | resultado do último comando |
| 29 | versão (0x0100 = 1.0) |

**Estados:** 0 desligado, 1 aguardando, 2 ok, 3 aberto, 4 curto, 5 abaixo da faixa, 6 acima da faixa, 7 sobrecarga, 8 sem junta fria, 9 sem conversor.

**Avisos, por bit:** 0 conversor sem resposta, 1 entrada fora de 9 a 30 V (medida depois do diodo: abaixo de 7,7 ou acima de 30 V), 2 alimentação isolada fora da faixa, 3 algum canal com defeito, 4 valores de fábrica, 5 partida pelo watchdog, 6 partida com o SERVICE, 7 configuração não gravada.

### Registradores de escrita (funções 03, 06 e 16)

| Endereço | Conteúdo |
|---|---|
| 0 | endereço, 1 a 247 |
| 1 | taxa: 0 = 9600, 1 = 19200, 2 = 38400, 3 = 115200 |
| 2 | RTD: 0 desligado, 1 PT100, 2 PT1000 |
| 3 | termopar: 0 desligado, 1 K, 2 J, 3 T, 4 N |
| 4 | laços ligados: bit 0 laço 1, bit 1 laço 2 |
| 5 | média, 1 a 16 leituras |
| 6 | canal a calibrar: 0 RTD, 1 termopar, 2 e 3 laços, 4 junta fria |
| 7 | valor de referência, float em Ω, mV, mA ou °C |
| 9 | comando: 1 primeiro ponto, 2 segundo ponto, 3 apagar a calibração do canal, 4 gravar, 5 reiniciar |

Endereço e taxa só valem depois de gravar e reiniciar. O resto vale na hora, mas se perde sem o comando 4.

**Resultado (entrada 28):** 0 nenhum, 1 primeiro ponto guardado, 2 calibração aplicada, 3 recusado, 4 gravado, 5 falha ao gravar.

**Exceções:** 01 função, 02 endereço, 03 valor, 04 comando recusado.

### Calibrar um canal

1. Aplique o primeiro valor conhecido no borne, por exemplo 4 mA, e espere duas varreduras.
2. Escreva canal, referência e comando 1 (registradores 6 a 9).
3. Aplique o segundo valor, por exemplo 20 mA, e repita com o comando 2.
4. Escreva 4 no registrador 9 para gravar.

O RTD se calibra em ohms e o termopar em milivolts. A junta fria usa um ponto só. A correção é recusada se passar de 1 % de ganho ou se os dois pontos estiverem perto demais.

### Placa com endereço esquecido

Ligue com o botão SERVICE apertado. Ela responde no endereço 1, a 19200 bit/s, até a próxima partida.

## LEDs

| LED | Indicação |
|---|---|
| PWR | alimentação de 3,3 V |
| COM | pisca a cada pedido válido |
| FLT | aceso com defeito em canal ou alimentação; piscando, o conversor não responde |

## Compilar

Precisa de `arm-none-eabi-gcc`, CMake e Ninja no PATH. Compilado com a versão 14.2.

```
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

Avisos tratados como erro: `-Wall -Wextra -Wconversion -Wshadow`. Uso com `-Os`: cerca de 24,7 KB dos 60 KB de flash do programa e 3,5 KB dos 8 KB de RAM, dos quais 2 KB são reserva para a pilha. As duas últimas páginas da flash guardam a configuração.

## Gravar por SWD

Ligue um ST-Link ao J3, com a placa alimentada, e use o OpenOCD:

```
openocd -f interface/stlink.cfg -f target/stm32g0x.cfg -c "program build/daq.elf verify reset exit"
```

## Organização

| Arquivo | Conteúdo |
|---|---|
| `Inc/board.h` | todos os pinos |
| `Src/main.c` | partida, laço principal, LEDs e comandos |
| `Src/system.c`, `supply.c`, `rs485.c` | relógio, watchdog, tensão de entrada e serial |
| `Src/ads124.c` | conversa com o conversor |
| `Src/plan.c` | configuração do conversor para cada medida |
| `Src/scan.c` | varredura e recuperação do conversor |
| `Src/sensors.c` | IEC 60751 e ITS-90 |
| `Src/daq.c` | canais, diagnóstico e calibração |
| `Src/modbus.c`, `config.c`, `store.c` | protocolo, configuração e flash |
| `tests/` | testes da lógica |

## Testes

`tests/` tem 754 verificações: as contas contra 511 pontos das tabelas da ITS-90 e pontos da IEC 60751, a configuração do conversor, o diagnóstico, a calibração, a cópia na flash e o Modbus. Com um compilador para o computador:

```
cmake -S tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests
```

Esse caminho ainda não foi executado. As 754 verificações passaram com o código compilado para o Cortex-M0+ e executado no interpretador da simulação.

## Pinagem

| Pino | Porta | Rede | Função | Configuração |
|---|---|---|---|---|
| 7 | PA0 | VIN_SENSE | ADC_IN0 | analógica; tensão = leitura × 11 |
| 11 | PA4 | ADC_CS | GPIO | saída; 0 escolhe o conversor |
| 12 | PA5 | ADC_SCK | SPI1_SCK (AF0) | 2 MHz, modo 1 |
| 13 | PA6 | ADC_MISO | SPI1_MISO (AF0) | também lida como GPIO: cai a 0 no fim da conversão |
| 14 | PA7 | ADC_MOSI | SPI1_MOSI (AF0) |  |
| 15 | PB0 | ISO_EN | GPIO | dreno aberto com pull-up externo; 1 liga a alimentação isolada |
| 18 | PA8 | LED_COM | GPIO | saída, ativo em 0 |
| 19 | PA9 | LED_FLT | GPIO | saída, ativo em 0 |
| 24 | PA13 | SWDIO | SWDIO | J3 |
| 25 | PA14 | SWCLK | SWCLK | J3 |
| 27 | PB3 | RS_DE | USART1_RTS_DE (AF4) | DE por hardware, ativo em 1 |
| 28 | PB4 | SERVICE | GPIO | entrada com pull-up externo; botão SW1 leva a 0 |
| 30 | PB6 | RS_TX | USART1_TX (AF0) |  |
| 31 | PB7 | RS_RX | USART1_RX (AF0) | pull-up interno |
| 6 | PF2 | NRST | reset | J3 |

## Limitações

- Sem broadcast Modbus. O intervalo de 1,5 caractere dentro de um quadro não é verificado, só o silêncio final e o CRC.
- Gravar na flash para o programa por cerca de 22 ms. Um pedido que chegue nesse instante pode se perder.
- Dois aparelhos com o mesmo endereço não são detectados.
- A conta do termopar supõe que o sensor do borne e o borne estão na mesma temperatura.
- O PT1000 vai só até 600 °C: acima disso falta tensão para a fonte de corrente.
