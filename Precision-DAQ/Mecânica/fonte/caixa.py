"""Caixa da placa de aquisição (82 x 51,5 mm). Gera STEP e STL.

Origem no canto inferior esquerdo da placa, z = 0 na face superior. Unidade: mm.
Uso: python caixa.py
"""
import csv, os, pathlib
from build123d import *
from shapely import affinity
from emblema import emblema

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PW, PH, PT = 82.0, 51.5, 1.586          # placa
FOLGA, PAREDE = 0.5, 2.4                # folga em volta da placa, parede
PISO, APOIO, TETO = 2.4, 4.2, 2.2       # fundo, altura dos apoios (pinos dos bornes: 2,8 mm sob a placa), tampa
ALT = 11.0                              # altura livre sobre a placa (bornes: 10,0)
SPLIT = 1.6                             # altura da junção base/tampa
LAB, LABF = 2.0, 0.15                   # encaixe da junção e sua folga
FUROS = [(4, 4), (78, 4), (4, 47.5), (78, 47.5)]
# bornes: nome -> (centro x, centro y, polos, lado do fio)
BORNES = {'J4': (3.72, 27.9, 4, 'esq'), 'J5': (3.72, 12.5, 2, 'esq'), 'J6': (15.1, 47.78, 2, 'cima'), 'J7': (25.9, 47.78, 2, 'cima'),
          'J1': (78.28, 35.0, 2, 'dir'), 'J2': (78.28, 15.0, 3, 'dir')}
LEDX, LEDY = (68.25, 70.99, 73.73), 2.3 # PWR, COM, FLT: guias chatas
SERVICE = (54.4, 4.0)
JP1, SWD = (73.87, 24.6), (62.4, 4.6)
EMB, EMB_ESC = (45.0, 25.0), 0.80
EMB_FUNDO, EMB_ALT, EMB_FOLGA = 1.0, 1.4, 0.12

INSERTO_D, INSERTO_L = 4.0, 4.0         # inserto de latão M3 nos apoios
PARAFUSO = 16.0

Z0 = -PT - APOIO - PISO                 # face de baixo da caixa
ZP = -PT - APOIO                        # piso
ZT = ALT + TETO                         # face de cima da tampa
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
    miolo = prisma(INT + 0.5, 3.0, ZP - 0.5, -PT)
    for x, y in FUROS:                   # apoio com inserto de latão; o fundo fica fechado, sem metal exposto
        c += cil(x, y, 4.0, ZP - 0.5, -PT) & miolo
        c -= cil(x, y, INSERTO_D / 2, Z0 + 1.2, 0)
    c -= aberturas()
    for k in range(9):                   # ventilação na frente, sob a placa
        x = 14 + 3.2 * k; c -= bloco(x - 0.8, x + 0.8, -6, 0.2, ZP + 0.6, -PT - 0.4)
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
    c += bloco(LEDX[0] - 1.6, LEDX[-1] + 1.0, LEDY - 2.2, LEDY + 2.2, 1.6, ALT + 0.5)
    for x in LEDX:
        c -= bloco(x - 0.55, x + 0.55, LEDY - 1.25, LEDY + 1.25, 0, ZT + 1)
    c += cil(*SERVICE, 2.6, 3.0, ALT + 0.5)
    c -= cil(*SERVICE, 1.4, 0, ZT + 1)
    c -= aberturas()
    for n in BORNES:
        for x, y in polos(n): c -= cil(x, y, 2.1, ALT - 1, ZT + 1)
    c -= bloco(JP1[0] - 3.2, JP1[0] + 3.2, JP1[1] - 1.9, JP1[1] + 1.9, ALT - 1, ZT + 1)          # jumper do terminador
    c -= bloco(SWD[0] - 4.9, SWD[0] + 4.7, SWD[1] - 3.4, SWD[1] + 3.4, 1.0, ZT + 1)              # SWD
    for k in range(6):                   # ventilação sobre os LM317M dos laços
        y = 26.0 + 2.8 * k; c -= bloco(15.5, 32.5, y - 0.8, y + 0.8, ALT - 1, ZT + 1)
    for k in range(5):                   # e sobre o conversor de entrada
        x = 54.0 + 3.0 * k; c -= bloco(x - 0.8, x + 0.8, 33.5, 44.5, ALT - 1, ZT + 1)
    for k in range(9):                   # entrada de ar na frente
        x = 14 + 3.2 * k; c -= bloco(x - 0.8, x + 0.8, -6, 0.2, 3.4, 8.5)
    for g in desenho():
        c -= poligono(g.buffer(EMB_FOLGA, join_style=2), ZT - EMB_FUNDO, ZT + 1)
    if not textos: return c              # corpo sem letras, para conferir mais rápido
    T = [(t, 9.9, y, 2.4) for t, y in zip(('F+', 'S+', 'S–', 'F–'), (35.4, 30.4, 25.4, 20.4))] + [('RTD', 9.6, 39.2, 2.2)]
    T += [('+', 9.4, 15.0, 3.0), ('–', 9.4, 10.0, 3.0), ('TC', 13.0, 12.5, 2.2)]
    T += [('–', 12.6, 42.4, 2.6), ('+', 17.6, 42.4, 2.6), ('–', 23.4, 42.4, 2.6), ('+', 28.4, 42.4, 2.6), ('1', 15.1, 42.4, 2.4), ('2', 25.9, 42.4, 2.4), ('4–20 mA', 39.0, 42.4, 2.2)]
    T += [('–', 72.6, 37.5, 3.0), ('+', 72.6, 32.5, 3.0), ('9–30 V', 72.6, 41.8, 2.2)]
    T += [('G', 72.6, 19.9, 2.6), ('B', 72.6, 15.0, 2.6), ('A', 72.6, 10.6, 2.6), ('RS-485', 64.8, 15.0, 2.2), ('120 Ω', 65.6, 24.6, 2.2)]
    T += [('SERVICE', 50.6, 9.0, 2.0), ('SWD', 62.3, 10.0, 2.0)]
    for t, a, b, s in T: c -= texto(t, a, b, s, ZT, 0.5)
    for t, x in zip(('PWR', 'COM', 'FLT'), LEDX): c -= texto(t, x, 6.3, 1.6, ZT, 0.5, 90)
    return c


