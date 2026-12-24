# Footprints

Biblioteca: `Hardware/Lib/SnowGlobe.PcbLib`. Medidas em mm.

## Novos neste projeto

| Footprint | Peça | Fonte | Na biblioteca |
|---|---|---|---|
| TQFP-48-1EP_7x7mm_P0.5mm | U4 | Lumissil IS31FL3733, p. 30, terra recomendada | pads 1,17 × 0,30; centros em ±4,12; passo 0,50; central 4,11 × 4,11 |
| VQFN-16-1EP_3x3mm_P0.5mm_RGT | U1 | TI, RGT0016C, p. 53 | pads 0,60 × 0,24; centros em ±1,40; passo 0,50; central 1,68 × 1,68 |
| SOT-323_SC-70-3_DCK | D2 | TI TPD2E2U06, p. 21 | pads 0,95 × 0,40; colunas a 2,20; passo 0,65 |
| LGA-12_2x2mm_P0.5mm | U5 | ST LIS2DH12, p. 49; eixos na p. 8 | pads 0,35 × 0,28; passo 0,50 |
| JST_PH_S2B-PH-SM4-TB | J2 | JST ePH, p. 2 | pads 1,00 × 3,50; passo 2,00; apoios 1,50 × 3,40 em ±3,35 |
| JST_SH_SM02B-SRSS-TB | J4 | JST eSH, p. 1 | pads 0,60 × 1,55; passo 1,00; apoios 1,20 × 1,80 em ±1,80 |
| USB_C_GCT_USB4160 | J1 | GCT USB4160, desenho p. 2 | 2 fileiras de 12 pads 0,30 × 1,15 em ±1,485; passo 0,50; 4 rasgos metalizados de 0,60 × 1,10 |
| NTC_NTCLE100_wires | RT1 | Vishay NTCLE100, passo de 2,54 | furo 0,80, coroa 1,50 |
| MountingHole_2.7mm_M2.5 | furos | parafuso M2,5 | furo 2,7 sem metal |

## Reaproveitados dos projetos anteriores

Copiados primitiva a primitiva: chips R e C de 0603 a 1206, ferrite 0402, LED 0603, SOT-23, SOIC-8, LQFP-32, D_SMA, chave TL3342, FTSH-105, ponto de teste e a serigrafia `FLAG_BR_HML`, aqui com 10 mm de largura.

## Numeração que depende do símbolo

- LEDs e D1: 1 é o cátodo.
- MCP1700 no SOT-23: 1 terra, 2 saída, 3 entrada.
- DMG2305UX: 1 porta, 2 fonte, 3 dreno. O dreno vai para a bateria.
- J2: 1 é o positivo.

## A conferir com as peças na mão

Os corpos 3D são caixas simplificadas. A comparação com o desenho do fabricante foi numérica, sem peça real nem impressão em escala.
