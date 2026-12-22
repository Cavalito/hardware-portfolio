"""Caixa do nó CAN e RS-485 (PCB REV B, 90 x 65 mm), para trilho DIN de 35 mm. Gera STEP e STL.

Origem no canto inferior esquerdo da placa, z = 0 na face superior. Unidade: mm.
Uso: python caixa.py
"""
import csv, os, pathlib
from build123d import *
from shapely import affinity
from emblema import emblema

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PW, PH, PT = 90.0, 65.0, 1.6            # placa
FOLGA, PAREDE = 0.5, 2.4                # folga em volta da placa, parede
PISO, APOIO, TETO = 2.4, 4.5, 2.2       # fundo, altura dos apoios, tampa
ALT = 11.0                              # altura livre sobre a placa (borne: 10,0 +/- 0,4)
SPLIT = 1.6                             # altura da junção base/tampa
LAB, LABF = 2.0, 0.15                   # encaixe da junção e sua folga
FUROS = [(3.5, 3.5), (86.5, 3.5), (3.5, 61.5), (86.5, 61.5)]
# bornes: nome -> (centro x, centro y, polos, lado do fio)
BORNES = {'J1': (14.4, 61.13, 3, 'cima'), 'J7': (68.0, 61.13, 6, 'cima'), 'J6': (21.9, 3.87, 6, 'baixo'),
          'J4': (86.13, 40.0, 4, 'dir'), 'J5': (86.13, 16.9, 4, 'dir')}
LEDS = [(34.7, 41.3), (70.05, 54.0), (65.05, 54.0), (60.05, 54.0), (55.05, 54.0)]   # guias redondas
BARRAS, BARRA_Y = (43.8, 45.4, 47.0), 35.2                                          # COM, ERR, RUN: guias chatas
DIP = (47.8, 6.0)
RESET = (5.0, 37.05)
EMB, EMB_ESC = (45.4, 21.9), 0.80
EMB_FUNDO, EMB_ALT, EMB_FOLGA = 1.0, 1.4, 0.12

Z0 = -PT - APOIO - PISO                 # face de baixo da caixa
ZP = -PT - APOIO                        # piso
ZT = ALT + TETO                         # face de cima da tampa
CX, CY = PW / 2, PH / 2
FIX = [(CX + a, CY + b) for a in (-10, 10) for b in (-14, 10)]     # parafusos do suporte de trilho


def bloco(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)


def cil(x, y, r, z0, z1):
    return Pos(x, y, (z0 + z1) / 2) * Cylinder(r, z1 - z0)


def cily(x, z, r, y0, y1):
    return Pos(x, (y0 + y1) / 2, z) * Rot(90, 0, 0) * Cylinder(r, y1 - y0)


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
    return [(x, y + v) for v in d] if lado == 'dir' else [(x + v, y) for v in d]


def corpo_borne(n, f=0.0):
    """Volume do borne com folga f. O fio entra pelo lado de 3,5 mm."""
    x, y, k, lado = BORNES[n]; m = 2.5 * k + f
    a, b = (-3.5 - f, 4.1 + f) if lado == 'baixo' else (-4.1 - f, 3.5 + f)
    return (x + a, x + b, y - m, y + m) if lado == 'dir' else (x - m, x + m, y + a, y + b)


def aberturas():
    o = Part()
    for n, (x, y, k, lado) in BORNES.items():
        m = 2.5 * k - 0.2
        q = {'cima': (x - m, x + m, PH - 0.6, PH + 6), 'baixo': (x - m, x + m, -6, 0.6), 'dir': (PW - 0.6, PW + 6, y - m, y + m)}[lado]
        o += bloco(*q, SPLIT - 0.6, 7.0)
    return o


