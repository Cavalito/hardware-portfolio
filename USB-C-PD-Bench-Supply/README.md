# Fonte de bancada USB-C PD

Uma pequena fonte de bancada alimentada por um carregador USB-C comum. A tensão é escolhida no encoder, o display mostra tensão e corrente, e a saída só liga por comando.

> *USB-C Power Delivery bench supply: 5 to 20 V, up to 3 A. A CH224K negotiates the voltage, an INA226 measures voltage and current, and back-to-back P-channel MOSFETs switch the output under control of an STM32G031. 4-layer, 70 x 50 mm board. Prototype not yet built.*

![Vista 3D da placa](Docs/img/pcb-3d.png)

## Características

| Item | Valor de projeto |
|---|---|
| Tensões | 5, 9, 12, 15 e 20 V, conforme o carregador oferecer |
| Corrente | até 3 A (60 W), limitada também pelo carregador e pelo cabo |
| Medição | INA226 com shunt de 10 mΩ e 4 terminais |
| Proteção | fusível, TVS na entrada e na saída, corte por sobrecorrente |
| Interface | encoder com botão, OLED de 0,96", dois LEDs e console serial |
| Placa | 4 camadas, 70 x 50 mm |

A saída não tem regulação própria nem modo de corrente constante: ela entrega a tensão negociada com o carregador e desliga se a corrente passar do limite ajustado.

## Como funciona

![Arquitetura](Docs/img/sch-1-architecture.png)

1. O CH224K pede a tensão ao carregador, conforme os pinos comandados pelo STM32.
2. O STM32 confere a tensão recebida antes de permitir a saída.
3. O INA226 mede pelo shunt e aciona um alerta em caso de sobrecorrente.
4. Dois MOSFETs em contraposição ligam a saída e bloqueiam corrente nos dois sentidos quando desligados.

## Esquemático

[PDF completo](Docs/schematic.pdf)

| Folha | Conteúdo |
|---|---|
| [Power Supplies](Docs/img/sch-2-power-supplies.png) | entrada USB-C, CH224K, buck de 3,3 V, medição e chave de saída |
| [Microcontroller](Docs/img/sch-3-microcontroller.png) | STM32G031, reset, boot, gravação e console |
| [User Interface](Docs/img/sch-4-user-interface.png) | encoder, display e LEDs |

## Placa

| Face superior | Face inferior |
|---|---|
| ![Superior](Docs/img/pcb-top.png) | ![Inferior](Docs/img/pcb-bottom.png) |

Camadas, regras e verificação em [Docs/pcb.md](Docs/pcb.md).

## Firmware

Escrito em C11, com acesso direto aos registradores (CMSIS, sem HAL).

- Encoder para escolher a tensão, ajustar o limite de corrente e ligar ou desligar a saída.
- Display com tensão, corrente, potência, limite e estado, e console serial.
- A saída só liga com a tensão conferida e o corte por sobrecorrente programado.
- Desliga por sobrecorrente, subtensão, sobretensão, corrente reversa ou falha de medição.

Ocupa 9244 bytes de flash (14 %) e 2860 bytes de RAM (35 %). Compila sem avisos e a lógica sem hardware passou em 102 verificações. Uso, gravação e limitações em [Firmware/README.md](Firmware/README.md).

O firmware também pode ser visto funcionando no [simulador](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Simula%C3%A7%C3%A3o/simulador.html), direto no navegador. Detalhes em [Simulação](Simula%C3%A7%C3%A3o).

## Caixa

[![Caixa montada, com um cavalo e um raio na tampa](Mec%C3%A2nica/montada.png)](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Mec%C3%A2nica/montagem.html)

Caixa de duas peças para impressão 3D, com janela para o display e botão próprio para o encoder. Veja a [montagem 3D interativa](https://cavalito.github.io/hardware-portfolio/USB-C-PD-Bench-Supply/Mec%C3%A2nica/montagem.html) ou os arquivos em [Mecânica](Mec%C3%A2nica). Ainda não foi impressa.

## Pastas

| Pasta | Conteúdo |
|---|---|
| [Hardware](Hardware) | projeto `USB_PD_Bench.PrjPcb`, bibliotecas, [BOM](Hardware/BOM.csv) e [arquivos de fabricação](Hardware/Fabrication) |
| [Firmware](Firmware) | código do STM32, com instruções de uso, compilação e gravação |
| [Mecânica](Mec%C3%A2nica) | caixa para impressão 3D (STL e STEP) e montagem 3D interativa |
| [Simulação](Simula%C3%A7%C3%A3o) | página que executa o firmware com a placa modelada, com display, gráficos e falhas |
| [Docs](Docs) | [decisões e cálculos](Docs/design-notes.md), [PCB](Docs/pcb.md) e [verificação do esquemático](Docs/schematic-verification.md) |
| [Datasheets](Datasheets) | links para os documentos dos componentes |

## Situação e próximos passos

Esquemático, placa e firmware estão prontos no computador. **Nada foi fabricado nem testado em bancada.** A conferir no primeiro protótipo:

- nível de CFG1 e tensão no pino VBUS do CH224K com 20 V;
- tempo real do corte por sobrecorrente;
- temperatura dos MOSFETs e do shunt a 3 A;
- partida com cargas capacitivas, porque não há partida suave.
