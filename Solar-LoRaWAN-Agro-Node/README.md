# CampoNode: nó agrícola LoRaWAN com energia solar

Estação de campo que mede solo, ar e chuva e envia os dados por LoRaWAN AU915. Funciona com bateria e painel solar pequeno e pode ficar longe de tomada, Wi-Fi e rede celular.

> *Solar-powered LoRaWAN AU915 agriculture node: RS-485 soil probe with switched 12 V supply, analog soil moisture, rain gauge, air temperature and humidity, based on an ESP32-C3 and a RAK3172. 4-layer, 50 x 48 mm board, ESP-IDF firmware with Bluetooth setup and OTA. Prototype not yet built.*

![Vista 3D da placa](Docs/img/pcb-3d.png)

*Vista ilustrativa, montada sobre os Gerbers com corpos simplificados dos componentes.*

## Características

| Bloco | Valor de projeto | Componente principal |
|---|---|---|
| Entrada | USB-C 5 V ou painel de 6 V (5 a 9 V) | diodos B5819WS e SS34 |
| Bateria | Li-ion de 1 célula, carga de 0,49 A | BQ24074 |
| 3,3 V | até 600 mA, consumo próprio de 2 µA | RT9080-33 |
| Rádio | LoRaWAN AU915, classe A, antena externa U.FL | RAK3172 |
| Controle | RISC-V com Bluetooth LE e USB nativo | ESP32-C3-MINI-1 |
| Sonda de solo | RS-485 Modbus RTU, com 12 V ligados só na leitura | SP3485, MT3608 |
| Outros sensores | solo capacitivo, pluviômetro, ar e conector Qwiic | SHT40 |
| Consumo | cerca de 10 mAh por dia com sonda, por estimativa | |
| Placa | 4 camadas, 50 x 48 mm, componentes nas duas faces | |

## Como funciona

![Arquitetura](Docs/img/sch-1-architecture.png)

A cada 15 minutos o ESP32-C3 acorda, liga os sensores, mede, envia o pacote pelo RAK3172 e volta a dormir. A chuva é contada também durante o sono. O intervalo, as chaves da rede e a calibração são ajustados pelo celular, por Bluetooth, ou por comandos vindos da rede.

## Esquemático

[PDF completo](Docs/schematic.pdf)

| Folha | Conteúdo |
|---|---|
| [Power Supply](Docs/img/sch-2-power-supply.png) | USB-C, entrada solar, carregador, 3,3 V e medida da bateria |
| [Microcontroller](Docs/img/sch-3-microcontroller.png) | ESP32-C3, reset, boot e LED de estado |
| [Radio](Docs/img/sch-4-radio.png) | RAK3172, rede de ajuste da antena e pontos de teste |
| [Interface](Docs/img/sch-5-interface.png) | chaves de alimentação, boost de 12 V, RS-485, solo, chuva e I²C |
| [Mechanicals](Docs/img/sch-6-mechanicals.png) | furos M3 e fiduciais |

## Placa

| Face superior | Face inferior |
|---|---|
| ![Superior](Docs/img/pcb-top.png) | ![Inferior](Docs/img/pcb-bottom.png) |

Camadas, regras e verificação em [Docs/pcb.md](Docs/pcb.md).

## Firmware

ESP-IDF com PlatformIO. Compila sem avisos e passa nos testes de lógica no PC. Traz página de configuração por Bluetooth, atualização sem fio e decodificador para TTN e ChirpStack. Detalhes em [Firmware](Firmware).

## Pastas

| Pasta | Conteúdo |
|---|---|
| [Hardware](Hardware) | projeto `CampoNode.PrjPcb`, bibliotecas, [BOM](Hardware/BOM.csv) e [arquivos de fabricação](Hardware/Fabrication) |
| [Firmware](Firmware) | código do ESP32-C3, [formato dos dados](Firmware/docs/payload.md) e [roteiro de bancada](Firmware/docs/teste_bancada.md) |
| [Mecânica](Mec%C3%A2nica) | caixa de campo para impressão 3D (STL e STEP) e montagem 3D interativa |
| [Simulação](Simula%C3%A7%C3%A3o) | três nós executando o firmware e enviando ao mesmo gateway |
| [Docs](Docs) | [cálculos](Docs/calculations.md), [decisões](Docs/design-decisions.md), [PCB](Docs/pcb.md) e [verificação do esquemático](Docs/schematic-verification.md) |
| [Datasheets](Datasheets) | links para os documentos dos componentes |

## Antes de usar

- Confira a polaridade da bateria: o conector JST PH não tem padrão entre fornecedores.
- Use bateria com circuito de proteção. A placa não mede a temperatura dela: não carregue abaixo de 0 °C nem acima de 45 °C.
- Ligue a antena antes de transmitir.
- O contato do pluviômetro precisa estar aberto ao ligar ou resetar. Fechado, pode impedir a partida.

## Situação e próximos passos

Esquemático, placa e firmware estão prontos no computador. **Nada foi fabricado nem testado em bancada.** A conferir no primeiro protótipo:

- corrente em sono, com meta abaixo de 100 µA;
- carga pelo painel com pouco sol (ver [limitações](Docs/design-decisions.md#limitações-conhecidas));
- partida e tensão do boost de 12 V com a sonda ligada;
- casamento da antena com analisador de rede (C14, C15 e R18);
- alcance e entrega dos pacotes com um gateway AU915.
