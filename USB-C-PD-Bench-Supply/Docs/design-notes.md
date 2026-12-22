# Decisões e cálculos

Valores calculados a partir dos datasheets listados em `Datasheets/`. Nada foi medido.

## Decisões

| Decisão | Motivo |
|---|---|
| CH224K comandado por níveis em CFG1 a CFG3 | Simples e conhecido. A WCH recomenda o CH224A (I2C, informa a corrente do carregador) para projetos novos: é a alternativa para uma próxima revisão. |
| Só USB PD, sem QC nem BC1.2 | DP e DM ficam em curto no CI e soltos no conector, como o datasheet pede nesse caso. |
| 5 V como estado seguro | R3 leva CFG1 a nível alto (5 V) sem depender do MCU. |
| Projeto para 3 A, peças de 5 A | O CH224K não permite confirmar um cabo de 5 A (e-marker). Fusível, conector e medição têm folga, mas o limite declarado é 3 A. |
| Dois MOSFETs P em série, fontes juntas | Um só deixaria o diodo interno conduzir: a saída desligada ainda alimentaria o VBUS, ou o contrário. |
| INA226 mede VOUT, depois da chave | Mostra a tensão real no borne. O VBUS é medido à parte pelo ADC. |
| Corte por ALERT com diodo | Desliga a saída sem esperar o laço do firmware, desde que o INA226 esteja configurado. |
| Sem partida suave | Simplicidade. O efeito está em Pendências. |

## Pontos críticos

### Tensão pedida com o MCU em reset ou desligado

Os GPIOs do STM32 ficam em alta impedância (exceto os pinos de SWD). R3 (10 kΩ) leva CFG1 ao VDD do CH224K, o que corresponde a 5 V. R8 e R9 seguram CFG2 e CFG3 em 0. R22 mantém Q3 cortado e a saída desligada.

O datasheet antigo do CH224K avisa que CFG1 solto pode resultar em 20 V. Por isso todo o VBUS suporta 20 V, e a saída não depende dessa negociação.

### Limites do CH224K com VBUS de 20 V

| Pino | Limite absoluto | No circuito |
|---|---|---|
| VDD | 3,6 V, até 30 mA de absorção | regulador shunt interno de 3,3 V, por R1 |
| VBUS | 13,5 V | 10 kΩ em série (R2), como na referência de 20 V da WCH |
| CFG1, CC1, CC2 | 8 V | até 3,3 V em CFG1; CC protegido por D2 |
| CFG2, CFG3, DP, DM | VDD + 0,5 V | 3,3 V do MCU por 1 kΩ (R4, R7) |

R1 a 21 V: (21 − 3,3) / 1 kΩ = 17,7 mA e 0,31 W. O resistor é de 0,75 W.

### Vgs dos MOSFETs de saída

Limite do AO4485: ±20 V.

| VBUS | Vgs | Observação |
|---|---|---|
| 5 V | 5 × 22 / (22 + 2,2) = −4,55 V | resistência especificada em −4,5 V: 20 mΩ máx. |
| 20 V | limitado a −12 V por D4 (máx. 12,7 V) | corrente em R21: (20 − 12) / 2,2 kΩ = 3,6 mA |

Perda a 3 A e 5 V: 9 × 20 mΩ = 0,18 W por MOSFET. Com 4,75 V de VBUS, Vgs cai para −4,3 V, um pouco abaixo do ponto especificado.

### INA226 e shunt

- Modo comum: até 36 V em operação e 40 V absoluto. O VBUS nominal é 20 V.
- O grampo da TVS (SMBJ20A) é 32,4 V a 18,5 A, dentro do limite do INA226.
- Fundo de escala: 81,92 mV / 10 mΩ = 8,19 A. A 3 A: 30 mV e 0,09 W. A 5 A: 50 mV e 0,25 W (shunt de 1 W).
- RS1 tem 4 terminais. R18 e R19 saem só dos terminais de sensor.

### Buck de 3,3 V

- Entrada de 3,8 a 32 V, máximo absoluto 35 V.
- Ondulação com 20 V e 3,3 µH: (20 − 3,3) × 3,3 / (20 × 3,3 µH × 1,1 MHz) = 0,76 A.
- O exemplo do datasheet usa 3,9 µH. O critério de 30 a 50 % de 2 A dá de 2,5 a 4,2 µH a 20 V, então 3,3 µH serve.
- O grampo da TVS (32,4 V a 18,5 A) fica 2,6 V abaixo do máximo absoluto do buck. A ruptura começa em 22,2 V, acima dos 21 V que o USB PD admite no nível de 20 V.

### Medidas pelo ADC

- VBUS / 11: 5 V dá 0,45 V; 20 V dá 1,82 V; 36 V dá 3,27 V.
- CC por 47 kΩ, sem carregar a linha de forma relevante.

### Corte por sobrecorrente

D5 segura a porta de Q3 em cerca de 0,4 V quando o ALERT baixa. O limiar mínimo do BSS138 é 0,8 V, então Q3 corta. O fusível F1 é a última barreira, para curto-circuito.
