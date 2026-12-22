# Hardware Portfolio

Projetos de eletrônica feitos no Altium Designer, do esquemático ao firmware: placas de 4 camadas, arquivos de fabricação, cálculos e código para STM32.

> *Electronics projects designed in Altium Designer, from schematic to firmware: 4-layer boards, fabrication files, design calculations and STM32 code.*

| | Projeto | Destaques |
|---|---|---|
| [![Fonte USB-C PD](01-usb-c-pd-bench-supply/Docs/img/pcb-3d.png)](01-usb-c-pd-bench-supply) | **[01 · Fonte de bancada USB-C PD](01-usb-c-pd-bench-supply)**<br>5 a 20 V, até 3 A, a partir de um carregador USB-C | USB Power Delivery, medição com INA226, STM32G031, 70 x 50 mm |
| [![Nó CAN e RS-485](02-can-rs485-io-node/Docs/img/pcb-3d.png)](02-can-rs485-io-node) | **[02 · Nó de E/S industrial CAN e RS-485](02-can-rs485-io-node)**<br>4 entradas e 4 saídas de 24 V | Proteção contra surtos, Modbus RTU, CAN, STM32G0B1, 90 x 65 mm |

## Organização

Todos os projetos seguem a mesma estrutura:

```
projeto/
├── README.md      visão geral
├── Hardware/      projeto do Altium, bibliotecas, BOM e arquivos de fabricação
├── Firmware/      código em C11 para STM32, com CMake
├── Docs/          esquemático em PDF, imagens, cálculos e detalhes da PCB
└── Datasheets/    links para os documentos dos componentes
```

## Situação

| Etapa | 01 | 02 |
|---|---|---|
| Esquemático | pronto | pronto |
| PCB e arquivos de fabricação | prontos | prontos |
| Firmware | compila, não testado em placa | compila, não testado em placa |
| Protótipo | a fabricar | a fabricar |

Nada foi fabricado ou medido em bancada: os valores vêm de cálculo e dos datasheets.

## Ferramentas

Altium Designer 25, GNU Arm Embedded Toolchain 14.2, CMake e Ninja.

## Terceiros

Os datasheets pertencem aos respectivos fabricantes. Os cabeçalhos CMSIS, da Arm e da ST, seguem as licenças incluídas em cada pasta `Firmware/Drivers/CMSIS`.
