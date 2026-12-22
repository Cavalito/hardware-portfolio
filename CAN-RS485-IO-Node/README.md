# Nó de E/S industrial CAN e RS-485

Módulo de 24 V para painéis de automação: lê 4 entradas digitais, aciona 4 saídas e conversa com o controlador por Modbus RTU ou CAN.

> *24 V industrial I/O node: 9 to 36 V protected input, 4 opto-coupled digital inputs, 4 protected low-side outputs, CAN and RS-485 (Modbus RTU), based on an STM32G0B1. 4-layer, 90 x 65 mm board. Prototype not yet built.*

![Vista 3D da placa](Docs/img/pcb-3d.png)

## Características

| Bloco | Valor de projeto | Componente principal |
|---|---|---|
| Alimentação | 9 a 36 V, com fusível, TVS e proteção contra inversão | LMR36506R3, SUD50P10-43L |
| Controle | Cortex-M0+ a 64 MHz, cristal de 16 MHz | STM32G0B1CBT6 |
| CAN | 250 ou 500 kbit/s, barramento suporta ±58 V | TCAN3413 |
| RS-485 | Modbus RTU a 19200 ou 115200 bit/s, barramento suporta ±70 V | THVD2410 |
| 4 entradas | 9 a 36 V, com optoacoplador | TCMT4106 |
| 4 saídas | low-side, 0,5 A por canal, 2 A no total | DRV8803 |
| Endereço | chave DIP, de 1 a 63 | CTS 219-8MSTR |
| Placa | 4 camadas, 90 x 65 mm | |

## Como funciona

![Arquitetura](Docs/img/sch-1-architecture.png)

Cada módulo recebe um endereço na chave DIP e divide o mesmo cabo com os outros. O controlador lê as entradas e comanda as saídas pela rede. Se a comunicação parar, as saídas desligam.

## Esquemático

[PDF completo](Docs/schematic.pdf)

| Folha | Conteúdo |
|---|---|
| [Power Supplies](Docs/img/sch-2-power-supplies.png) | entrada, proteção, medição e buck de 3,3 V |
| [Microcontroller](Docs/img/sch-3-microcontroller.png) | STM32G0B1, cristal, gravação, endereço e LEDs |
| [Communication](Docs/img/sch-4-communication.png) | CAN e RS-485 |
| [Digital Inputs](Docs/img/sch-5-digital-inputs.png) | entradas com optoacoplador |
| [Digital Outputs](Docs/img/sch-6-digital-outputs.png) | saídas low-side |

## Placa

| Face superior | Face inferior |
|---|---|
| ![Superior](Docs/img/pcb-top.png) | ![Inferior](Docs/img/pcb-bottom.png) |

Camadas, regras e verificação em [Docs/pcb.md](Docs/pcb.md). Há também um [desenho de montagem](Docs/assembly.pdf).

## Pastas

| Pasta | Conteúdo |
|---|---|
| [Hardware](Hardware) | projeto `NoIO.PrjPcb`, bibliotecas, [BOM](Hardware/BOM.csv) e [arquivos de fabricação](Hardware/Fabrication) |
| [Firmware](Firmware) | código do STM32, com o mapa Modbus, as mensagens CAN e as instruções de compilação |
| [Mecânica](Mec%C3%A2nica) | caixa para trilho DIN (STL e STEP) e montagem 3D interativa |
| [Simulação](Simula%C3%A7%C3%A3o) | três módulos no mesmo cabo, executando o firmware em RS-485 ou CAN |
| [Docs](Docs) | [cálculos](Docs/calculations.md), [decisões](Docs/design-decisions.md), [PCB](Docs/pcb.md) e [verificação do esquemático](Docs/schematic-verification.md) |
| [Datasheets](Datasheets) | links para os documentos dos componentes |

## Antes de usar

- As cargas das saídas devem usar o +24V do borne J7. Uma fonte separada pode realimentar a placa.
- CAN e RS-485 não são isolados. O optoacoplador das entradas dá separação funcional, não isolação de segurança.

## Situação e próximos passos

Esquemático, placa e firmware estão prontos no computador. **Nada foi fabricado nem testado em bancada.** A conferir no primeiro protótipo:

- limiar real das entradas, de 9 a 36 V;
- partida e ondulação do buck em 9, 24 e 36 V;
- saídas desligadas na energização, no reset e na gravação;
- temperatura do DRV8803 com 4 x 0,5 A e dos resistores de entrada em 36 V.
