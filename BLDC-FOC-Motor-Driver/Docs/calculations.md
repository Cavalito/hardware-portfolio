# Cálculos

Valores de projeto. Nada aqui foi medido em bancada: perdas e temperaturas são estimativas a partir de datasheet.

## Limites de corrente

| Grandeza | Valor | Observação |
|---|---|---|
| Corrente de fase contínua | 10 A de pico (7 A rms) | limite de firmware |
| Corrente de fase de pico | 20 A de pico (14 A rms) por até 2 s | limite de firmware |
| Faixa de medição | ±28 A | ganho 10 V/V, shunt 5 mΩ |
| Corrente de entrada | até 8 A contínuos | limitada por firmware, pelo aquecimento de Q1; fusível de 15 A |
| Tensão de entrada | 12 a 24 V nominais (10 a 28 V) | máximo definido pelo freio, ver abaixo |

## Medição de corrente

VSO = VREF/2 − G·(VSP − VSN), com VREF = 3,3 V, G = 10 V/V e R = 5 mΩ, ou seja, 50 mV/A.
Excursão linear da saída de 0,25 V a VREF − 0,25 V: ±1,40 V, que corresponde a ±28 A.
ADC de 12 bits: 3,3 V / 4096 / 50 mV/A = 16 mA por contagem.
O sentido é invertido: corrente positiva pelo shunt para o GND abaixa a tensão de saída. Depois de energizado, o DRV8323 nasce com ganho 20 V/V, que só mede ±14 A; o firmware precisa gravar 10 V/V antes de ligar a ponte.
Perda em cada shunt a 7 A rms: 7² × 0,005 = 0,25 W (peça de 3 W a 70 °C). No pico de 14 A rms: 0,98 W.

## Perdas na ponte (24 V, 30 kHz, 7 A rms por fase)

- Condução: em cada braço sempre há um MOSFET conduzindo a corrente de fase. RDS(on) máximo a quente ≈ 10,2 mΩ (6,8 mΩ máximo a 25 °C, vezes 1,5). 3 × 7² × 0,0102 = 1,5 W.
- Comutação: IDRIVE de 60 mA (subida) e 120 mA (descida), Qgd = 2,9 nC: transições de cerca de 48 ns e 24 ns. ½ × 24 V × 6,4 A × 72 ns × 30 kHz = 0,17 W por braço. O exemplo da TI usa 100 a 300 ns na subida e 50 a 150 ns na descida; correntes maiores dariam transições de poucos nanossegundos, com mais ressonância e ruído. A carga total de 20 nC a 60 mA leva 0,33 µs, dentro dos 4 µs de tDRIVE.
- Total da ponte ≈ 2,0 W, ou 0,33 W médios por MOSFET, sem contar a condução do diodo no tempo morto. No pico de 14 A rms a condução sobe para 6 W (só por 2 s).
- Elevação de junção estimada com 40 a 50 °C/W em placa de 4 camadas: menos de 20 K por MOSFET em regime.
- Corrente média de gate: 6 × 15 nC × 30 kHz = 2,7 mA.

## Proteção contra inversão (Q1)

Canal P, 15,5 mΩ a −10 V, cerca de 1,5 vez isso a quente.
Com 50 °C/W (valor do datasheet para 1 pol² de cobre): 8 A dão 1,5 W e cerca de 75 K de elevação; 10 A dariam 2,3 W e cerca de 115 K. Por isso o limite contínuo de entrada é 8 A. A 24 V com 10 A de pico por fase, a ponte pode pedir até cerca de 8,7 A na modulação máxima: o limite de entrada atua antes. É o componente mais quente da entrada e precisa de área de cobre ligada à aba (dreno). Zener de 12 V limita VGS (máximo ±20 V); em R1 passam (30 − 12) V / 10 kΩ = 1,8 mA.

## Capacitores de barramento

Corrente de partida: ver "Ligação à fonte".

Ondulação de corrente estimada em 0,6 × 7 A rms ≈ 4,2 A rms. Três híbridos de 100 µF/50 V com 2 A rms cada: 6 A rms, mais os cerâmicos de 100 V junto de cada braço.

## Largura de cobre (IPC-2221, camada externa, 35 µm, ΔT = 20 K)

