# Cálculos

Valores de projeto. Nada aqui foi medido em bancada: erros, correntes e temperaturas são contas com os limites dos datasheets.

## Orçamento de erro

O primeiro número soma todos os limites máximos ao mesmo tempo. O segundo é a soma quadrática, mais próxima do que se espera de uma placa qualquer.

| Entrada | Sem calibração, 25 °C | Sem calibração, 0 a 50 °C | Calibrada, 25 °C | Calibrada, 0 a 50 °C | Ruído, pico a pico |
|---|---|---|---|---|---|
| PT100 a 100 °C | ±0,440 / ±0,217 °C | ±0,572 / ±0,238 °C | ±0,040 / ±0,040 °C | ±0,172 / ±0,106 °C | 0,0097 °C |
| PT100 a 600 °C | ±0,990 / ±0,548 °C | ±1,337 / ±0,608 °C | ±0,047 / ±0,047 °C | ±0,393 / ±0,267 °C | 0,0115 °C |
| PT1000 a 100 °C | ±0,356 / ±0,205 °C | ±0,484 / ±0,227 °C | ±0,032 / ±0,032 °C | ±0,160 / ±0,103 °C | 0,0063 °C |
| Junta fria (PT1000 no borne) a 25 °C | ±0,284 / ±0,160 °C | ±0,383 / ±0,177 °C | ±0,031 / ±0,031 °C | ±0,131 / ±0,082 °C | 0,0061 °C |
| Termopar K a 500 °C | ±1,752 / ±0,774 °C | ±2,117 / ±0,796 °C | ±0,555 / ±0,503 °C | ±0,920 / ±0,536 °C | 0,0108 °C |
| 4-20 mA com 4 mA | ±7,614 / ±4,609 µA | ±9,527 / ±4,784 µA | ±1,002 / ±1,002 µA | ±2,915 / ±1,629 µA | 0,1190 µA |
| 4-20 mA com 20 mA | ±33,582 / ±22,512 µA | ±43,095 / ±23,410 µA | ±1,002 / ±1,002 µA | ±10,515 / ±6,500 µA | 0,1190 µA |

