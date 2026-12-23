"""Caixa do driver FOC (placa de 80 x 64 mm), montada na traseira do motor. Gera STEP e STL.

Origem no canto inferior esquerdo da placa, z = 0 na face superior. Unidade: mm.
Uso: python caixa.py
"""
import csv, os, pathlib
from build123d import *
from shapely import affinity
from emblema import emblema

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PW, PH, PT = 80.0, 64.0, 1.586          # placa
FOLGA, PAREDE = 0.5, 2.4                # folga em volta da placa, parede
PISO, APOIO, TETO = 2.4, 4.2, 2.2       # fundo, altura dos apoios (pinos dos bornes: 2,8 mm sob a placa), tampa
ALT = 12.0                              # altura livre sobre a placa (capacitores: até 11,1)
SPLIT = 1.6                             # altura da junção base/tampa
LAB, LABF = 2.0, 0.15                   # encaixe da junção e sua folga
FUROS = [(4, 4), (76, 4), (4, 60), (76, 60)]
# bornes: nome -> (centro x, centro y, polos, lado do fio)
BORNES = {'J1': (13.2, 60.3, 2, 'cima'), 'J3': (3.72, 51.5, 2, 'esq'), 'J4': (3.72, 36.5, 3, 'esq'), 'J2': (76.28, 31.5, 3, 'dir')}
LEDX, LEDY = (36.8, 39.6, 42.4), 2.6    # 3V3, RUN, FLT: guias chatas
RESET, BOOT = (4.9, 24.6), (4.9, 17.6)
JP1, SWD = (10.9, 33.13), (39.6, 16.4)
BARRAS = (8.0, 33.9)                    # janela dos conectores J7 e J6, em x
EMB, EMB_ESC = (40.0, 32.5), 0.76
EMB_FUNDO, EMB_ALT, EMB_FOLGA = 1.0, 1.4, 0.12

# encoder, ímã e motor
EIXO = (40.0, 32.0)                     # centro do AS5047P e do eixo
IMA_D, IMA_H = 8.0, 3.0                 # ímã N35H diametral
VAO = 2.0                               # do encapsulamento ao ímã
ENC_H = 1.2                             # altura máxima do TSSOP-14
ZIMA = -PT - ENC_H - VAO                # face do ímã
ABERTURA = 16.0                         # furo no fundo da caixa
EIXO_D = 6.35                           # eixo traseiro do motor
PLACA_MOTOR = 6.0                       # espessura da placa adaptadora
MOTOR_D, MOTOR_L = 57.0, 56.0           # motor de exemplo
MOTOR_FUROS = 32.0                      # quadrado dos furos M3 na traseira do motor
FUROS_MOTOR = [(EIXO[0] + a, EIXO[1] + b) for a in (-MOTOR_FUROS / 2, MOTOR_FUROS / 2) for b in (-MOTOR_FUROS / 2, MOTOR_FUROS / 2)]

Z0 = -PT - APOIO - PISO                 # face de baixo da caixa
ZP = -PT - APOIO                        # piso
ZT = ALT + TETO                         # face de cima da tampa
ZM = Z0 - PLACA_MOTOR                   # face do motor
CX, CY = PW / 2, PH / 2


def bloco(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)


def cil(x, y, r, z0, z1):
    return Pos(x, y, (z0 + z1) / 2) * Cylinder(r, z1 - z0)


def cone(x, y, r0, r1, z0, z1):
    return Pos(x, y, (z0 + z1) / 2) * Cone(r0, r1, z1 - z0)


def prisma(afast, raio, z0, z1):
    return Pos(CX, CY, z0) * extrude(RectangleRounded(PW + 2 * afast, PH + 2 * afast, raio), z1 - z0)


