# Cálculos

Valores de catálogo lidos nos datasheets listados em [Datasheets](../Datasheets). Nada aqui foi medido em bancada.

## 1. Entrada de 9 a 36 V

| Item | Conta | Limite | Situação |
|---|---|---|---|
| TVS D1 (SMCJ36CA) em regime | VRWM = 36 V, VBR ≥ 40,0 V | entrada máxima de 36 V | não conduz em operação |
| Grampo de D1 | 58,1 V com 25,8 A | buck U1: 65 V em operação, 70 V absoluto | folga de 6,9 V |
| Grampo de D1 | 58,1 V | DRV8803: 60 V recomendado, 65 V absoluto | folga de 1,9 V e 6,9 V |
| Grampo de D1 | 58,1 V | C1: 63 V; C2 a C4: 100 V | atende |
| Q1, surto negativo com a placa energizada | 36 V + 58,1 V ≈ 94 V entre D e S | 100 V | atende, com folga pequena |
| Vgs de Q1 | limitado pelo zener D2 em 12 V | ±20 V | atende |
| Corrente em R1 e D2 a 36 V | (36 − 12) / 10 k = 2,4 mA; 58 mW em R1 | 0805: 125 mW | atende |
| Corrente em R1 e D2 no grampo | (58,1 − 12) / 10 k = 4,6 mA; 212 mW em R1 | só durante o surto | atende |
| Vgs com 9 V na entrada | −9 V | RDS(on) especificado a −4,5 V | Q1 totalmente ligado |
| Perda em Q1 com 2,15 A | 2,15² × 0,043 = 0,20 W | RθJA ≤ 50 °C/W | cerca de 10 °C |

O grampo do TVS a 58,1 V vale para o pulso de 10/1000 µs com 25,8 A. Um surto de corrente maior sobe essa tensão.

**Fusível F1 (3 A).** Corrente máxima prevista: 2 A nas saídas + 0,15 A da placa = 2,15 A, ou 72 % do nominal.
Na energização a 36 V, os capacitores de entrada (cerca de 51 µF) dão I²t ≈ C·V² / (2·R). Com 0,2 Ω no caminho: 0,17 A²s, contra 1,65 A²s do fusível.

## 2. Buck de 3,3 V (LMR36506R3, 1 MHz)

| Item | Conta | Limite |
|---|---|---|
| Tempo ligado a 36 V | 3,3 / 36 / 1 MHz = 92 ns | mínimo de 80 ns (pior caso) |
| Entrada em que a frequência começa a cair | 3,3 / (80 ns × 1 MHz) ≈ 41 V | só ocorre em surto |
| Ondulação em L1 a 36 V | 3,3 × (1 − 3,3/36) / (15 µH × 1 MHz) = 0,20 A | |
| Pico em L1 com 0,6 A | 0,6 + 0,10 = 0,70 A | Isat de 3,3 A; limite do CI de 1,11 A |

**Consumo em 3,3 V**

| Bloco | Típico | Pior caso |
|---|---|---|
| MCU a 64 MHz com periféricos | 15 mA | 30 mA |
| CAN (dominante, com 60 Ω) | 35 mA | 60 mA (130 mA em falha) |
| RS-485 (com 54 Ω) | 45 mA | 70 mA |
| LEDs, pull-ups e polarização | 12 mA | 20 mA |
| **Total** | **cerca de 110 mA** | **180 mA (250 mA em falha)** |

O buck entrega 600 mA. As linhas de consumo do MCU e do RS-485 são estimativas, não valores garantidos.

## 3. Medida da tensão de entrada

VIN_SENSE = VIN × 10 / (180 + 10) = VIN / 19. Resulta em 0,47 V com 9 V, 1,26 V com 24 V, 1,89 V com 36 V e 3,06 V com 58,1 V. O fundo de escala é 62,7 V.
A impedância vista pelo ADC é 9,5 kΩ e C11 (100 nF) fornece a carga de amostragem. Filtro em cerca de 170 Hz.

## 4. Entradas digitais

Caminho: 2 × 2,2 kΩ → zener de 4,7 V → LED do opto com 10 kΩ em paralelo.

I = (VIN − 4,7 − 1,15) / 4,4 k; o resistor de 10 kΩ leva cerca de 0,12 mA.

| VIN | Corrente de entrada | Potência em cada 2,2 kΩ (1206, 250 mW) |
|---|---|---|
| 9 V | 0,7 mA | 1 mW |
| 15 V | 2,1 mA | 10 mW |
| 24 V | 4,1 mA | 37 mW |
| 36 V | 6,9 mA | 103 mW |
| −36 V | 7,9 mA por D10 e D9 | 136 mW |

