# Globo de neve digital

Placa redonda com 137 LEDs e sensor de movimento. Sacuda e a neve voa; depois ela cai e se acumula para o lado em que o globo está inclinado. Tem bateria recarregável por USB-C e toca duas músicas de Natal.

> *Digital snow globe: round 58 mm, 4-layer board with a 137-LED matrix (IS31FL3733), accelerometer with wake-up interrupt (LIS2DH12), Li-Po battery with USB-C charging and power path (BQ24074), class-D audio playing public-domain carols, and STM32G031 firmware with integer particle physics. Prototype not yet built.*

![Globo montado](Mec%C3%A2nica/montada.png)

**[Abrir o simulador e sacudir o globo](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Simula%C3%A7%C3%A3o/simulador.html)** · **[Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Mec%C3%A2nica/montagem.html)**

## Características

| Bloco | Valor de projeto | Componente principal |
|---|---|---|
| Matriz | 137 LEDs brancos em círculo, passo de 3,5 mm, PWM de 8 bits | IS31FL3733 |
| Corrente dos LEDs | até 50 mA no total, limitada pelo firmware | |
| Movimento | 3 eixos, acorda a placa quando o globo é mexido | LIS2DH12 |
| Bateria | Li-Po de 500 mAh com proteção | LP503035 |
| Carga | USB-C, 221 mA, com termistor na célula; funciona enquanto carrega | BQ24074 |
| Som | 0,26 W, *Noite Feliz* e *Jingle Bells* | PAM8302A |
| Controle | física da neve, música e energia | STM32G031K8T6 |
| Placa | 4 camadas, 58 mm de diâmetro | |

## Bateria: quanto dura

| Situação | Consumo | Duração calculada |
|---|---|---|
| Em uso, brilho cheio | 54 mA | 9 h |
| Com música | 62 mA | 8 h |
| Dormindo | cerca de 18 µA | meses, limitada pela autodescarga |

Uma carga dá para cerca de 600 sacudidas. São contas com valores típicos dos datasheets, não medidas. Estão em [calculations.md](Docs/calculations.md).

## Como funciona

![Arquitetura](Docs/img/sch-1-architecture.png)

1. O acelerômetro mede a gravidade e as sacudidas 50 vezes por segundo.
2. O STM32 move 48 flocos: cada um cai, escorrega e se empilha sem ocupar o lugar de outro.
3. O driver acende os LEDs com corrente constante, uma linha por vez, 600 vezes por segundo.
4. Parado, o globo reduz o brilho em 30 s e dorme em 90 s. Pegar o globo acorda.

![Simulador](Simula%C3%A7%C3%A3o/simulador.png)

## Esquemático

[schematic.pdf](Docs/schematic.pdf)

| Folha | Conteúdo |
|---|---|
| [HardwareArchitecture](Docs/img/sch-1-architecture.png) | visão geral |
| [Power Supplies](Docs/img/sch-2-power-supplies.png) | USB-C, carregador, bateria e 3,0 V |
| [Microcontroller](Docs/img/sch-3-microcontroller.png) | STM32, botão e SWD |
| [LED Matrix](Docs/img/sch-4-led-matrix.png) | driver e 137 LEDs |
| [Motion and Audio](Docs/img/sch-5-motion-audio.png) | acelerômetro e som |

## Placa

![Vista 3D da placa](Docs/img/pcb-3d.png)

| Frente | Trás |
|---|---|
| ![Frente](Docs/img/pcb-top.png) | ![Trás](Docs/img/pcb-bottom.png) |

Camadas, regras e conferências em [pcb.md](Docs/pcb.md).

## Pastas

| Pasta | Conteúdo |
|---|---|
| [Hardware](Hardware) | projeto `SnowGlobe.PrjPcb`, bibliotecas, [BOM](Hardware/BOM.csv) e [arquivos de fabricação](Hardware/Fabrication) |
| [Firmware](Firmware) | código do STM32 e instruções de compilação |
| [Mecânica](Mec%C3%A2nica) | base e cúpula (STL e STEP) e montagem 3D interativa |
| [Simulação](Simula%C3%A7%C3%A3o) | globo para sacudir, executando o firmware |
| [Docs](Docs) | [cálculos](Docs/calculations.md), [decisões](Docs/design-decisions.md), [PCB](Docs/pcb.md), [footprints](Docs/footprints.md), [revisão](Docs/design-review.md) e [verificação](Docs/verification.md) |
| [Datasheets](Datasheets) | links para os documentos dos componentes |

## Antes de usar

- **Use só célula de lítio com circuito de proteção e confira a polaridade do conector.** O pino 1 do J2 é o positivo.
- Sem o termistor encostado na célula, a placa não carrega.
- Não é brinquedo para crianças pequenas.

## Situação e próximos passos

Esquemático, placa, firmware e caixa estão prontos no computador. **Nada foi fabricado nem testado em bancada.** A conferir no primeiro protótipo, nesta ordem:

- 3,0 V com fonte limitada no lugar da bateria;
- corrente e fim de carga, com a célula à vista e a temperatura acompanhada;
- sentido dos eixos do sensor e da neve;
- corrente total com a matriz no brilho máximo;
- corrente dormindo;
- encaixe da cúpula e volume do som com a base fechada.