def poligono(p, z0, z1):
    f = make_face(Polyline(*[(x, y) for x, y in p.exterior.coords]))
    for i in p.interiors:
        f -= make_face(Polyline(*[(x, y) for x, y in i.coords]))
    s = extrude(Pos(EMB[0], EMB[1], z0) * f, z1 - z0)
    return s if s.bounding_box().max.Z > z0 + 0.01 else extrude(Pos(EMB[0], EMB[1], z0) * f, z0 - z1)


def texto(t, x, y, tam, z, fundo, giro=0):
    return Pos(x, y, z - fundo) * Rot(0, 0, giro) * extrude(Text(t, tam, font='Arial', font_style=FontStyle.BOLD), fundo + 1)


def desenho():
    return [affinity.scale(g, EMB_ESC, EMB_ESC, origin=(0, 0)) for g in emblema()]


EXT, INT = FOLGA + PAREDE, FOLGA
MEIO = FOLGA + 1.1


def polos(n):
    x, y, k, lado = BORNES[n]
    d = [5 * (i - (k - 1) / 2) for i in range(k)]
    return [(x + v, y) for v in d] if lado == 'cima' else [(x, y + v) for v in d]


def corpo_borne(n, f=0.0):
    """Volume do borne com folga f. O fio entra pelo lado de 3,5 mm."""
    x, y, k, lado = BORNES[n]; m = 2.5 * k + f
    a, b = (-3.5 - f, 4.1 + f) if lado == 'esq' else (-4.1 - f, 3.5 + f)
    return (x - m, x + m, y + a, y + b) if lado == 'cima' else (x + a, x + b, y - m, y + m)


def aberturas():
    o = Part()
    for n, (x, y, k, lado) in BORNES.items():
        m = 2.5 * k - 0.2
        q = {'cima': (x - m, x + m, PH - 0.6, PH + 6), 'esq': (-6, 0.6, y - m, y + m), 'dir': (PW - 0.6, PW + 6, y - m, y + m)}[lado]
        o += bloco(*q, SPLIT - 0.6, 7.0)
    return o


def base():
    c = prisma(EXT, 5.0, Z0, SPLIT)
    c = chamfer(c.faces().sort_by(Axis.Z)[0].edges(), 0.8)
    c -= prisma(INT, 2.6, ZP, SPLIT + 1)
    c -= prisma(MEIO + LABF, 3.7, SPLIT - LAB - LABF, SPLIT + 1)
    miolo = prisma(INT, 2.6, ZP - 0.5, -PT)
    for x, y in FUROS:
        c += (cil(x, y, 4.0, ZP - 0.5, -PT - 1.2) + cil(x, y, 3.1, -PT - 1.3, -PT)) & miolo
        c -= cil(x, y, 1.7, Z0 - 1, 0)
    c += cil(*EIXO, ABERTURA / 2 + 1.6, ZP - 0.5, ZP + 1.0)       # rebordo da abertura do ímã
    c -= cil(*EIXO, ABERTURA / 2, Z0 - 1, ZP + 2)
    for x, y in FUROS_MOTOR:             # alívio sobre as cabeças dos parafusos do motor
        c -= cil(x, y, 3.4, Z0 - 1, Z0 + 0.8)
    c -= aberturas()
    for k in range(5):                   # ventilação lateral sob a placa, do lado dos MOSFETs
        for y in (10 + 2.8 * k, 42.5 + 2.8 * k): c -= bloco(PW - 0.2, PW + 6, y - 0.7, y + 0.7, ZP + 0.6, -PT - 0.4)
    return c


