# Driver de motor BLDC com FOC

Placa que gira um motor sem escovas de 12 a 24 V com controle de torque, velocidade ou posição. Fica presa na traseira do motor e lê o ângulo do eixo por um ímã.

> *12 to 24 V BLDC/PMSM motor driver with field-oriented control: three-phase bridge with DRV8323RS, three shunts, on-board AS5047P magnetic encoder, CAN and hardware brake chopper, based on an STM32G431. 4-layer, 80 x 64 mm board. Prototype not yet built.*

![Vista 3D da placa](Docs/img/pcb-3d.png)

**[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Simula%C3%A7%C3%A3o/simulador.html)** · **[Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Mec%C3%A2nica/montagem.html)**

## Características

| Bloco | Valor de projeto | Componente principal |
|---|---|---|
| Alimentação | 12 a 24 V nominais (10 a 28 V), com fusível, TVS e proteção contra inversão | SQD50P06-15L |
| Ponte | 10 A de pico por fase, 20 A por até 2 s | DRV8323RS, 6 x CSD18563Q5A |
| Corrente | três shunts de 5 mΩ com ligação Kelvin | WSLP2512 |
| Encoder | magnético, 14 bits, no centro da placa | AS5047P |
| Controle | Cortex-M4F a 170 MHz | STM32G431CBT6 |
| CAN | 500 kbit/s no firmware | TCAN3413 |
| Freio | saída para resistor externo, funciona sem o firmware | TLV3012B, UCC27517 |
| Placa | 4 camadas, 80 x 64 mm | |

## Como funciona

![Arquitetura](Docs/img/sch-1-architecture.png)

O FOC mede a corrente das três fases e o ângulo do eixo, e mantém a corrente sempre no ângulo que gera mais torque. O comando vem pelo CAN. Um módulo também pode seguir outro direto pelo cabo.

A ponte nasce desligada e volta a desligar em qualquer falha: driver, corrente, tensão, encoder, temperatura, motor travado ou perda do comando.

## Esquemático

[PDF completo](Docs/schematic.pdf)

| Folha | Conteúdo |
|---|---|
| [Power Supplies](Docs/img/sch-2-power-supplies.png) | entrada, proteção, buck de 3,3 V e freio |
| [Gate Driver](Docs/img/sch-3-gate-driver.png) | DRV8323RS |
| [Power Stage](Docs/img/sch-4-power-stage.png) | seis MOSFETs e shunts |
| [Microcontroller](Docs/img/sch-5-microcontroller.png) | STM32G431, cristal, gravação e LEDs |
| [Interfaces](Docs/img/sch-6-interfaces.png) | CAN, UART e encoder |

## Placa

| Face superior | Face inferior |
|---|---|
| ![Superior](Docs/img/pcb-top.png) | ![Inferior](Docs/img/pcb-bottom.png) |

Camadas, larguras, regras e verificação em [Docs/pcb.md](Docs/pcb.md). Há também um [desenho de montagem](Docs/assembly.pdf).

## Pastas

| Pasta | Conteúdo |
|---|---|
| [Hardware](Hardware) | projeto `FocDrive.PrjPcb`, bibliotecas, [BOM](Hardware/BOM.csv) e [arquivos de fabricação](Hardware/Fabrication) |
| [Firmware](Firmware) | código do STM32, com as mensagens CAN, as falhas e as instruções de compilação |
| [Mecânica](Mec%C3%A2nica) | caixa e adaptador para o motor (STL e STEP) e montagem 3D interativa |
| [Simulação](Simula%C3%A7%C3%A3o) | dois módulos no mesmo cabo, executando o firmware, com os motores modelados |
| [Docs](Docs) | [cálculos](Docs/calculations.md), [decisões](Docs/design-decisions.md), [PCB](Docs/pcb.md), [footprints](Docs/footprints.md) e [verificação](Docs/schematic-verification.md) |
| [Datasheets](Datasheets) | links para os documentos dos componentes |

## Antes de usar

- Os parâmetros do firmware são de um motor de exemplo. Troque pelos do seu motor antes de ligar.
- Na primeira ligação o eixo gira sozinho para alinhar o encoder.
- Sem o resistor de freio, o motor freia bem mais devagar.
- O resistor de freio esquenta: monte fora da caixa, sobre metal.
- O CAN não é isolado.

## Situação e próximos passos

Esquemático, placa, firmware e caixa estão prontos no computador. **Nada foi fabricado nem testado em bancada.** A conferir no primeiro protótipo, nesta ordem:

- 3,3 V e ponte desligada na energização, no reset e na gravação, sem motor;
- medição de corrente e corte por sobrecorrente, com fonte limitada;
- leitura do encoder, campo do ímã e alinhamento;
- freio com resistor, em 29,7 V pelo firmware e 31,7 V pelo comparador;
- temperatura dos MOSFETs, dos shunts e do Q1 com 10 A por fase, com a caixa aberta e fechada.
