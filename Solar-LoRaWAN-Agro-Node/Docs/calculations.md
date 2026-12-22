# Cálculos

Valores de catálogo lidos nos datasheets listados em [Datasheets](../Datasheets), salvo onde indicado como estimativa. Nada aqui foi medido em bancada.

## 1. Entrada e carga da bateria (BQ24074)

| Item | Conta | Limite | Situação |
|---|---|---|---|
| Corrente de carga | 890 / 1,8 kΩ = 0,49 A (0,44 a 0,54 A) | 1,5 A | atende |
| Limite de entrada | 1550 / 1,5 kΩ = 1,03 A (até 1,15 A) | 1,5 A | D2 é de 1 A: atende com a carga de projeto |
| Temporizador | 10 × 48 s/kΩ × 46,4 kΩ = 6,2 h | | ver abaixo |
| Tensão de operação | painel de 6 V, até 9 V em aberto | 4,35 a 10,2 V | atende |
| Saída com entrada presente | 4,4 V | RT9080: 5,5 V | atende |
| LEDs D4 e D5 | (4,4 − 2,0) / 2,2 kΩ = 1,1 mA | | só com entrada presente |

O fator de 1550 é o do exemplo de aplicação do datasheet; a tabela elétrica traz 1500 a 1720.

**Tempo de carga.** 2600 mAh / 0,49 A = 5,3 h, mais a fase final. Fica perto das 6,2 h do temporizador.

## 2. Regulador de 3,3 V (RT9080-33)

| Item | Conta | Limite |
|---|---|---|
| Perda com 150 mA e entrada em 4,4 V | (4,4 − 3,3) × 0,15 = 0,17 W | |
| Queda a 600 mA | 0,31 V, típica | |
| Bateria em 3,2 V | a saída acompanha a bateria, pouco abaixo de 3,2 V | ESP32-C3: mínimo de 3,0 V |

O firmware deixa de ligar a sonda abaixo de 3,4 V e aumenta o intervalo em quatro vezes abaixo de 3,2 V.

## 3. Boost de 12 V (MT3608)

| Item | Conta | Limite |
|---|---|---|
| Tensão de saída | 0,6 × (1 + 191 / 10) = 12,06 V | C18: 25 V |
| Corrente de entrada com 200 mA e 3,4 V | 12,06 × 0,2 / (0,85 × 3,4) = 0,83 A | |
| Ondulação em L1 | 3,4 × 0,72 / (22 µH × 1,2 MHz) = 0,09 A | |
| Pico em L1 | 0,83 + 0,05 = 0,88 A | 1 A |
| Pico em L1 com sonda de 30 mA | cerca de 0,17 A | 1 A |

O rendimento de 85 % é estimado. O CI só limita a corrente em 4 A, acima do que L1 suporta: em curto na saída, a proteção depende do PTC F1, que é lento.

## 4. Medidas analógicas e chuva

| Item | Conta |
|---|---|
| Bateria | VBAT × 470 / (470 + 470) = VBAT / 2; 4,2 V resulta em 2,1 V |
| Corrente do divisor | 4,2 / 940 kΩ = 4,5 µA |
| Filtro da bateria | 235 kΩ × 100 nF = 24 ms |
| Filtro do sensor de solo | 1 kΩ × 100 nF = 0,1 ms |
| Chuva, contato fechado | 3,3 × 1 / 11 = 0,30 V, nível baixo |
| Chuva, subida | 11 kΩ × 100 nF ≈ 1 ms |

## 5. RS-485

- **Polarização com JP1 aberto:** 3,3 × 12 / (4,7 + 4,7 + 12) = 1,85 V com a carga do próprio SP3485 (12 kΩ). A sonda reduz esse valor.
- **Polarização com JP1 fechado:** 3,3 × 120 / 9520 = 42 mV, abaixo dos 200 mV do receptor.

## 6. Orçamento de energia (estimativa)

**Em sono**

| Item | Corrente |
|---|---|
| ESP32-C3 em deep-sleep | 5 µA |
| RAK3172 em sono | 2 µA |
| RT9080 | 2 µA |
| BQ24074 sem entrada | 4,3 a 6,5 µA |
| Divisor da bateria | 4,5 µA |
| SHT40 em repouso | 0,1 µA |
| **Total** | **cerca de 20 µA, ou 0,5 mAh por dia** |

**Em cada ciclo de medição**

| Fase | Corrente | Tempo | Carga |
|---|---|---|---|
| ESP32-C3 acordado | 25 mA | 3 s | 75 mA·s |
| Sensores em 3,3 V | 10 mA | 1 s | 10 mA·s |
| Sonda de 30 mA em 12 V | 115 mA | 2 s | 230 mA·s |
| Transmissão LoRa | 90 mA | 0,4 s | 36 mA·s |
| Janelas de recepção | 6 mA | 2 s | 12 mA·s |
| **Total** | | | **363 mA·s, ou 0,10 mAh** |

**Autonomia, com uma medição a cada 15 minutos**

| Cenário | Por dia | Bateria de 2600 mAh sem sol |
|---|---|---|
| Com sonda de 12 V | 96 × 0,10 + 0,5 ≈ 10 mAh | cerca de 8 meses |
| Sem sonda | 96 × 0,037 + 0,5 ≈ 4 mAh | mais de 1 ano |

A autonomia não desconta a autodescarga nem a perda de capacidade da bateria. Um painel de 1 W e 6 V dá cerca de 0,16 A: com 4 h de sol equivalente, são perto de 600 mAh por dia, muito acima do consumo.