| Corrente | Largura mínima |
|---|---|
| 7 A rms (fase) | 2,8 mm |
| 8 A (entrada) | 3,5 mm |
| 10 A (entrada, transitório) | 4,8 mm |

Meta para o layout: áreas de cobre de pelo menos 5 mm nos caminhos de entrada, barramento e fase, repetidas nas duas faces quando houver espaço. O pico de 2 s é absorvido pela inércia térmica. As larguras obtidas, os trechos abaixo da meta e a conta do barramento para 20 A estão em [pcb.md](pcb.md).

## Freio (chopper)

Divisor R6 = 220 kΩ, R7 = 9,09 kΩ, realimentação R8 = 750 kΩ, referência interna de 1,242 V.

- Liga (saída baixa): VBUS = 1,242 + 220k × (1,242/9,09k + 1,242/750k) = 31,7 V.
- Desliga (saída em 3,3 V): VBUS = 1,242 + 220k × (1,242/9,09k − 2,058/750k) = 30,7 V.

### Tolerâncias e tensão máxima de entrada

Pior caso com resistores a 1%, referência de 1,223 a 1,260 V, offset de ±9 mV, histerese interna e 3,3 V entre 3,16 e 3,41 V (limites do TLV3012B em toda a faixa de temperatura):

| Limiar | Mínimo | Nominal | Máximo |
|---|---|---|---|
| Liga | 30,5 V | 31,7 V | 33,1 V |
| Desliga | 29,3 V | 30,7 V | 31,9 V |

- A entrada é limitada a 28 V: sobram 1,3 V até o menor limiar de desligamento. Acima de 29,3 V o freio pode ficar preso ligado: 30 V sobre 10 Ω são 90 W num resistor de 25 W.
- O maior limiar de ligação fica abaixo da ruptura mínima do TVS (33,3 V).
- A versão sem o B tem referência a 1,208 a 1,276 V e offset de até 15 mV. Com ela o desligamento poderia cair a 28,8 V e a ligação subir a 33,6 V, acima da ruptura mínima do TVS. **Não substitua o TLV3012B pelo TLV3012A.**
- C45 (1 nF) com a resistência equivalente de 8,7 kΩ filtra o ruído de comutação com constante de 9 µs.

Com resistor externo de 10 Ω: 3,2 A e 101 W instantâneos. O "25 W" do resistor é potência média, o que permite ciclo de trabalho médio de até cerca de 25%. D6 (3 A) conduz a corrente do resistor só durante a roda livre.

Alimentação do driver do freio: zener de 12 V e seguidor MMBT5551, VBRK ≈ 11,3 V (UCC27517 aceita 4,5 a 18 V). R5 dissipa (30 − 12)² / 4,7k = 69 mW.

Entrada do driver de gate: saída do comparador (3,3 V) menos a queda do BAT54C (cerca de 0,25 V a 0,3 mA) ≈ 3,0 V, acima do limiar alto máximo do UCC27517.

## Margens de tensão

TVS SMCJ30CA: repouso 30 V, ruptura a partir de 33,3 V, grampo 48,4 V a 31 A. O freio atua entre 30,5 e 33,1 V, antes de o TVS conduzir. Sob o grampo: DRV8323 (65 V máximo absoluto), CSD18563 (60 V), SQD50P06 (60 V), capacitores de 50 V e cerâmicos de 100 V.

## Ligação à fonte

- **Corrente de partida.** Ao ligar, os 300 µF carregam pelo diodo interno de Q1; ele não limita a corrente. O I²t estimado, de 2,6 a 3,7 A²s, está bem abaixo dos 97,8 A²s de fusão de F1, então o fusível não abre. Com fonte de baixa impedância (bateria) e cerca de 1 µH de cabo, o pico calculado chega a 335 A, acima dos 200 A pulsados de Q1, e o barramento pode oscilar acima de 32 V. Ligue os cabos com a fonte desligada ou use pré-carga externa.
- **Inversão.** Com a placa descarregada, VGS de Q1 é zero, o diodo fica reverso e Q1 bloqueia até 60 V. Se a polaridade for invertida com o barramento ainda carregado, Q1 demora a abrir e a proteção não é garantida.
- **Regeneração.** Q1 conduz nos dois sentidos: a energia volta à fonte se ela aceitar. Sem resistor em J3, o barramento sobe até o TVS (33,3 a 48,4 V), que suporta só 6,5 W contínuos. O firmware deve reduzir a corrente de frenagem conforme VBUS sobe e não depender do TVS.