def base():
    c = prisma(EXT, 5.0, Z0, SPLIT)
    c = chamfer(c.faces().sort_by(Axis.Z)[0].edges(), 1.0)
    c -= prisma(INT, 2.6, ZP, SPLIT + 1)
    c -= prisma(MEIO + LABF, 3.7, SPLIT - LAB - LABF, SPLIT + 1)
    miolo = prisma(INT, 2.6, ZP - 0.5, -PT)
    for x, y in FUROS:
        c += (cil(x, y, 4.3, ZP - 0.5, -4.2) + cil(x, y, 3.1, -4.3, -PT)) & miolo
        c -= cil(x, y, 1.7, Z0 - 1, 0) + cil(x, y, 3.1, Z0 - 1, Z0 + 3.2)
    for x, y in FIX:                     # insertos M3 colocados por baixo, para o suporte de trilho
        c += cil(x, y, 4.0, ZP - 0.5, ZP + 3.0)
        c -= cil(x, y, 2.0, Z0 - 1, ZP + 2.0)
    c -= aberturas()
    for k in range(6):                   # ventilação do fundo, sob o driver das saídas e a fonte
        c -= bloco(64 + 4 * k - 0.8, 64 + 4 * k + 0.8, 34, 50, Z0 - 1, ZP + 1)
        c -= bloco(10 + 3.6 * k - 0.8, 10 + 3.6 * k + 0.8, 34, 50, Z0 - 1, ZP + 1)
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
        c += (cil(x, y, 3.1, 0, ALT + 0.5) + canto) & miolo
    for n in BORNES:                     # folga para o dente lateral de 0,5 mm dos bornes
        c -= bloco(*corpo_borne(n, 0.7), -1, ALT - 0.01) & prisma(INT, 2.6, -1, ALT)
    for x, y in FUROS:
        c -= cil(x, y, 2.0, -1, 6.5)     # inserto M3 de 4 mm
    for x, y in LEDS:
        c += cil(x, y, 1.9, 1.5, ALT + 0.5) & miolo
        c -= cil(x, y, 1.2, 0, ZT + 1)
    c += bloco(42.2, 48.6, BARRA_Y - 2.2, BARRA_Y + 2.2, 1.5, ALT + 0.5)
    for x in BARRAS:
        c -= bloco(x - 0.55, x + 0.55, BARRA_Y - 1.25, BARRA_Y + 1.25, 0, ZT + 1)
    c += cil(*RESET, 2.6, 3.0, ALT + 0.5)
    c -= cil(*RESET, 1.4, 0, ZT + 1)
    c -= aberturas()
    for n in BORNES:
        for x, y in polos(n): c -= cil(x, y, 2.1, ALT - 1, ZT + 1)
    x, y = DIP                           # janela da chave de endereço
    c -= bloco(x - 10, x + 10, y - 3.2, y + 3.2, ALT - 1, ZT + 1) + bloco(x - 10.6, x + 10.6, y - 4, y + 4, ZT - 1.2, ZT + 1)
    c -= cil(x, y - 4, 1.8, ZT - 1.2, ZT + 1)  # unha
    for k in range(7):                   # ventilação lateral
        c -= bloco(-6, 0.6, 14 + 2.8 * k - 0.7, 14 + 2.8 * k + 0.7, 4, 9)
    for g in desenho():
        c -= poligono(g.buffer(EMB_FOLGA, join_style=2), ZT - EMB_FUNDO, ZT + 1)
    if not textos: return c            # corpo sem letras, para conferir mais rápido
    T = [('PE', 9.4, 57.0, 2.6), ('–', 14.4, 57.0, 3.4), ('+', 19.4, 57.0, 3.4), ('24 V', 14.4, 52.6, 3.4)]
    T += [(t, 55.5 + 5 * i, 57.2, 2.8) for i, t in enumerate('4321++')] + [('SAÍDAS', 63.0, 49.4, 3.2)]
    T += [(t, 9.4 + 5 * i, 8.0, 2.8) for i, t in enumerate('1234CC')] + [('ENTRADAS', 21.9, 12.4, 3.2)]
    T += [(t, 81.2, y, 2.6) for t, y in zip(('H', 'L', 'G', 'PE'), (32.5, 37.5, 42.5, 47.5))]
    T += [(t, 81.2, y, 2.6) for t, y in zip(('A', 'B', 'G', 'PE'), (9.4, 14.4, 19.4, 24.4))]
    T += [('3V3', 34.7, 45.4, 2.4), ('RUN', 52.4, 38.0, 2.2), ('ERR', 45.4, 39.6, 2.2), ('COM', 38.4, 38.0, 2.2), ('RESET', 9.0, 33.0, 2.4)]
    for t, a, b, s in T: c -= texto(t, a, b, s, ZT, 0.5)
    c -= texto('CAN', 75.8, 40.0, 3.4, ZT, 0.5, 90) + texto('RS-485', 75.8, 16.9, 3.4, ZT, 0.5, 90)
    return c


