# Cálculos

Valores típicos e máximos vêm dos datasheets em [datasheets.md](../Datasheets/README.md). **São contas, não medidas.**

## Corrente dos LEDs

O IS31FL3733 acende uma linha por vez, 12 linhas por volta. Cada LED recebe corrente durante 1/12,75 do tempo.

| Item | Conta | Resultado |
|---|---|---|
| Corrente de pico com R17 = 43 kΩ, ganho máximo | 840 / 43 | 19,5 mA |
| Ganho usado pelo firmware, 163 de 255 | 19,5 x 163 / 256 | 12,4 mA |
| Média por LED com PWM no máximo | 12,4 / 12,75 | 0,98 mA |
| Linha mais carregada, 14 LEDs | 14 x 12,4 | 174 mA, por 1/12 do tempo |

O pico de 19,5 mA fica abaixo dos 20 mA em que o LED é especificado, mesmo se o firmware errar o ganho.

### Limite de corrente

Os 137 LEDs acesos no máximo pediriam 134 mA. O firmware soma o PWM de todos antes de cada quadro e reduz o conjunto quando a soma passa de 13.000:

13.000 / 255 x 0,98 mA = **50 mA**

- 48 flocos parados ficam dentro do limite.
- Depois de 30 s sem movimento o brilho cai para cerca de um terço (16 mA).
- Com bateria baixa o brilho cai pela metade.
- Na pior falha imaginável, tudo aceso com ganho máximo, seriam 209 mA: abaixo dos 500 mA que a célula aceita.

### Cintilação

Cada varredura completa leva cerca de 1,65 ms, ou 600 varreduras por segundo. O olho não percebe. A imagem é renovada 50 vezes por segundo.

### Bateria descarregada

O driver precisa de cerca de 0,25 V entre a alimentação e o LED. Com LED típico a corrente se mantém até perto de 3,5 V na bateria. Um LED com a queda no máximo do datasheet (4,0 V) perde brilho antes. É perda de brilho, não defeito.

## Carga da bateria

| Item | Conta | Resultado |
|---|---|---|
| Corrente nominal, R3 = 4,02 kΩ | 890 / 4020 | 221 mA |
| Pior caso: fator máximo e resistor em −1 % | 975 / 3980 | 245 mA |
| Limite da célula | | 250 mA |
| Pré-carga abaixo de 3,0 V | 88 / 4020 | 22 mA |
| Fim da carga | 10 % | 22 mA |
| Tempo até encher | 500 / 221 mais o trecho final | cerca de 3 h |
| Tempo máximo do carregador | interno | 4 a 6 h |

- **USB:** a placa começa pedindo no máximo 100 mA e passa a 500 mA quando o firmware assume. Com carga e uso juntos, a simulação mostra 241 mA.
- **Uso durante a carga:** o carregador alimenta a placa pelo USB e a bateria em separado, então a corrente dos LEDs não engana o fim da carga.
- **Tensão alta no USB:** acima de 10,5 V a entrada é bloqueada; D1 segura surtos em 24,4 V, abaixo dos 28 V que o carregador suporta.

### Temperatura da célula

A célula só pode ser carregada de 10 a 45 °C. O carregador, sozinho, aceita de 0 a 50 °C com este termistor. O firmware lê o mesmo termistor e fecha a janela em **11 a 44 °C**, já contando a tolerância da corrente de medida. Com o termistor solto ou em curto, o próprio carregador para.

A vigilância vale também com o globo desligado no USB: a medida é feita a cada 100 ms e, sem medida válida, a carga fica bloqueada. Restam os instantes em que o programa não está rodando: a partida e um travamento, que o watchdog encerra em cerca de 2 s. Neles vale a janela do próprio carregador, de 0 a 50 °C.

## Bateria vazia

| Proteção | Tensão | O que acontece |
|---|---|---|
| Firmware, aviso | 3,55 V | metade do brilho |
| Firmware, corte | 3,45 V por 1 s | apaga tudo e dorme; o botão só mostra o aviso, o USB liga |
| Circuito da própria célula | 2,75 V | desconecta a célula |

## Autonomia

Célula de 500 mAh, valores típicos:

| Situação | Consumo | Duração |
|---|---|---|
| Brilho cheio, sem música | 50 + 2 (driver) + 2 (resto) = 54 mA | 9 h |
| Brilho reduzido | 20 mA | 25 h |
| Com música | 62 mA | 8 h |

O corte em 3,45 V deixa um pouco de carga na célula: conte com 10 a 15 % a menos.

Uma sacudida gasta 30 s em brilho cheio e 60 s em brilho reduzido até dormir: 0,78 mAh. Uma carga dá para **cerca de 600 sacudidas**.

### Dormindo

| Parte | Típico | Máximo |
|---|---|---|
| Carregador, pela bateria | 4,3 µA | 6,5 µA |
| Regulador | 1,6 µA | 4 µA |
| STM32G031 em Stop 1, com relógio | 3,7 µA | 18 µA |
| Acelerômetro a 25 Hz | 3 µA | sem valor máximo no datasheet |
| Driver dos LEDs desligado | 2 µA | 5 µA |
| Amplificador desligado | abaixo de 1 µA | 1 µA |
| Divisor da bateria | 2 µA | 2,1 µA |
| **Soma** | **cerca de 18 µA** | **cerca de 40 µA** |

Só por essa conta seriam 3 anos (típico) ou 1,4 ano (máximo). Na prática quem manda é a autodescarga da célula: recarregue a cada poucos meses.

## Som

| Item | Conta | Resultado |
|---|---|---|
| Sinal na entrada do amplificador | 3 V x 1 / 11 | 0,27 V de pico a pico |
| Ganho fixo | 23,5 dB | 15 vezes |
| Potência em 8 Ω | (2,05 V)² / (2 x 8) | 0,26 W |
| Limite do alto-falante | | 0,8 W |
| Filtro do PWM de 62,5 kHz | R13, R14 e C16 | corte em 8 kHz |

## Calor

Pior caso de cada peça, com a resistência térmica do datasheet. A placa é menor que a do ensaio, então a subida real será maior.

| Peça | Potência | Subida estimada |
|---|---|---|
| U1, carregando célula quase vazia com a placa em uso, USB em 5,25 V | 0,61 W | 27 °C |
| U1, situação comum | 0,33 W | 15 °C |
| U4, 50 mA nos LEDs | 0,07 W | 3 °C |
| U6, som no máximo | 0,08 W | 9 °C |
| U2 | 0,005 W | 1 °C |

- U1 tem 2 vias térmicas sob o chip e U4 tem 3, menos do que os fabricantes sugerem. Com essas potências basta. Se U1 esquentar demais, ele mesmo reduz a carga a 125 °C.
- O termistor fica preso à célula, longe de U1.

## Trilhas

Subida de temperatura pela fórmula da IPC-2221. Cobre de 35 µm nas faces e 15,2 µm nas camadas internas.

| Trecho | Largura mínima | Corrente | Subida |
|---|---|---|---|
| VBUS, face inferior | 0,254 mm | 315 mA | 1 °C |
| VBAT, camada interna, 6 mm de comprimento | 0,254 mm | 245 mA | 10 °C |
| VSYS, face inferior | 0,254 mm | 150 mA | menos de 1 °C |
| Linhas dos LEDs | 0,203 mm | 174 mA de pico, 50 mA eficazes | menos de 1 °C |

A maior parte dos caminhos de VBUS, VBAT e VSYS tem de 0,3 a 0,8 mm. A queda ao longo de uma linha de LEDs é de cerca de 15 mV, menor que a diferença entre dois LEDs do mesmo lote.