**Ligado a 9 V.** No pior caso sobram cerca de 0,46 mA no LED. O coletor precisa só de 3,3 / 47 k = 0,07 mA. O TCMT4106 tem CTR mínimo de 100 % a 5 mA. Com a queda do CTR em corrente baixa, temperatura e envelhecimento, a estimativa ainda dá cerca de 0,15 mA, o dobro do necessário. O datasheet não garante CTR a 0,5 mA: essa é uma estimativa pelas curvas típicas.

**Desligado até 5 V.** Com o zener no mínimo (4,47 V), sobram 0,53 V, abaixo da tensão de condução do LED.

**Faixa de transição.** Entre 5 V e 7,5 V o estado não é garantido. Não há relação com os tipos da norma IEC 61131-2: o limiar foi escolhido para a faixa de 9 a 36 V.

**Tempo de resposta.** Na descida da corrente, 47 kΩ × 10 nF = 0,47 ms. O firmware deve filtrar mais alguns milissegundos.

**Fuga.** 1 µA de corrente de escuro a 85 °C × 47 kΩ = 47 mV. Não altera o nível.

## 5. Saídas

| Item | Conta | Limite |
|---|---|---|
| Perda no DRV8803 com 4 × 0,5 A | 4 × 0,5² × 0,8 Ω = 0,8 W | cerca de 32 °C acima do ambiente (39,6 °C/W, com pad térmico) |
| Corrente por canal | 0,5 A | proteção entre 2,3 e 3,8 A |
| Tensão na saída ao desligar carga indutiva | VM + cerca de 1 V | 60 V |
| LED de saída a 24 V | (24 − 2) / 15 k = 1,5 mA | |
| LED de saída a 36 V | 2,3 mA; 77 mW em 15 kΩ | 1206: 250 mW |

A proteção do DRV8803 atua bem acima de 0,5 A. Uma sobrecarga de 1 a 2 A em um canal não é interrompida por ele; o limite de 2 A no total é do fusível e do projeto.

**Carga indutiva.** Com VCLAMP em +24V, a corrente circula pelo diodo interno (1 A contínuo, 2 A de pico) e pela própria carga. O desligamento de relés e solenoides fica mais lento do que com grampo por zener. A energia fica na carga e não sobe a tensão do barramento.

## 6. Estado durante o reset

| Sinal | Quem define o nível | Efeito |
|---|---|---|
| DO_EN_N | R31 (4,7 kΩ a 3,3 V) | saídas desligadas |
| DO1 a DO4 | pull-down de 100 kΩ do DRV8803 | saídas desligadas, mesmo sem 3,3 V |
| CAN_STB | pull-up interno do TCAN3413 | transceptor em standby |
| CAN_TX | pull-up interno do TCAN3413 | recessivo |
| RS485_DE | R12 (10 kΩ a GND) | driver em alta impedância |

Com R31 em 4,7 kΩ e o pull-down interno de nENBL em 100 kΩ: 3,3 × 100 / 104,7 = 3,15 V, acima do VIH de 2 V.
Sem 3,3 V e com 24 V presente, DO_EN_N cai a 0, mas INx também está em 0: as saídas seguem desligadas.

## 7. CAN e RS-485

- **Terminação:** 120 Ω em 1206. Com 2 V diferenciais em CAN: 33 mW; com 3,3 V em RS-485: 91 mW.
- **Polarização do RS-485:** 390 Ω a 3,3 V e 390 Ω a GND, com 60 Ω de terminação na rede. Repouso de 3,3 × 60 / 840 = 0,236 V, acima dos 0,2 V da norma.
- **Carga vista pelo driver:** 60 Ω ∥ 780 Ω = 55,7 Ω, acima dos 54 Ω de teste.
- **Curto com 24 V:** os transceptores suportam (±58 V e ±70 V) e os TVS têm 36 V de trabalho. Os resistores de terminação e de polarização não suportam: com os jumpers fechados e 24 V entre A e B, R11 dissiparia 4,8 W.
- **Surto:** o ESD2CANFD36 grampeia em 47 V a 1 A e 61 V a 3,1 A. Acima de 58 V o TCAN3413 sai do limite absoluto, então 3,1 A de surto excede o que o CAN suporta.

## 8. Cristal de 16 MHz

CL = 12 pF / 2 + cerca de 4 pF de trilhas = 10 pF, igual ao CL do cristal.
gm crítico = 4 × 80 Ω × (2π × 16 MHz)² × (5 pF + 10 pF)² = 0,73 mA/V. O HSE exige no máximo 1,5 mA/V. Atende.
A mesma conta com a versão de 18 pF daria 1,71 mA/V e não atenderia. O sufixo **-10-** do código é obrigatório.