def tampinha():
    """Fecha a janela da chave de endereço."""
    x, y = DIP
    c = bloco(x - 10.45, x + 10.45, y - 3.85, y + 3.85, ZT - 1.2, ZT)
    c += bloco(x - 9.9, x + 9.9, y - 3.1, y + 3.1, ZT - 4.2, ZT - 1.1) - bloco(x - 8.9, x + 8.9, y - 2.1, y + 2.1, ZT - 5, ZT - 1.2)
    for s in (-1, 1): c -= bloco(x + 6 * s - 1, x + 6 * s + 1, y - 4, y + 4, ZT - 5, ZT - 1.2)
    return c - texto('ENDEREÇO', x, y - 0.3, 2.8, ZT, 0.4)


def insertos():
    cav, raio = desenho()
    return poligono(cav, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT), poligono(raio, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT)


def guia(x, y):
    return cil(x, y, 1.05, 1.5, ZT + 0.2)


def guia_chata(x):
    return bloco(x - 0.47, x + 0.47, BARRA_Y - 1.17, BARRA_Y + 1.17, 1.5, ZT + 0.2)


# ---- trilho DIN 35 x 7,5: suporte e mordente ----
ZR = Z0 - 6.0                           # plano em que a aba do trilho encosta
PZ = Z0 - 3.4                           # eixo do parafuso do mordente


def suporte():
    c = bloco(CX - 14, CX + 14, CY - 21, CY + 21.5, ZR, Z0)
    c += bloco(CX - 14, CX + 14, CY + 17.8, CY + 21.5, ZR - 3.6, Z0) + bloco(CX - 14, CX + 14, CY + 15.2, CY + 18, ZR - 3.6, ZR - 1.3)
    c -= bloco(CX - 6.2, CX + 6.2, CY - 22, CY - 11, ZR - 1, Z0 - 0.0001 - 1.0)      # canal do mordente
    c -= cily(CX, PZ, 1.7, CY - 12, CY + 2)
    c -= bloco(CX - 3.3, CX + 3.3, CY - 7.5, CY - 4.7, ZR - 1, PZ + 2.85)          # bolso da porca M3
    for x, y in FIX: c -= cil(x, y, 1.7, ZR - 1, Z0 + 1) + cil(x, y, 3.1, ZR - 1, ZR + 3.3)
    return c


def mordente(d=0.0):
    """d: quanto o mordente está aberto."""
    c = bloco(CX - 6, CX + 6, CY - 22.5, CY - 13.5, ZR + 0.2, Z0 - 1.2) + bloco(CX - 6, CX + 6, CY - 22.5, CY - 17.8, ZR - 3.6, ZR + 0.3)
    c += bloco(CX - 6, CX + 6, CY - 18, CY - 15.2, ZR - 3.6, ZR - 1.3)
    c -= cily(CX, PZ, 1.7, CY - 24, CY - 10)
    return Pos(0, -d, 0) * c


def parafuso_mordente():
    return cily(CX, PZ, 2.75, CY - 25.5, CY - 22.5) + cily(CX, PZ, 1.45, CY - 22.6, CY - 2.5) - Pos(CX, CY - 25.5, PZ) * Rot(-90, 0, 0) * extrude(RegularPolygon(1.45, 6), 1.6)


def porca():
    return Pos(CX, CY - 7.3, PZ) * Rot(-90, 0, 0) * extrude(RegularPolygon(2.75, 6, major_radius=False), 2.4) - cily(CX, PZ, 1.5, CY - 9, CY)


