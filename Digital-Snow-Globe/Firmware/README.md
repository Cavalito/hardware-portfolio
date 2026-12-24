# Firmware

Firmware do globo de neve para o STM32G031K8T6, em C11, com acesso direto aos registradores (CMSIS) e sem HAL.

> **Não foi testado em placa.** A placa não foi fabricada. O código compila sem avisos, a lógica passou nos testes abaixo e o binário rodou na [simulação](../Simula%C3%A7%C3%A3o/README.md). Nada disso substitui a bancada.

## O que faz

- Lê o acelerômetro 50 vezes por segundo e move 48 flocos de neve na matriz de 137 LEDs.
- Sacudir levanta a neve; parada, ela cai e se acumula para o lado de baixo.
- Toca *Noite Feliz* e *Jingle Bells*, alternando a cada toque no botão.
- Limita a corrente total dos LEDs a 50 mA.
- Reduz o brilho depois de 30 s sem movimento e dorme aos 90 s. Pegar ou sacudir o globo acorda.
- Cuida da bateria: brilho menor abaixo de 3,55 V, corte em 3,45 V e carga só com a célula entre 11 e 44 °C.

## Botão

| Toque | Efeito |
|---|---|
| Curto | toca uma música; com música tocando, para |
| 1,5 s ou mais | desliga; assim, sacudir não liga. O botão ou o USB ligam de novo |

Desligado com o USB conectado, o globo fica apagado, mas o programa continua acordado para vigiar a temperatura da célula durante a carga. Ao tirar o USB, ele dorme. Recolocar o USB liga o globo.

A carga começa bloqueada e só é liberada depois da primeira medida de temperatura. Se o conversor analógico parar de responder, ela é bloqueada de novo.

## O que a matriz mostra

| Imagem | Significado |
|---|---|
| Neve | uso normal |
| Bateria | USB acabou de ser ligado ou desligado, ou carga em andamento com o globo parado |
| Bateria vazia piscando | corte por bateria baixa |
| Aviso | carga parada pela temperatura ou pelo termistor |
| Dois toques de luz no topo | acelerômetro sem resposta; a neve cai para baixo e o botão a levanta |

Se a matriz não responder, a placa dá um bipe a cada 5 s e tenta de novo a cada segundo.

## Compilar

Precisa de `arm-none-eabi-gcc`, CMake e Ninja no PATH. Compilado com a versão 14.2.

```
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

Avisos tratados como erro: `-Wall -Wextra -Wconversion -Wshadow`. Uso com `-Os`: 10 KB dos 64 KB de flash e 3,5 KB dos 8 KB de RAM, dos quais 2 KB são reserva para a pilha.

## Gravar por SWD

Com o globo aberto, ligue um ST-Link ao J3, com a bateria ou o USB conectado, e use o OpenOCD:

```
openocd -f interface/stlink.cfg -f target/stm32g0x.cfg -c "program build/globe.elf verify reset exit"
```

A placa dorme sozinha. Se o gravador não conectar, aperte o botão antes.

## Testes da lógica

Neve, movimento, bateria, música e imagem não dependem do hardware e podem ser testados no computador:

```
gcc -std=c11 -Wall -Wextra -IInc tests/test_main.c tests/test_logic.c Src/snow.c Src/motion.c Src/music.c Src/supply.c Src/view.c Src/app.c -o test
```

As 2.940 verificações passaram compiladas para o Cortex-M0+ e executadas em um interpretador. O comando acima, com um compilador de computador, ainda não foi executado.

## Organização

| Arquivo | Conteúdo |
|---|---|
| `Inc/board.h` | todos os pinos e endereços |
| `Src/main.c` | partida, laço de 20 ms, modo dormindo e vigia da carga com o globo desligado |
| `Src/app.c` | estados do globo: neve, carga, bateria vazia, dormindo |
| `Src/snow.c` | física dos flocos |
| `Src/motion.c` | eixos do sensor, gravidade e detecção de sacudida |
| `Src/view.c` | imagem, brilho e limite de corrente |
| `Src/music.c` | melodias e síntese do som |
| `Src/supply.c` | regras da bateria e da carga |
| `Src/accel.c`, `matrix.c`, `audio.c`, `sense.c` | acelerômetro, driver dos LEDs, saída de som e medidas analógicas |
| `Src/i2c.c`, `system.c` | barramento com recuperação, relógio, watchdog e sono |
| `Drivers/CMSIS` | cabeçalhos da Arm e da ST, com suas licenças |
