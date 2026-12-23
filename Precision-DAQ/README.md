# Placa de aquisição de precisão

Mede um RTD, um termopar e dois sinais de 4-20 mA com um conversor de 24 bits, isola os sensores da rede e responde por Modbus RTU.

> *Isolated precision data acquisition board: 4-wire PT100/PT1000, K/J/T/N thermocouple with cold-junction compensation and two 4-20 mA inputs on a 24-bit delta-sigma ADC (ADS124S08), isolated SPI and power (ISOW7741), STM32G031 and Modbus RTU over RS-485. 4-layer, 82 x 51.5 mm board. Prototype not yet built.*

![Vista 3D da placa](Docs/img/pcb-3d.png)

**[Abrir o simulador](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Simula%C3%A7%C3%A3o/simulador.html)** · **[Ver a montagem 3D](https://cavalito.github.io/hardware-portfolio/Precision-DAQ/Mec%C3%A2nica/montagem.html)**

## Características

| Bloco | Valor de projeto | Componente principal |
|---|---|---|
| Alimentação | 9 a 30 V, com fusível, supressor e proteção contra inversão | LMR36506R3 |
| Conversor | 24 bits, sigma-delta, com CRC em cada leitura | ADS124S08 |
| RTD | PT100 (−200 a 850 °C) ou PT1000 (−200 a 600 °C), 4 fios | referência de 0,05 %, 10 ppm/°C |
| Termopar | K, J, T ou N, com junta fria medida no borne | PT1000 em 1206 |
| 4-20 mA | 2 entradas, limitadas em cerca de 37 mA | shunt de 0,1 %, LM317M |
| Isolação | sinal e alimentação; 8,1 mm entre os lados | ISOW7741 |
| Rede | RS-485, Modbus RTU | THVD2410, STM32G031K8T6 |
| Placa | 4 camadas, 82 x 51,5 mm | |

## Precisão calculada

Pior caso com todos os limites dos datasheets somados, sem o erro do próprio sensor:

| Entrada | Sem calibração, 25 °C | Calibrada, 25 °C | Calibrada, 0 a 50 °C |
|---|---|---|---|
| PT100 a 100 °C | ±0,44 °C | ±0,04 °C | ±0,17 °C |
| PT1000 a 100 °C | ±0,36 °C | ±0,03 °C | ±0,16 °C |
| Termopar K a 500 °C | ±1,75 °C | ±0,56 °C | ±0,92 °C |
| 4-20 mA com 20 mA | ±34 µA | ±1,0 µA | ±11 µA |

São contas, não medidas. Cada parcela está em [calculations.md](Docs/calculations.md).

## Como funciona

![Arquitetura](Docs/img/sch-1-architecture.png)

O conversor mede os canais em sequência, com 720 ms por volta, e testa os fios a cada volta. Um canal com fio solto, curto ou sobrecarga informa o defeito em vez de uma temperatura falsa. Se o lado isolado parar, a placa continua respondendo e diz o que houve.

## Esquemático

[PDF completo](Docs/schematic.pdf)

| Folha | Conteúdo |
|---|---|
| [Power Supplies](Docs/img/sch-2-power-supplies.png) | entrada, proteção e buck de 3,3 V |
| [Microcontroller](Docs/img/sch-3-microcontroller.png) | STM32G031, RS-485, SWD, botão e LEDs |
| [Isolated ADC](Docs/img/sch-4-isolated-adc.png) | isolador, conversor e alimentação analógica |
| [Sensor Inputs](Docs/img/sch-5-sensor-inputs.png) | RTD, termopar, junta fria e laços de 4-20 mA |

## Placa

| Face superior | Face inferior |
|---|---|
| ![Superior](Docs/img/pcb-top.png) | ![Inferior](Docs/img/pcb-bottom.png) |

Camadas, isolação, regras e verificação em [Docs/pcb.md](Docs/pcb.md). Há também um [desenho de montagem](Docs/assembly.pdf).

## Pastas

| Pasta | Conteúdo |
|---|---|
| [Hardware](Hardware) | projeto `PrecisionDAQ.PrjPcb`, bibliotecas, [BOM](Hardware/BOM.csv) e [arquivos de fabricação](Hardware/Fabrication) |
| [Firmware](Firmware) | código do STM32, mapa Modbus e instruções de compilação |
| [Mecânica](Mec%C3%A2nica) | caixa (STL e STEP) e montagem 3D interativa |
| [Simulação](Simula%C3%A7%C3%A3o) | duas placas no mesmo cabo, executando o firmware |
| [Docs](Docs) | [cálculos](Docs/calculations.md), [decisões](Docs/design-decisions.md), [PCB](Docs/pcb.md), [footprints](Docs/footprints.md), [revisão](Docs/design-review.md) e [verificação](Docs/verification.md) |
| [Datasheets](Datasheets) | links para os documentos dos componentes |

## Antes de usar

- **A isolação serve para romper laços de terra. Não é uma isolação de segurança certificada.**
- Os canais dos sensores não são isolados entre si.
- Os laços de 4-20 mA precisam de fonte externa e perdem até 4,5 V na placa.
- Termopar em curto não é detectado: ele indica a temperatura do ponto em curto.
- Não prenda os quatro furos em uma mesma chapa metálica.

## Situação e próximos passos

Esquemático, placa, firmware e caixa estão prontos no computador. **Nada foi fabricado nem testado em bancada.** A conferir no primeiro protótipo, nesta ordem:

- 3,3 V com fonte limitada e, depois, a alimentação isolada;
- comunicação com o conversor e tensões AVDD e DVDD;
- resistores conhecidos no lugar do RTD, e tensão conhecida no lugar do termopar;
- limite de corrente dos laços e temperatura do LM317M em curto, vendo quanto a leitura do termopar muda;
- diferença entre o sensor da junta fria e o borne, com a caixa fechada.