def tampa(textos=True):
    c = prisma(EXT, 5.0, SPLIT, ZT)
    c = fillet(c.faces().sort_by(Axis.Z)[-1].edges(), 1.6)
    c += prisma(MEIO, 3.55, SPLIT - LAB, SPLIT + 1)
    c -= prisma(INT, 2.6, SPLIT - LAB - 1, ALT)
    miolo = prisma(INT + 0.5, 3.0, 0, ALT + 0.5)
    for x, y in FUROS:
        sx, sy = (-1 if x < CX else 1), (-1 if y < CY else 1)
        canto = bloco(min(x, x + 5 * sx), max(x, x + 5 * sx), min(y, y + 5 * sy), max(y, y + 5 * sy), 0, ALT + 0.5)
        c += (cil(x, y, 2.8, 0, ALT + 0.5) + canto) & miolo
    for n in BORNES:                     # folga para o dente lateral de 0,5 mm dos bornes
        c -= bloco(*corpo_borne(n, 0.7), -1, ALT - 0.01) & prisma(INT, 2.6, -1, ALT)
    for x, y in FUROS:                   # parafusos passantes, com a cabeça embutida
        c -= cil(x, y, 1.7, -1, ZT + 1) + cil(x, y, 3.1, ZT - 3.3, ZT + 1)
    c += bloco(LEDX[0] - 1.6, LEDX[-1] + 1.6, LEDY - 2.2, LEDY + 2.2, 1.6, ALT + 0.5)
    for x in LEDX:
        c -= bloco(x - 0.55, x + 0.55, LEDY - 1.25, LEDY + 1.25, 0, ZT + 1)
    for p in (RESET, BOOT):
        c += cil(*p, 2.6, 3.0, ALT + 0.5)
        c -= cil(*p, 1.4, 0, ZT + 1)
    c -= aberturas()
    for n in BORNES:
        for x, y in polos(n): c -= cil(x, y, 2.1, ALT - 1, ZT + 1)
    c -= bloco(*BARRAS, 0.4, 3.6, ALT - 1, ZT + 1)                                              # J7 e J6
    c -= bloco(JP1[0] - 1.9, JP1[0] + 1.9, JP1[1] - 3.2, JP1[1] + 3.2, ALT - 1, ZT + 1)          # jumper do terminador
    c -= bloco(SWD[0] - 6.0, SWD[0] + 6.0, SWD[1] - 3.6, SWD[1] + 3.6, ALT - 1, ZT + 1)          # SWD
    for k in range(11):                  # ventilação sobre os MOSFETs e shunts
        y = 13.5 + 3.4 * k
        for a, b in ((52, 60), (61.6, 69.6)): c -= bloco(a, b, y - 0.85, y + 0.85, ALT - 1, ZT + 1)
    for k in range(4):                   # e sobre Q1
        c -= bloco(28.2 + 3.4 * k - 0.85, 28.2 + 3.4 * k + 0.85, 50.5, 62.5, ALT - 1, ZT + 1)
    for y in [10 + 2.8 * k for k in range(5)] + [42.5 + 2.8 * k for k in range(5)]:              # entrada de ar à direita
        c -= bloco(PW - 0.2, PW + 6, y - 0.7, y + 0.7, 3.4, 9.5)
    for g in desenho():
        c -= poligono(g.buffer(EMB_FOLGA, join_style=2), ZT - EMB_FUNDO, ZT + 1)
    if not textos: return c              # corpo sem letras, para conferir mais rápido
    T = [('–', 10.7, 56.2, 3.4), ('+', 15.7, 56.2, 3.4), ('12–24 V', 15.6, 52.4, 2.6)]
    T += [(t, 72.0, y, 3.0) for t, y in zip('ABC', (26.5, 31.5, 36.5))]
    T += [(t, 8.2, y, 2.8) for t, y in zip('HLG', (41.5, 36.5, 31.5))]
    T += [('FREIO', 13.0, 47.2, 2.6), ('CAN', 14.0, 38.6, 2.8), ('120 Ω', 18.2, 33.1, 2.4)]
    T += [('RESET', 12.6, 24.6, 2.4), ('BOOT', 12.0, 17.6, 2.4), ('SWD', 39.6, 11.0, 2.4)]
    T += [('ENCODER', 15.95, 5.6, 2.2), ('UART', 29.74, 5.6, 2.2), ('3V3', 36.0, 6.6, 1.9), ('RUN', 40.6, 6.6, 1.9), ('FLT', 45.0, 6.6, 1.9)]
    for t, a, b, s in T: c -= texto(t, a, b, s, ZT, 0.5)
    return c - texto('MOTOR', 75.3, 45.2, 2.6, ZT, 0.5)


