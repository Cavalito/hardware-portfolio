# Footprints

Biblioteca: `Hardware/Lib/PrecisionDAQ.PcbLib`. Medidas em mm.

## Novos neste projeto

| Footprint | Peças | Fonte | Na biblioteca |
|---|---|---|---|
| TQFP-32_5x5mm_P0.5mm_PBS | U5 | TI, desenho PBS; terras pela IPC-7351 nominal, vão de terminais 7,0 | pads 1,475 × 0,28; centros em ±3,1625; passo 0,50 |
| LQFP-32_7x7mm_P0.8mm | U2 | ST, LQFP32; IPC-7351 nominal, vão de terminais 9,0 | pads 1,475 × 0,50; centros em ±4,1625; passo 0,80 |
| SOIC-20_DFM_7.5x12.83mm_P1.27mm | U3 | TI, DFM0020A-C01, terra recomendada para 8,1 mm de isolação | pads 1,65 × 0,60; colunas a 9,75; passo 1,27; 8,1 livres entre colunas |
| SOT-223-3_DCY | U6, U7 | TI, DCY0004A | pads 0,95 × 2,15, passo 2,3; aba 3,25 × 2,15, numerada 2 |
| RTD_1206_Vishay_PTS | RT1 | Vishay PTS, terra para refusão: G 1,5; Y 1,15; X 1,75 | igual |
| C_0402, L_0402 | C17, C21, FB1, FB2 | IPC-7351 nominal | pads 0,56 × 0,62 em ±0,48 |

O 0402 só aparece onde a TI pede capacitor a menos de 1 mm do pino.

## Reaproveitados dos projetos anteriores

Copiados primitiva a primitiva, com os mesmos corpos 3D: chips R e C de 0603 a 1210, LED 0603, SOT-23, SOIC-8, VQFN-HR-9 do buck, D_SMA, D_SOD-123, fusível NANO2, chave TL3342, FTSH-105, barra de 2 vias, bornes de 2, 3 e 4 vias, indutor SRN6045TA, ponto de teste e a serigrafia `FLAG_BR_HML`.

## Numeração que depende do símbolo

- LM317M (DCY): 1 ajuste, 2 saída (e aba), 3 entrada. **A aba está no potencial da saída, não no terra.**
- TL431 no SOT-23 da TI (DBZ): 1 catodo, 2 referência, 3 anodo. Outros fabricantes trocam os pinos 1 e 2.
- Diodos: 1 é o catodo.
- Chave TL3342: os terminais 1-2 e 3-4 da peça são curtos internos; no footprint são 1-1 e 2-2.

## A conferir com as peças na mão

Os corpos 3D são caixas simplificadas. A comparação com o desenho do fabricante foi numérica, sem peça real nem impressão em escala.