def trilho(comp=150):
    e = 1.0
    p = [(-17.5, 0), (-12.5, 0), (-12.5, -6.5), (12.5, -6.5), (12.5, 0), (17.5, 0), (17.5, -e), (13.5, -e), (13.5, -6.5 - e), (-13.5, -6.5 - e), (-13.5, -e), (-17.5, -e), (-17.5, 0)]
    f = make_face(Polyline(*[(0, a, b) for a, b in p]))
    s = extrude(f, comp / 2, dir=(1, 0, 0), both=True)
    for k in (-2, -1, 1, 2): s -= extrude(Pos(30 * k, 0, -10) * SlotOverall(15, 5.2), 6)
    return Pos(CX, CY, ZR) * s


# ---- placa e componentes, com as medidas dos datasheets ----
CSV = RAIZ.parent / 'Hardware/Fabrication/NoIO_V2_PickPlace.csv'
TAM = {'C_0603': (1.6, .8, .9), 'C_0805': (2.0, 1.25, 1.35), 'C_1206': (3.2, 1.6, 1.8), 'C_1210': (3.2, 2.5, 2.7), 'R_0603': (1.6, .8, .5),
       'R_0805': (2.0, 1.25, .6), 'R_1206': (3.2, 1.6, .65), 'LED_0603': (1.6, .8, .8), 'D_SMC': (8.0, 6.0, 2.6), 'D_SOD-123': (3.7, 1.6, 1.25),
       'SOT-23': (2.5, 2.9, 1.1), 'TO-252': (10.0, 6.6, 2.4), 'Fuse': (6.1, 2.7, 2.7), 'L_Bourns': (6.0, 6.0, 4.5), 'VQFN': (2, 2, 1.0),
       'LQFP-48': (9, 9, 1.6), 'SOIC-8': (6.0, 4.9, 1.75), 'SSOP-16': (7.0, 10.3, 2.2), 'HTSSOP-16': (6.4, 5.0, 1.2), 'Crystal': (3.2, 2.5, 1.0)}


def placa():
    p = Pos(CX, CY, -PT) * extrude(RectangleRounded(PW, PH, 2), PT)
    for x, y in FUROS: p -= cil(x, y, 1.6, -PT - 1, 1)
    return p


def borne(n):
    x0, x1, y0, y1 = corpo_borne(n); lado = BORNES[n][3]
    c = bloco(x0, x1, y0, y1, 0, 10); m = Part(); t = Part()
    for x, y in polos(n):
        if lado == 'dir': c -= bloco(x1 - 4, x1 + 1, y - 2, y + 2, 0.9, 5.4); m += bloco(x1 - 4, x1 - 3.4, y - 1.95, y + 1.95, 0.95, 5.3)
        elif lado == 'cima': c -= bloco(x - 2, x + 2, y1 - 4, y1 + 1, 0.9, 5.4); m += bloco(x - 1.95, x + 1.95, y1 - 4, y1 - 3.4, 0.95, 5.3)
        else: c -= bloco(x - 2, x + 2, y0 - 1, y0 + 4, 0.9, 5.4); m += bloco(x - 1.95, x + 1.95, y0 + 3.4, y0 + 4, 0.95, 5.3)
        c -= cil(x, y, 1.95, 8.6, 11); m += cil(x, y, 1.9, 8, 9.5) - bloco(x - 3, x + 3, y - .3, y + .3, 9, 10)
        t += cil(x, y, 0.5, -4.35, -0.01)
    return c, m, t