def insertos():
    cav, raio = desenho()
    return poligono(cav, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT), poligono(raio, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT)


def guia_chata(x):
    return bloco(x - 0.47, x + 0.47, LEDY - 1.17, LEDY + 1.17, 1.5, ZT + 0.2)


# ---- fixação no motor ----
def adaptador():
    """Placa entre a caixa e a traseira do motor: insertos M3 para a caixa, parafusos embutidos para o motor."""
    c = prisma(EXT - 0.8, 4.2, ZM, Z0)
    c -= cil(*EIXO, 10.0, ZM - 1, Z0 + 1)
    for x, y in FUROS: c -= cil(x, y, 2.0, ZM - 1, Z0 + 1)                   # inserto de 4 mm; furo passante para o parafuso
    for x, y in FUROS_MOTOR: c -= cil(x, y, 1.7, ZM - 1, Z0 + 1) + cil(x, y, 3.1, Z0 - 3.2, Z0 + 1)
    return c


def porta_ima():
    """Copo que prende o ímã no eixo. O ímã fica nivelado com a borda."""
    z1, zf = ZIMA, ZIMA - IMA_H
    c = cil(*EIXO, 5.6, ZM + 0.8, z1)
    c -= cil(*EIXO, IMA_D / 2 + 0.05, zf, z1 + 1)
    c -= cil(*EIXO, EIXO_D / 2 + 0.05, ZM - 1, zf - 1.0)
    return c


def ima():
    n = cil(*EIXO, IMA_D / 2, ZIMA - IMA_H, ZIMA); k = bloco(EIXO[0], EIXO[0] + 9, EIXO[1] - 9, EIXO[1] + 9, ZIMA - 9, ZIMA + 9)
    return n & k, n - k


def motor():
    """Motor de exemplo: corpo de 57 mm com eixo dos dois lados. Devolve corpo, tampas, eixo."""
    x, y = EIXO; r = MOTOR_D / 2; zb = ZM - MOTOR_L
    corpo = cil(x, y, r - 0.6, zb + 9, ZM - 9)
    tras = cil(x, y, r, ZM - 9, ZM) - cil(x, y, 8, ZM - 1.6, ZM + 1)
    frente = Pos(x, y, zb) * extrude(RectangleRounded(56.4, 56.4, 5), 9)
    for a in (-1, 1):
        for b in (-1, 1): frente -= cil(x + a * 23.57, y + b * 23.57, 2.6, zb - 1, zb + 10)
    for a, b in FUROS_MOTOR: tras -= cil(a, b, 1.5, ZM - 6, ZM + 1)
    frente -= cil(x, y, 4.05, zb - 1, zb + 2)
    ponta = ZIMA - IMA_H - 1.1            # o eixo entra no porta-ímã até perto do fundo
    eixo = cil(x, y, EIXO_D / 2, ZM - 1.5, ponta) + cil(x, y, 4.0, zb - 21, zb + 1.9)
    eixo -= bloco(x + 3.3, x + 5, y - 5, y + 5, zb - 22, zb - 5)
    return corpo, tras + frente, eixo


def parafuso(x, y, z, comp):
    """M3 de cabeça cilíndrica; z é a face de baixo da cabeça e ele desce comp mm."""
    s = cil(x, y, 2.75, z, z + 3) + cil(x, y, 1.45, z - comp, z + 0.01)
    return s - Pos(x, y, z + 1.6) * extrude(RegularPolygon(1.45, 6), 1.6)


def parafusos_caixa(): return [parafuso(x, y, ZT - 3.3, 25) for x, y in FUROS]
def parafusos_motor(): return [parafuso(x, y, Z0 - 3.2, 8) for x, y in FUROS_MOTOR]
def insertos_latao(): return [cil(x, y, 2.0, Z0 - 4.2, Z0 - 0.2) - cil(x, y, 1.45, Z0 - 6, Z0 + 1) for x, y in FUROS]


