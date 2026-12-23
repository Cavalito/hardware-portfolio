# Footprints

Biblioteca: `Hardware/Lib/FocDrive.PcbLib` (35 footprints). Medidas em mm. "p." é a página do PDF.

## Novos neste projeto

| Footprint | Peças | Fonte | Cota do fabricante | Na biblioteca |
|---|---|---|---|---|
| VQFN-48_7x7mm_P0.5mm_RGZ | U1 | TI DRV8323, desenho RGZ0048A (p. 94) | pads 0,60 × 0,24; centros em ±3,40; passo 0,50; térmico 5,15 | igual; pasta do térmico reduzida para cerca de 65%. Vias térmicas ficam para o layout |
| VSON-8_5x6mm_DQJ | Q3 a Q9 | TI CSD18563Q5A, seção 7.2 (p. 9) | F1 6,205 a 6,305; F2 4,46 a 4,56; F7 0,7 a 0,8; F6 0,63 a 0,68; F10 4,9 a 5,0 | total 6,255; altura 4,51; fonte e porta 0,75 × 0,675; dreno 0,66 + área central 4,295 × 4,51; passo 1,27 |
| R_2512_6332Metric_Shunt | RS1 a RS3 | Vishay WSLP2512 (p. 2), faixa de 5 a 6,9 mΩ | pads 2,11 × 3,68; vão 3,18; terminal de 1,19 | pads 1,80 × 3,40; vão 3,40 (desenho do Bourns CSS2H-2512, p. 2). O terminal do Vishay vai de 1,98 a 3,18 mm do centro e cai inteiro no pad, que vai de 1,70 a 3,50 |
| CP_Elec_10x10 | C21 a C23 | Nichicon CAT.8100N, híbridos 10 × 10 | X 2,5; Y 4,0; a 4,0 | pads 4,0 × 2,5 em ±4,0; pino 1 = + |
| D_SMA_DO214AC | D7 | Diodes B160 (p. 5) | C 4,00; X 2,50; Y 1,70 | igual |
| TSSOP-14_4.4x5mm_P0.65mm | U5 | IPC-7351 nominal | passo 0,65; corpo 4,4 × 5,0 | pads 1,475 × 0,40 em ±2,86 |
| SOT-23-5 / SOT-23-6 | U4 / U3 | TI, desenho DBV | pads 1,1 × 0,6; colunas a 2,6; passo 0,95 | igual |
| TerminalBlock TB002-500-02 | J1, J3 | Same Sky TB002-500 | passo 5,0; furo 1,3 | igual ao de 3 vias |
| PinHeader_1x06 | J7 | passo 2,54 | furo 1,0 | igual aos de 2 e 3 vias |
| NetTie_2_SMD_0.25mm | NT1 a NT6 | — | — | 2 pads de 0,25 a ±0,6 do centro, ligados por uma ponte de 0,203 de largura; sem pasta, cobertos pela máscara |

## Reaproveitados do projeto do nó CAN/RS-485

Copiados primitiva a primitiva, com os mesmos corpos 3D, já com as correções feitas na revisão daquele projeto: chips R e C (0603 a 1210), LED 0603, SOT-23, SOIC-8 (centros em ±2,70), LQFP-48, D_SOD-123, D_SMC (±2,415; 3,3 × 3,2), TO-252-2, fusível NANO2 (1,96 × 3,15 em ±2,455), cristal ABM8G, chave TL3342 (pads 1-1 e 2-2), barra FTSH-105, barras 2,54 de 2 e 3 vias, borne de 3 vias, indutor SRN6045TA, ponto de teste e a serigrafia `FLAG_BR_HML`.

Na serigrafia, em relação à versão da etapa de esquemático, mudaram a barra de cátodo do D_SMC, o sinal + do CP_Elec_10x10 (sempre do lado do pino 1) e o ponto do TSSOP-14; o indutor não tem mais ponto.

## Numeração que depende do símbolo

- MOSFET SON 5x6: pads 1 a 3 (fonte) numerados 1; 4 é a porta; dreno numerado 5.
- TO-252: 1 porta, 2 dreno (aba), 3 fonte.
- Diodos: 1 é o catodo.
- Chave TL3342: os terminais 1-2 e 3-4 da peça são curtos internos; no footprint são 1-1 e 2-2.

## A conferir no layout

Os corpos 3D novos são caixas simplificadas. A comparação foi numérica, sem sobreposição em escala sobre o desenho do fabricante.