## Fonte de 3,3 V (buck do DRV8323RS, 700 kHz)

- R15 = 33 kΩ, R16 = 10 kΩ: 0,765 × (1 + 33/10) = 3,29 V; de 3,16 a 3,41 V com a tolerância da referência e dos resistores.
- L = 22 µH: ondulação em 24 V = (24 − 3,3) × (3,3/24) / (22 µH × 700 kHz) = 0,18 A.
- Carga estimada abaixo de 150 mA (MCU, CAN, encoder, LEDs); pico no indutor ≈ 0,25 A.

## Divisor de tensão do barramento

100 kΩ / 6,8 kΩ: 3,3 V no ADC correspondem a 51,8 V. Resolução de 12,6 mV por contagem.

### Erro da medida e limiares do freio

O ADC compara com VDDA, que vem do buck e pode ficar entre 3,16 e 3,41 V. O firmware lê a referência interna (VREFINT, canal 18 do ADC1) e calcula VDDA = 3,0 V × calibração / leitura. A calibração é gravada pela ST em 0x1FFF 75AA, com VDDA = 3,0 V ± 10 mV a 30 °C (DS12589, tabela 6).

| Fonte de erro em VBUS | Supondo 3,3 V | Com VREFINT |
|---|---|---|
| VDDA de 3,16 a 3,41 V | +4,4% / −3,2% | corrigido |
| Divisor com resistores de 1% | ±1,9% | ±1,9% |
| Calibração de fábrica (±10 mV em 3,0 V) | | ±0,33% |
| VREFINT com a temperatura (7,5 mV) | | ±0,62% |
| VREFINT com VDDA (1200 ppm/V) e com o tempo (1000 ppm) | | ±0,15% |
| ADC na leitura de VREFINT (7,4 contagens em 1571) | | ±0,47% |
| ADC na leitura de VBUS (7,4 contagens) | ±0,09 V | ±0,09 V |
| **28 V reais, lidos no pior caso** | **29,9 V** | **29,1 V** |

O pior caso soma todos os erros no mesmo sentido. Somados em média quadrática, 28 V são lidos como até 28,5 V.

Antes, com o freio em 29,5 V, uma fonte de 28 V podia ligar o resistor sem parar. Com VREFINT o erro cabe, mas 29,1 V ainda passava dos limiares antigos de partida (28,8 V) e de desligar o freio (29,0 V). Os novos valores, em tensão real:

| Limiar | Valor no firmware | Real, no pior caso |
|---|---|---|
| Aceita ligar | até 29,2 V | sempre aceita 28 V |
| Freio liga | 29,7 V | 28,6 a 30,8 V |
| Freio desliga | 29,2 V | 28,1 a 30,3 V |
| Frenagem do motor zerada | 31 V | 29,9 a 32,2 V |
| Desligamento | 34 V | 32,8 a 35,3 V |

O freio sempre desliga acima de 28 V, e o firmware zera a frenagem abaixo da ruptura mínima do TVS (33,3 V).

Na corrente, a escala em A por contagem é proporcional a VDDA. Supondo 3,3 V, o erro seria de −4,2% a +3,3% na corrente entregue; com VREFINT fica em até ±1,6%, sem contar shunt e amplificador. A corrente zero não muda, porque o meio da escala do DRV8323 também é VDDA/2. Os comparadores usam o DAC, com a mesma referência: 26 A em 3,3 V, 24,9 A em 3,16 V e 26,9 A em 3,41 V, sempre dentro da faixa linear (±26,6 A em 3,16 V e ±29,1 A em 3,41 V) e acima do pico de 20 A.

## Sobrecorrente

Três camadas: VDS do DRV8323 (nível 0,26 V, equivalente a cerca de 25 A com RDS(on) máximo a quente e 45 A com o típico a frio; o pico de 20 A fica em 0,20 V), comparadores do STM32 ligados ao break do TIM1 e limite de corrente no laço de controle. F1 cobre curto na entrada.