# ---- placa e componentes, com as medidas máximas dos datasheets ----
CSV = RAIZ.parent / 'Hardware/Fabrication/FocDrive_PickPlace.csv'
TAM = {'C_0603': (1.6, .8, .9), 'C_0805': (2.0, 1.25, 1.35), 'C_1206': (3.2, 1.6, 1.8), 'C_1210': (3.2, 2.5, 2.7), 'R_0603': (1.6, .8, .5),
       'R_0805': (2.0, 1.25, .6), 'R_1206': (3.2, 1.6, .65), 'R_2512': (6.6, 3.4, .9), 'LED_0603': (1.6, .8, .8), 'D_SMC': (8.1, 6.2, 2.62),
       'D_SMA': (5.6, 2.9, 2.62), 'D_SOD-123': (3.85, 1.7, 1.35), 'SOT-23-5': (3.0, 3.05, 1.45), 'SOT-23-6': (3.0, 3.05, 1.45), 'SOT-23': (2.6, 3.0, 1.15),
       'TO-252': (10.4, 6.73, 2.38), 'Fuse': (6.3, 2.94, 2.94), 'L_Bourns': (6.3, 6.3, 4.5), 'VQFN': (7.1, 7.1, 1.0), 'VSON': (6.1, 5.1, 1.1),
       'TSSOP-14': (6.6, 5.1, ENC_H), 'LQFP-48': (9.2, 9.2, 1.6), 'SOIC-8': (6.2, 5.0, 1.75), 'Crystal': (3.35, 2.65, 1.1)}


def placa():
    p = Pos(CX, CY, -PT) * extrude(RectangleRounded(PW, PH, 2), PT)
    for x, y in FUROS: p -= cil(x, y, 1.6, -PT - 1, 1)
    return p


def borne(n):
    x0, x1, y0, y1 = corpo_borne(n); lado = BORNES[n][3]
    c = bloco(x0, x1, y0, y1, 0, 10); m = Part(); t = Part()
    for x, y in polos(n):
        if lado == 'dir': c -= bloco(x1 - 4, x1 + 1, y - 2, y + 2, 0.9, 5.4); m += bloco(x1 - 4, x1 - 3.4, y - 1.95, y + 1.95, 0.95, 5.3)
        elif lado == 'esq': c -= bloco(x0 - 1, x0 + 4, y - 2, y + 2, 0.9, 5.4); m += bloco(x0 + 3.4, x0 + 4, y - 1.95, y + 1.95, 0.95, 5.3)
        else: c -= bloco(x - 2, x + 2, y1 - 4, y1 + 1, 0.9, 5.4); m += bloco(x - 1.95, x + 1.95, y1 - 4, y1 - 3.4, 0.95, 5.3)
        c -= cil(x, y, 1.95, 8.6, 11); m += cil(x, y, 1.9, 8, 9.5) - bloco(x - 3, x + 3, y - .3, y + .3, 9, 10)
        t += cil(x, y, 0.55, -4.65, -0.01)
    return c, m, t


