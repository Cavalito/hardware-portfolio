# Hardware Portfolio

Olá! Eu sou o **Heitor Lopes**, engenheiro eletrônico e de telecomunicações pela PUC Minas e técnico em eletrônica pelo SENAI. Este é o meu portfólio de eletrônica.

Aqui eu reúno projetos completos de hardware embarcado: a escolha dos componentes, o esquemático, a placa e o firmware. Cada um traz também os cálculos e os arquivos de fabricação, para quem quiser entender como foi pensado.

[LinkedIn](https://www.linkedin.com/in/heitormlopes/) · [Currículo Lattes](https://busca-cv-lattes.cnpq.br/curriculo/1667620324470882)

> *Hi, I'm Heitor Lopes, an electronics and telecommunications engineer from Brazil. This is my electronics portfolio: boards designed in Altium Designer, with schematics, layout, design calculations, and STM32 and ESP32 firmware.*

## Projetos

| | Projeto | Destaques |
|---|---|---|
| [![Fonte USB-C PD](USB-C-PD-Bench-Supply/Docs/img/pcb-3d.png)](USB-C-PD-Bench-Supply) | **[Fonte de bancada USB-C PD](USB-C-PD-Bench-Supply)**<br>5 a 20 V, até 3 A, a partir de um carregador USB-C<br>[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Simula%C3%A7%C3%A3o/simulador.html) · [Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Mec%C3%A2nica/montagem.html) | USB Power Delivery, medição com INA226, STM32G031, 70 x 50 mm |
| [![Nó CAN e RS-485](CAN-RS485-IO-Node/Docs/img/pcb-3d.png)](CAN-RS485-IO-Node) | **[Nó de E/S industrial CAN e RS-485](CAN-RS485-IO-Node)**<br>4 entradas e 4 saídas de 24 V<br>[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/CAN-RS485-IO-Node/Simula%C3%A7%C3%A3o/simulador.html) · [Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/CAN-RS485-IO-Node/Mec%C3%A2nica/montagem.html) | Proteção contra surtos, Modbus RTU, CAN, STM32G0B1, 90 x 65 mm |
| [![Driver BLDC com FOC](BLDC-FOC-Motor-Driver/Docs/img/pcb-3d.png)](BLDC-FOC-Motor-Driver) | **[Driver de motor BLDC com FOC](BLDC-FOC-Motor-Driver)**<br>12 a 24 V, 10 A de pico por fase, preso na traseira do motor<br>[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Simula%C3%A7%C3%A3o/simulador.html) · [Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/BLDC-FOC-Motor-Driver/Mec%C3%A2nica/montagem.html) | Ponte trifásica com DRV8323, encoder magnético AS5047P, CAN, STM32G431, 80 x 64 mm |
| [![Aquisição de precisão](Precision-DAQ/Docs/img/pcb-3d.png)](Precision-DAQ) | **[Placa de aquisição de precisão](Precision-DAQ)**<br>RTD, termopar e dois sinais de 4-20 mA, isolados da rede<br>[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Simula%C3%A7%C3%A3o/simulador.html) · [Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Mec%C3%A2nica/montagem.html) | Conversor sigma-delta de 24 bits ADS124S08, isolação com ISOW7741, Modbus RTU, STM32G031, 82 x 51,5 mm |
| [![Globo de neve](Digital-Snow-Globe/Mec%C3%A2nica/montada.png)](Digital-Snow-Globe) | **[Globo de neve digital](Digital-Snow-Globe)**<br>sacuda e a neve de LEDs voa, cai e se acumula<br>[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Simula%C3%A7%C3%A3o/simulador.html) · [Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/Digital-Snow-Globe/Mec%C3%A2nica/montagem.html) | 137 LEDs, acelerômetro, bateria com carga por USB-C, músicas de Natal, STM32G031, redonda de 58 mm |
| [![CampoNode](Solar-LoRaWAN-Agro-Node/Docs/img/pcb-3d.png)](Solar-LoRaWAN-Agro-Node) | **[CampoNode: nó agrícola LoRaWAN solar](Solar-LoRaWAN-Agro-Node)**<br>mede solo, ar e chuva e envia por LoRaWAN AU915<br>[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/Solar-LoRaWAN-Agro-Node/Simula%C3%A7%C3%A3o/simulador.html) · [Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/Solar-LoRaWAN-Agro-Node/Mec%C3%A2nica/montagem.html) | Baixo consumo, bateria e painel solar, RS-485 com 12 V, Bluetooth, ESP32-C3, 50 x 48 mm |

## Organização

Todos os projetos seguem a mesma estrutura:

```
projeto/
├── README.md      visão geral
├── Hardware/      projeto do Altium, bibliotecas, BOM e arquivos de fabricação
├── Firmware/      código em C para STM32 (CMake) ou ESP32 (ESP-IDF)
├── Docs/          esquemático em PDF, imagens, cálculos e detalhes da PCB
└── Datasheets/    links para os documentos dos componentes
```

## Situação

| Etapa | Fonte USB-C PD | Nó CAN e RS-485 | Driver BLDC com FOC | Aquisição de precisão | Globo de neve | CampoNode |
|---|---|---|---|---|---|---|
| Esquemático | pronto | pronto | pronto | pronto | pronto | pronto |
| PCB e arquivos de fabricação | prontos | prontos | prontos | prontos | prontos | prontos |
| Firmware | compila, não testado em placa | compila, não testado em placa | compila, não testado em placa | compila, não testado em placa | compila, não testado em placa | compila, não testado em placa |
| Protótipo | a fabricar | a fabricar | a fabricar | a fabricar | a fabricar | a fabricar |

Nada foi fabricado ou medido em bancada: os valores vêm de cálculo e dos datasheets.

## Ferramentas

Altium Designer 25, GNU Arm Embedded Toolchain 14.2, CMake, Ninja e PlatformIO com ESP-IDF.

## Terceiros

Os datasheets pertencem aos respectivos fabricantes. Os cabeçalhos CMSIS, da Arm e da ST, seguem as licenças incluídas em cada pasta `Firmware/Drivers/CMSIS`.