def pecas():
    """nome -> (sólido, tipo). Peças altas à mão; as demais saem do pick and place."""
    o = {}
    for n in BORNES:
        c, m, t = borne(n); o[n], o[n + 'm'], o[n + 't'] = (c, 'verdeborne'), (m, 'metal'), (t, 'metal')
    o['C1'] = (cil(46.85, 60.35, 4.0, 0.3, 10.0) + bloco(42.7, 51.0, 56.2, 64.5, 0, 1.4), 'metal')
    x, y = DIP
    o['SW3'] = (bloco(x - 11.1, x + 11.1, y - 3.35, y + 3.35, 0.25, 3.6) - (Part() + [bloco(x + 2.54 * (i - 3.5) - .75, x + 2.54 * (i - 3.5) + .75, y - 1.8, y + 1.8, 3.0, 4) for i in range(8)]), 'vermelho')
    o['SW3p'] = (Part() + [bloco(x + 2.54 * (i - 3.5) - .6, x + 2.54 * (i - 3.5) + .6, y + s - .6, y + s + .6, 2.9, 4.05) for i, s in enumerate((1, -1, -1, -1, -1, -1, -1, -1))], 'branco')
    for n, x in (('SW1', 5.0), ('SW2', 13.8)):
        o[n] = (bloco(x - 2.6, x + 2.6, 34.45, 39.65, 0, 1.24), 'metal'); o[n + 'b'] = (cil(x, 37.05, 1.0, 1.24, 1.54), 'preto')
    o['J2'] = (bloco(28.4, 35.2, 20.0, 24.8, 0, 2.5) + [cil(31.8 + 1.27 * i, 22.4 + s, 0.2, 2, 5.8) for i in range(-2, 3) for s in (-.635, .635)], 'preto')
    pinos = lambda x, y, n, vert: [(x, y + 2.54 * (i - (n - 1) / 2)) if vert else (x + 2.54 * (i - (n - 1) / 2), y) for i in range(n)]
    for n, x, y, k, v in (('J3', 26.4, 34.66, 3, True), ('JP1', 77.57, 41.3, 2, False), ('JP2', 73.8, 21.53, 2, True), ('JP3', 77.0, 21.53, 2, True), ('JP4', 80.2, 21.53, 2, True)):
        L = 1.27 * k; q = (x - 1.27, x + 1.27, y - L, y + L) if v else (x - L, x + L, y - 1.27, y + 1.27)
        o[n] = (bloco(*q, 0, 2.54), 'preto'); o[n + 'p'] = (Part() + [bloco(a - .32, a + .32, b - .32, b + .32, 2.54, 8.4) for a, b in pinos(x, y, k, v)], 'ouro')
        if n == 'JP1': o[n + 'j'] = (bloco(q[0], q[1], q[2], q[3], 2.6, 8.6) - (Part() + [bloco(a - .33, a + .33, b - .33, b + .33, 2, 8.5) for a, b in pinos(x, y, k, v)]), 'azul')
    for r in csv.DictReader(l for l in open(CSV, encoding='cp1252') if l.startswith('"')):
        d, f = r['Designator'], r['Footprint']
        if d in o or d.startswith('TP'): continue
        a, b, h = next(v for k, v in TAM.items() if f.startswith(k))
        if float(r['Rotation']) % 180 == 90: a, b = b, a
        x, y = float(r['Center-X(mm)']), float(r['Center-Y(mm)'])
        tipo = {'C': 'bege', 'R': 'preto', 'L': 'cinza', 'F': 'bege', 'Y': 'metal'}.get(d[0], 'preto')
        if 'LED' in f: tipo = 'ledv'
        o[d] = (bloco(x - a / 2, x + a / 2, y - b / 2, y + b / 2, 0, h), tipo)
    return o


def todas():
    cav, raio = insertos()
    return {'base': base(), 'tampa': tampa(), 'tampinha': tampinha(), 'cavalo': cav, 'raio': raio, 'guia_redonda': guia(*LEDS[0]),
            'guia_chata': guia_chata(BARRAS[0]), 'suporte_trilho': suporte(), 'mordente': mordente()}


VIRAR = {'tampa': Rot(180, 0, 0), 'tampinha': Rot(180, 0, 0), 'guia_chata': Rot(0, 90, 0), 'suporte_trilho': Rot(0, 90, 0), 'mordente': Rot(0, 90, 0)}

if __name__ == '__main__':
    os.chdir(RAIZ)                      # o exportador de STL não aceita acento no caminho
    for n, s in todas().items():
        assert s.is_valid and len(s.solids()) == 1, (n, len(s.solids()))
        export_step(s, str(RAIZ / f'{n}.step'))
        q = VIRAR.get(n, Rot(0, 0, 0)) * s                         # STL já na posição de impressão
        b = q.bounding_box(); q = Pos(-b.center().X, -b.center().Y, -b.min.Z) * q
        assert export_stl(q, f'{n}.stl', tolerance=0.02, angular_tolerance=0.15)
        b = q.bounding_box().size
        print(f'{n:14s} {b.X:6.1f} x {b.Y:5.1f} x {b.Z:5.1f} mm  {s.volume / 1000:6.2f} cm3')