- **O erro do próprio sensor não entra.** Um PT100 classe B tem ±0,8 °C a 100 °C e um termopar K classe 1 tem ±2 °C a 500 °C: sem calibração, a placa já erra menos que o sensor.
- Sem calibração, o que mais pesa no RTD é o resistor de referência R15; no laço, o shunt; no termopar, a junta fria.
- A calibração tira os erros fixos. Sobram a não linearidade, a deriva com a temperatura e a diferença entre o sensor da junta fria e o borne.
- Essa diferença foi **estimada** em 0,5 °C e precisa ser medida. O valor cobre o uso normal; com um laço em curto ela pode passar disso ([Calor na junta fria](#calor-na-junta-fria)).
- A fuga dos supressores (50 nA) é especificada a 36 V. Aqui eles veem menos de 3 V, então a parcela é pessimista.
- O ruído vem das tabelas do ADS124S08 com chop global e 20 amostras por segundo.

As parcelas de cada linha estão no fim deste arquivo e saem de [error_budget.py](error_budget.py): `python error_budget.py`.

## Calor na junta fria

O termopar é compensado com a temperatura de RT1. O erro é a diferença entre RT1 e o borne, não o aquecimento dos dois.

**É uma estimativa, não uma medida.** A conta usa o cobre das quatro camadas lido dos Gerbers, os furos metalizados, o FR-4 e o ar parado. As faixas vêm de três condições: 9 W/m²K por face sem perda pelos fios, 9 e 5 W/m²K com 3,5 mW/K por fio (0,9 nos fios do termopar). A caixa e o corpo do borne não entram.

| Situação | RT1 − borne, primeira disposição | RT1 − borne, placa atual |
|---|---|---|
| Laço 1 em curto com 24 V | 3,0 a 4,0 °C | −0,2 a 0,7 °C |
| Laço 2 em curto com 24 V | 0,9 a 1,8 °C | 0,1 a 0,9 °C |
| Os dois em curto | 3,8 a 5,8 °C | −0,2 a 1,5 °C |
| Uso normal, 2 x 20 mA | 0,3 a 0,6 °C | 0,1 a 0,4 °C |
| Só o isolador e o buck | 0,1 a 0,2 °C | 0,1 a 0,3 °C |

- Nas três linhas de curto entra só o calor do laço. Some a última linha para ter o total: no pior caso, 1,8 °C com os dois em curto.
- Na primeira disposição U6 ficava a 6,5 mm de RT1; agora fica a 22,8 mm.
- O isolador e o buck pesam até 0,1 °C a mais do que antes, porque RT1 ficou um pouco mais perto do isolador.
- A calibração com a caixa fechada e os laços em uso tira a parte fixa do uso normal, mas não a do curto.

## RTD

- Corrente de 250 µA, que passa pelo sensor e volta por R15 (4,02 kΩ): referência de 250 µA × 4020 = 1,005 V. O resultado é a razão entre as duas tensões, então o erro da corrente não aparece.
- Fundo de escala: PT100 com ganho 8, 4020 / 8 = 502 Ω (o sensor chega a 390 Ω a 850 °C). PT1000 com ganho 1, 4020 Ω (3137 Ω a 600 °C).
- Autoaquecimento: (250 µA)² × 390 Ω = 24 µW no PT100 e 0,2 mW no PT1000 a 600 °C.
- Tensão disponível para a fonte de corrente, pior caso (PT1000 a 600 °C): 250 µA × (3 kΩ + 3137 Ω + 4020 Ω) = 2,54 V. A fonte aceita até AVDD − 0,4 V. Com 3,0 V de AVDD, o mínimo aceito pelo firmware, sobram 60 mV. É por isso que o PT1000 vai só até 600 °C.
- Entrada do amplificador: o fio S− fica 1,005 V acima do AGND, dentro da faixa de modo comum.

## Termopar

- Ganho 32 com referência de 2,5 V: fundo de escala de ±78 mV. O maior sinal é o do tipo J a 1200 °C, 69,6 mV.
- O lado negativo recebe metade de AVDD (VBIAS), para o sinal ficar no meio da faixa do amplificador.
- Teste de fio solto: 10 µA pelas duas proteções de 3 kΩ dão 60 mV, mais até 10 mV para cada kΩ do sensor. Fio aberto leva a entrada ao trilho. O limite é 500 mV.

## 4-20 mA

- Shunt de 49,9 Ω: 0,2 V a 4 mA e 1,0 V a 20 mA. Com referência de 2,5 V, a medida vai até 50 mA.
- Limitador: LM317M com 33,2 Ω, 1,25 V / 33,2 Ω = 37,7 mA; de 36,1 a 39,2 mA com as tolerâncias. A corrente mínima de regulação do LM317M (10 mA no pior caso) não importa, porque abaixo do limite ele só conduz.
- Queda no laço a 20 mA: 1,0 V no shunt, 0,66 V nos 33,2 Ω, cerca de 0,4 V no diodo e cerca de 2 V no LM317M, **de 4 a 4,5 V no total**. O transmissor precisa funcionar com a fonte menos esse valor.
- Laço em curto com 24 V: 37 mA × 24 V ≈ 0,9 W no LM317M. Com 60 a 78 °C/W, a junção sobe de 56 a 73 °C, sem cortar até cerca de 50 °C de ambiente. Se passar, a proteção térmica da peça atua.

## Proteção das entradas

- Cada entrada tem 3 kΩ em 1206 antes do conversor e um supressor ESD2CANFD36 no borne.
- Um fio de 24 V ligado por engano a uma entrada injeta (24 − 4) / 3 kΩ ≈ 7 mA, abaixo dos 10 mA que o ADS124S08 aceita nos pinos, e dissipa 0,15 W no resistor.
- Essa corrente sobe pelo AVDD. O TL431 a absorve e limita AVDD a 3,77 V (de 3,69 a 3,85 V). O máximo absoluto do DVDD é 3,9 V e a operação normal vai até 3,6 V: a peça não estraga, mas a medida nessa condição não é garantida, e o firmware avisa.

## Filtros e tempos

- Entradas de RTD e termopar: 2 × 3 kΩ com 10,5 nF, 63 µs. Para acomodar 24 bits são precisos 17 constantes, 1,07 ms. O firmware espera 4 ms.
- Conversão de 20 amostras por segundo com chop: 113 ms por canal. O filtro do conversor rejeita 50 e 60 Hz nessa taxa.
- Varredura completa com testes de fio: 720 ms, medidos na simulação.

## Alimentação

| Item | Conta |
|---|---|
| Entrada | 9 a 30 V no borne; o diodo tira cerca de 0,7 V |
| Supressor SMAJ33CA | grampeia em até 53,3 V, abaixo dos 65 V do LMR36506 |
| Ondulação no indutor de 15 µH, 24 V, 1 MHz | 3,3 × (1 − 3,3/24) / (15 µH × 1 MHz) = 0,19 A |
| Saída isolada | até 60 mA do ISOW7741; o conversor e o divisor usam menos de 3 mA |
| Leitura de VIN | divisor de 11 vezes: 30 V viram 2,7 V |

## Tolerância dos limites

| Limite do firmware | Valor | Margem |
|---|---|---|
| Laço aberto | 1 mA | a menor corrente válida é 3,6 mA |
| Sobrecarga do laço | 30 mA | limitador a partir de 36,1 mA; o transmissor em falha para em cerca de 23 mA |
| RTD em curto | 10 % de R0 | −200 °C ainda são 18,5 % |
| AVDD e DVDD | 3,0 a 3,65 V | a saída do ISOW7741 é de 3,3 V ± 5 %: 3,14 a 3,47 V |
| Entrada, medida depois do diodo | 7,7 e 30 V, com 0,3 V de histerese | 9 V no borne menos 0,8 V do diodo e 1,8 % do divisor ainda são 8,05 V |

# Parcelas do orçamento

### PT100 a 100 °C (138,51 Ω, ganho 8)

| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |
|---|---|---|---|
| R15, referência de 4,02 kΩ (0,05 %, 10 ppm/°C) | 0,1826 | 0,0913 | sim |
| Ganho do conversor (120 ppm, 4 ppm/°C) | 0,0438 | 0,0365 | sim |
| Não linearidade (15 ppm) | 0,0397 | 0,0000 | não |
| Offset com chop (2 µV, 10 nV/°C) | 0,0211 | 0,0026 | sim |
| Corrente de entrada em 2 × 3 kΩ (1 nA) | 0,0633 | 0,0016 | sim |
| Corrente de REFP0 em R16 (15 nA) | 0,0164 | 0,0000 | sim |
| Fuga de D10 no nó F− (50 nA) | 0,0730 | 0,0000 | sim |

| Resultado (°C) | Soma dos máximos | Soma quadrática |
|---|---|---|
| Sem calibração, 25 °C | ±0,440 | ±0,217 |
| Sem calibração, 0 a 50 °C | ±0,572 | ±0,238 |
| Calibrada, 25 °C | ±0,040 | ±0,040 |
| Calibrada, 0 a 50 °C | ±0,172 | ±0,106 |

Ruído: 0,0097 °C de pico a pico (6,6 vezes o valor eficaz).

### PT100 a 600 °C (313,71 Ω, ganho 8)

| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |
|---|---|---|---|
| R15, referência de 4,02 kΩ (0,05 %, 10 ppm/°C) | 0,4878 | 0,2439 | sim |
| Ganho do conversor (120 ppm, 4 ppm/°C) | 0,1171 | 0,0976 | sim |
| Não linearidade (15 ppm) | 0,0469 | 0,0000 | não |
| Offset com chop (2 µV, 10 nV/°C) | 0,0249 | 0,0031 | sim |
| Corrente de entrada em 2 × 3 kΩ (1 nA) | 0,0746 | 0,0019 | sim |
| Corrente de REFP0 em R16 (15 nA) | 0,0437 | 0,0000 | sim |
| Fuga de D10 no nó F− (50 nA) | 0,1951 | 0,0000 | sim |

| Resultado (°C) | Soma dos máximos | Soma quadrática |
|---|---|---|
| Sem calibração, 25 °C | ±0,990 | ±0,548 |
| Sem calibração, 0 a 50 °C | ±1,337 | ±0,608 |
| Calibrada, 25 °C | ±0,047 | ±0,047 |
| Calibrada, 0 a 50 °C | ±0,393 | ±0,267 |

Ruído: 0,0115 °C de pico a pico (6,6 vezes o valor eficaz).

### PT1000 a 100 °C (1385,05 Ω, ganho 1)

| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |
|---|---|---|---|
| R15, referência de 4,02 kΩ (0,05 %, 10 ppm/°C) | 0,1826 | 0,0913 | sim |
| Ganho do conversor (120 ppm, 4 ppm/°C) | 0,0438 | 0,0365 | sim |
| Não linearidade (15 ppm) | 0,0318 | 0,0000 | não |
| Offset com chop (2 µV, 10 nV/°C) | 0,0021 | 0,0003 | sim |
| Corrente de entrada em 2 × 3 kΩ (1 nA) | 0,0063 | 0,0002 | sim |
| Corrente de REFP0 em R16 (15 nA) | 0,0164 | 0,0000 | sim |
| Fuga de D10 no nó F− (50 nA) | 0,0730 | 0,0000 | sim |

| Resultado (°C) | Soma dos máximos | Soma quadrática |
|---|---|---|
| Sem calibração, 25 °C | ±0,356 | ±0,205 |
| Sem calibração, 0 a 50 °C | ±0,484 | ±0,227 |
| Calibrada, 25 °C | ±0,032 | ±0,032 |
| Calibrada, 0 a 50 °C | ±0,160 | ±0,103 |

Ruído: 0,0063 °C de pico a pico (6,6 vezes o valor eficaz).

### PT1000 da junta fria a 25 °C (1097,35 Ω, ganho 1)

| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |
|---|---|---|---|
| R15, referência de 4,02 kΩ (0,05 %, 10 ppm/°C) | 0,1414 | 0,0707 | sim |
| Ganho do conversor (120 ppm, 4 ppm/°C) | 0,0339 | 0,0283 | sim |
| Não linearidade (15 ppm) | 0,0311 | 0,0000 | não |
| Offset com chop (2 µV, 10 nV/°C) | 0,0021 | 0,0003 | sim |
| Corrente de entrada em 2 × 3 kΩ (1 nA) | 0,0062 | 0,0002 | sim |
| Corrente de REFP0 em R16 (15 nA) | 0,0127 | 0,0000 | sim |
| Fuga de D10 no nó F− (50 nA) | 0,0566 | 0,0000 | sim |

| Resultado (°C) | Soma dos máximos | Soma quadrática |
|---|---|---|
| Sem calibração, 25 °C | ±0,284 | ±0,160 |
| Sem calibração, 0 a 50 °C | ±0,383 | ±0,177 |
| Calibrada, 25 °C | ±0,031 | ±0,031 |
| Calibrada, 0 a 50 °C | ±0,131 | ±0,082 |

Ruído: 0,0061 °C de pico a pico (6,6 vezes o valor eficaz).

### Termopar K a 500 °C (20,644 mV, 42,6 µV/°C, ganho 32)

| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |
|---|---|---|---|
| Referência de 2,5 V (0,05 %, 8 ppm/°C) | 0,2423 | 0,0969 | sim |
| Ganho do conversor (120 ppm, 4 ppm/°C) | 0,0582 | 0,0485 | sim |
| Não linearidade (15 ppm) | 0,0550 | 0,0000 | não |
| Offset com chop (2 µV, 10 nV/°C) | 0,0469 | 0,0059 | sim |
| Corrente de entrada em 2 × 3 kΩ (1 nA) | 0,1408 | 0,0035 | sim |
| RT1, sensor da junta fria (F0,3) | 0,4250 | 0,1250 | sim |
| Medição de RT1 | 0,2839 | 0,0852 | sim |
| Diferença entre RT1 e o borne (estimada em 0,5 °C) | 0,5000 | 0,0000 | não |

| Resultado (°C) | Soma dos máximos | Soma quadrática |
|---|---|---|
| Sem calibração, 25 °C | ±1,752 | ±0,774 |
| Sem calibração, 0 a 50 °C | ±2,117 | ±0,796 |
| Calibrada, 25 °C | ±0,555 | ±0,503 |
| Calibrada, 0 a 50 °C | ±0,920 | ±0,536 |

Ruído: 0,0108 °C de pico a pico (6,6 vezes o valor eficaz).

### 4-20 mA com 4 mA

| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |
|---|---|---|---|
| Shunt de 49,9 Ω (0,1 %, 10 ppm/°C) | 4,0000 | 1,0000 | sim |
| Referência de 2,5 V (0,05 %, 8 ppm/°C) | 2,0000 | 0,8000 | sim |
| Ganho do conversor (120 ppm, 1 ppm/°C) | 0,4800 | 0,1000 | sim |
| Não linearidade (10 ppm) | 1,0020 | 0,0000 | não |
| Offset com chop (2 µV, 10 nV/°C) | 0,0401 | 0,0050 | sim |
| Corrente de entrada em 3 kΩ (0,5 nA + 1 nA/V) | 0,0421 | 0,0075 | sim |
| Fuga de D12 (50 nA) | 0,0500 | 0,0000 | sim |

| Resultado (µA) | Soma dos máximos | Soma quadrática |
|---|---|---|
| Sem calibração, 25 °C | ±7,614 | ±4,609 |
| Sem calibração, 0 a 50 °C | ±9,527 | ±4,784 |
| Calibrada, 25 °C | ±1,002 | ±1,002 |
| Calibrada, 0 a 50 °C | ±2,915 | ±1,629 |

Ruído: 0,1190 µA de pico a pico (6,6 vezes o valor eficaz).

### 4-20 mA com 20 mA

| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |
|---|---|---|---|
| Shunt de 49,9 Ω (0,1 %, 10 ppm/°C) | 20,0000 | 5,0000 | sim |
| Referência de 2,5 V (0,05 %, 8 ppm/°C) | 10,0000 | 4,0000 | sim |
| Ganho do conversor (120 ppm, 1 ppm/°C) | 2,4000 | 0,5000 | sim |
| Não linearidade (10 ppm) | 1,0020 | 0,0000 | não |
| Offset com chop (2 µV, 10 nV/°C) | 0,0401 | 0,0050 | sim |
| Corrente de entrada em 3 kΩ (0,5 nA + 1 nA/V) | 0,0901 | 0,0075 | sim |
| Fuga de D12 (50 nA) | 0,0500 | 0,0000 | sim |

| Resultado (µA) | Soma dos máximos | Soma quadrática |
|---|---|---|
| Sem calibração, 25 °C | ±33,582 | ±22,512 |
| Sem calibração, 0 a 50 °C | ±43,095 | ±23,410 |
| Calibrada, 25 °C | ±1,002 | ±1,002 |
| Calibrada, 0 a 50 °C | ±10,515 | ±6,500 |

Ruído: 0,1190 µA de pico a pico (6,6 vezes o valor eficaz).