def insertos():
    cav, raio = desenho()
    return poligono(cav, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT), poligono(raio, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT)


def guia_chata(x):
    return bloco(x - 0.47, x + 0.47, LEDY - 1.17, LEDY + 1.17, 1.5, ZT + 0.2)


def parafuso(x, y, z, comp):
    """M3 de cabeça cilíndrica; z é a face de baixo da cabeça e ele desce comp mm."""
    s = cil(x, y, 2.75, z, z + 3) + cil(x, y, 1.45, z - comp, z + 0.01)
    return s - Pos(x, y, z + 1.6) * extrude(RegularPolygon(1.45, 6), 1.6)


def parafusos(): return [parafuso(x, y, ZT - 3.3, PARAFUSO) for x, y in FUROS]
def insertos_latao(): return [cil(x, y, INSERTO_D / 2, -PT - INSERTO_L, -PT) - cil(x, y, 1.45, Z0, 1) for x, y in FUROS]


# ---- placa e componentes, com as medidas máximas dos datasheets ----
CSV = RAIZ.parent / 'Hardware/Fabrication/PrecisionDAQ_PickPlace.csv'
TAM = {'C_0603': (1.6, .8, .9), 'C_0805': (2.0, 1.25, 1.35), 'C_1206': (3.2, 1.6, 1.8), 'C_1210': (3.2, 2.5, 2.7), 'R_0603': (1.6, .8, .5),
       'R_0805': (2.0, 1.25, .6), 'R_1206': (3.2, 1.6, .65), 'R_2512': (6.6, 3.4, .9), 'LED_0603': (1.6, .8, .8), 'D_SMC': (8.1, 6.2, 2.62),
       'D_SMA': (5.6, 2.9, 2.62), 'D_SOD-123': (3.85, 1.7, 1.35), 'SOT-23-5': (3.0, 3.05, 1.45), 'SOT-23-6': (3.0, 3.05, 1.45), 'SOT-23': (2.6, 3.0, 1.15),
       'TO-252': (10.4, 6.73, 2.38), 'Fuse': (6.3, 2.94, 2.94), 'L_Bourns': (6.3, 6.3, 4.5), 'VQFN': (2.1, 2.1, 1.0),
       'TQFP-32': (7.2, 7.2, 1.2), 'LQFP-32': (9.2, 9.2, 1.6), 'SOIC-8': (6.2, 5.0, 1.75), 'SOIC-20': (10.63, 12.95, 3.55), 'SOT-223': (7.3, 6.7, 1.8),
       'RTD_1206': (3.4, 1.8, .7), 'C_0402': (1.1, .6, .6), 'L_0402': (1.1, .6, .6)}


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
    for n, (x, y) in (('SW1', SERVICE),):
        o[n] = (bloco(x - 2.6, x + 2.6, y - 2.6, y + 2.6, 0, 1.24), 'metal'); o[n + 'b'] = (cil(x, y, 1.0, 1.24, 1.54), 'preto')
    x, y = SWD
    o['J3'] = (bloco(x - 3.2, x + 3.2, y - 1.7, y + 1.7, 0, 2.92), 'preto')
    o['J3p'] = (Part() + [bloco(x + 1.27 * i - .2, x + 1.27 * i + .2, y + s - .2, y + s + .2, 2.92, 5.97) for i in range(-2, 3) for s in (-.635, .635)], 'ouro')
    for n, x, y, k, v in (('JP1', *JP1, 2, False),):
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
        o[d] = (bloco(x - a / 2, x + a / 2, y - b / 2, y + b / 2, 0, h), tipo)
    return o


def todas():
    cav, raio = insertos()
    return {'base': base(), 'tampa': tampa(), 'cavalo': cav, 'raio': raio, 'guia_led': guia_chata(LEDX[0])}


VIRAR = {'tampa': Rot(180, 0, 0), 'guia_led': Rot(0, 90, 0)}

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