def pecas():
    """nome -> (sólido, tipo). Peças altas à mão; as demais saem do pick and place."""
    o = {}
    for n in BORNES:
        c, m, t = borne(n); o[n], o[n + 'm'], o[n + 't'] = (c, 'azulborne'), (m, 'metal'), (t, 'metal')
    for n, x in (('C21', 46.3), ('C22', 56.9), ('C23', 67.5)):
        o[n] = (cil(x, 57.4, 5.25, 0.3, 11.1) + bloco(x - 5.25, x + 5.25, 57.4 - 5.25, 57.4 + 5.25, 0, 1.4), 'metal')
        o[n + 'f'] = (cil(x, 57.4, 5.1, 11.1, 11.12) & bloco(x - 6, x + 6, 50, 54.6, 11, 12), 'preto')
    for n, (x, y) in (('SW1', RESET), ('SW2', BOOT)):
        o[n] = (bloco(x - 2.6, x + 2.6, y - 2.6, y + 2.6, 0, 1.24), 'metal'); o[n + 'b'] = (cil(x, y, 1.0, 1.24, 1.54), 'preto')
    x, y = SWD
    o['J5'] = (bloco(x - 3.2, x + 3.2, y - 1.7, y + 1.7, 0, 2.92), 'preto')
    o['J5p'] = (Part() + [bloco(x + 1.27 * i - .2, x + 1.27 * i + .2, y + s - .2, y + s + .2, 2.92, 5.97) for i in range(-2, 3) for s in (-.635, .635)], 'ouro')
    for n, x, y, k, v in (('J6', 29.74, 2.0, 3, False), ('J7', 15.95, 2.0, 6, False), ('JP1', *JP1, 2, True)):
        L = 1.27 * k; q = (x - 1.27, x + 1.27, y - L, y + L) if v else (x - L, x + L, y - 1.27, y + 1.27)
        P = [(x, y + 2.54 * (i - (k - 1) / 2)) if v else (x + 2.54 * (i - (k - 1) / 2), y) for i in range(k)]
        o[n] = (bloco(*q, 0, 2.54), 'preto'); o[n + 'p'] = (Part() + [bloco(a - .32, a + .32, b - .32, b + .32, 2.54, 8.38) for a, b in P], 'ouro')
        o[n + 't'] = (Part() + [bloco(a - .32, a + .32, b - .32, b + .32, -2.6, -0.01) for a, b in P], 'metal')
        if n == 'JP1': o[n + 'j'] = (bloco(*q, 2.6, 8.6) - (Part() + [bloco(a - .33, a + .33, b - .33, b + .33, 2, 8.5) for a, b in P]), 'azul')
    for r in csv.DictReader(open(CSV, encoding='utf-8', newline='')):
        d, f = r['Designator'], r['Footprint']
        if d in o or d.startswith('TP'): continue
        a, b, h = next(v for k, v in TAM.items() if f.startswith(k))
        if float(r['Rotation']) % 180 == 90: a, b = b, a
        x, y = float(r['Center-X(mm)']), float(r['Center-Y(mm)'])
        tipo = {'C': 'bege', 'R': 'preto', 'L': 'cinza', 'F': 'bege', 'Y': 'metal'}.get(d[0], 'preto')
        if 'LED' in f: tipo = 'ledv'
        z = (-PT - h, -PT) if r['Layer'] == 'BottomLayer' else (0, h)
        o[d] = (bloco(x - a / 2, x + a / 2, y - b / 2, y + b / 2, *z), tipo)
    return o


def todas():
    cav, raio = insertos()
    return {'base': base(), 'tampa': tampa(), 'cavalo': cav, 'raio': raio, 'guia_led': guia_chata(LEDX[0]),
            'adaptador_motor': adaptador(), 'porta_ima': porta_ima()}


VIRAR = {'tampa': Rot(180, 0, 0), 'guia_led': Rot(0, 90, 0), 'porta_ima': Rot(180, 0, 0)}

if __name__ == '__main__':
    os.chdir(RAIZ)                      # o exportador de STL não aceita acento no caminho
    for n, s in todas().items():
        assert s.is_valid and len(s.solids()) == 1, (n, len(s.solids()))
        export_step(s, str(RAIZ / f'{n}.step'))
        q = VIRAR.get(n, Rot(0, 0, 0)) * s                         # STL já na posição de impressão
        b = q.bounding_box(); q = Pos(-b.center().X, -b.center().Y, -b.min.Z) * q
        assert export_stl(q, f'{n}.stl', tolerance=0.02, angular_tolerance=0.15)
        b = q.bounding_box().size
        print(f'{n:16s} {b.X:6.1f} x {b.Y:5.1f} x {b.Z:5.1f} mm  {s.volume / 1000:6.2f} cm3')
