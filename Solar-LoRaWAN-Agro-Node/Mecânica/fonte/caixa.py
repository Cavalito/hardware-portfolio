"""Caixa de campo do CampoNode (PCB de 50 x 48 mm), com vedação e prensa-cabos. Gera STEP e STL.

Origem no canto inferior esquerdo da placa, z = 0 na face superior. Unidade: mm.
Uso: python caixa.py
"""
import csv, os, pathlib
from build123d import *
from shapely import affinity
from emblema import emblema

AQUI = pathlib.Path(__file__).resolve().parent
RAIZ = AQUI.parent
PW, PH, PT = 50.0, 48.0, 1.6
X0, X1, Y0, Y1 = -54.0, 52.0, -27.0, 58.0   # espaço interno
PAREDE, PISO, TAMPA = 3.0, 3.0, 3.2
APOIO = 6.0                             # altura da placa sobre o fundo
ZP = -PT - APOIO                        # piso
Z0 = ZP - PISO                          # face de baixo
ZR = 20.0                               # borda da base
ZT = ZR + TAMPA                         # face de cima da tampa
ABA = 5.8                               # largura da borda, com a canaleta da vedação
CAN_R, CAN_L, CAN_P = 2.9, 2.5, 1.5     # canaleta: distância até o interior, largura, profundidade (cordão de 2 mm)
FUROS = [(3.5, 12.3), (46.5, 12.3), (3.5, 44.5), (46.5, 44.5)]
CANTOS = [(x, y) for x in (X0 - 4.2, X1 + 4.2) for y in (Y0 - 4.2, Y1 + 4.2)]
PRENSA = [(-20.5, 'SOL'), (-0.5, 'CHUVA'), (19.5, 'SOLO'), (39.2, 'SONDA')]    # PG7
ZG = 3.4                                # altura do eixo dos prensa-cabos
SMA = (44.0, 7.0)                       # x, z do conector da antena
SHT = (46.5, 37.0)
VENT_Z = 5.5
BAT = (-42.0, 15.5)                     # suporte de uma célula 18650, ao longo de y
TECLAS = {'BOOT': (35.5, 40.5), 'RESET': (18.5, 32.0)}   # x, início da alavanca
PINO_Y, PINO_Z = 50.4, -4.6
EMB, EMB_ESC = (-1.0, 21.0), 1.5
EMB_FUNDO, EMB_ALT, EMB_FOLGA = 1.0, 1.4, 0.12
CX, CY = (X0 + X1) / 2, (Y0 + Y1) / 2


def bloco(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)
def cil(x, y, r, z0, z1): return Pos(x, y, (z0 + z1) / 2) * Cylinder(r, z1 - z0)
def cilx(y, z, r, x0, x1): return Pos((x0 + x1) / 2, y, z) * Rot(0, 90, 0) * Cylinder(r, x1 - x0)
def cily(x, z, r, y0, y1): return Pos(x, (y0 + y1) / 2, z) * Rot(90, 0, 0) * Cylinder(r, y1 - y0)
def prisma(a, r, z0, z1):
    return Pos(CX, CY, z0) * extrude(RectangleRounded(X1 - X0 + 2 * a, Y1 - Y0 + 2 * a, r), z1 - z0)


def poligono(p, z0, z1):
    f = make_face(Polyline(*p.exterior.coords))
    for i in p.interiors: f -= make_face(Polyline(*i.coords))
    s = extrude(Pos(EMB[0], EMB[1], z0) * f, z1 - z0)
    return s if s.bounding_box().max.Z > z0 + 0.01 else extrude(Pos(EMB[0], EMB[1], z0) * f, z0 - z1)


def texto(t, x, y, tam, z, fundo):
    return Pos(x, y, z - fundo) * extrude(Text(t, tam, font='Arial', font_style=FontStyle.BOLD), fundo + 1)
def desenho(): return [affinity.scale(g, EMB_ESC, EMB_ESC, origin=(0, 0)) for g in emblema()]
def canaleta(z0, z1): return prisma(CAN_R + CAN_L / 2, 4 + CAN_R + CAN_L / 2, z0, z1) - prisma(CAN_R - CAN_L / 2, 4 + CAN_R - CAN_L / 2, z0 - 1, z1 + 1)


def base():
    c = prisma(PAREDE, 7.0, Z0, ZR)
    c = chamfer(c.faces().sort_by(Axis.Z)[0].edges(), 1.0)
    aba = prisma(ABA, 4 + ABA, ZR - 7.4, ZR); c += chamfer(aba.faces().sort_by(Axis.Z)[0].edges(), 2.7)
    for x, y in CANTOS:                  # torres dos parafusos, fora da vedação
        c += cil(x, y, 5.0, Z0, ZR)
    c -= prisma(0, 4.0, ZP, ZR + 1)
    c -= canaleta(ZR - CAN_P, ZR + 1)
    for x, y in CANTOS: c -= cil(x, y, 2.0, ZR - 9, ZR + 1)
    for x, y in FUROS:                   # apoios da placa, com inserto M3 de 4 mm
        c += cil(x, y, 3.6, ZP - 0.5, -PT) - cil(x, y, 2.0, -PT - 4.6, 1)
    for x, _ in PRENSA: c -= cily(x, ZG, 6.35, Y0 - 9, Y0 + 1)
    c -= cily(SMA[0], SMA[1], 3.3, Y1 - 1, Y1 + 9)
    for dy, dz in [(0, 0)] + [(3 * a, 2.6 * b) for a, b in ((1, 0), (-1, 0), (.5, 1), (-.5, 1), (.5, -1), (-.5, -1))]:
        c -= cilx(SHT[1] + dy, VENT_Z + dz, 1.0, X1 - 1, X1 + 5)
    c -= cilx(SHT[1], VENT_Z, 6.2, X1 - 1, X1 + 0.6)          # assento da membrana adesiva de 12 mm
    c -= bloco(X1 - 1, X1 + 1.6, 17.5, 26.5, -3, 13)           # rebaixo para dobrar os fios do plugue Qwiic
    # aba contra chuva sobre a ventilação (o lado dos cabos fica para baixo)
    viseira = bloco(X1 + 2.9, X1 + 9.4, SHT[1] - 9, SHT[1] + 10, ZP, 13) - bloco(X1 + 2, X1 + 7.4, SHT[1] - 10, SHT[1] + 8, ZP + 2, 11)
    c += viseira - prisma(0, 4, ZP - 9, ZR + 9)
    for s in (-1, 1): c += bloco(BAT[0] + s * 11.7 - 0.8, BAT[0] + s * 11.7 + 0.8, BAT[1] - 25, BAT[1] + 25, ZP - 0.5, ZP + 5)
    for x, _ in TECLAS.values():         # mancais das alavancas
        for s in (-1, 1): c += bloco(x + s * 4.0 - 1.0, x + s * 4.0 + 1.0, 48.6, 52.2, ZP - 0.5, -2.4)
        c -= cilx(PINO_Y, PINO_Z, 0.95, x - 5.2, x + 5.2)
    for s, x in ((-1, X0 - PAREDE), (1, X1 + PAREDE)):         # orelhas: parafuso de 4 mm ou abraçadeira
        o = bloco(min(x - s, x + s * 15), max(x - s, x + s * 15), 0, 26, Z0, Z0 + 4)
        o -= cil(x + s * 9, 13, 2.25, Z0 - 1, Z0 + 5) + bloco(x + s * 9 - 1.8, x + s * 9 + 1.8, 2.5, 8.5, Z0 - 1, Z0 + 5) + bloco(x + s * 9 - 1.8, x + s * 9 + 1.8, 17.5, 23.5, Z0 - 1, Z0 + 5)
        c += o
    return c


def tampa(textos=True):
    c = prisma(ABA, 4 + ABA, ZR, ZT)
    topo = lambda s: chamfer(s.faces().sort_by(Axis.Z)[-1].edges(), 0.8)
    c = topo(c)
    for x, y in CANTOS: c += topo(cil(x, y, 5.0, ZR, ZT))
    c += prisma(-0.25, 3.75, ZR - 2, ZR + 0.5) - prisma(-1.85, 2.15, ZR - 3, ZR + 0.5)
    x0, x1, y0, y1 = 42.6, X1 - 0.5, 31.6, 41.1                 # câmara do sensor de ar
    c += bloco(x0, x1, y0, y1, 1.0, ZR + 0.5) - bloco(x0 + 1.2, x1 + 1, y0 + 1.2, y1 - 1.2, 0, ZR)
    for x, y in CANTOS: c -= cil(x, y, 1.7, ZR - 1, ZT + 1)
    for g in desenho(): c -= poligono(g.buffer(EMB_FOLGA, join_style=2), ZT - EMB_FUNDO, ZT + 1)
    if not textos: return c
    c -= texto('CampoNode', CX, -9.0, 7.0, ZT, 0.5)
    for x, t in PRENSA: c -= texto(t, x, -24.5, 3.4, ZT, 0.5)
    c -= texto('ANTENA', SMA[0], 55.5, 3.0, ZT, 0.5)
    return c


def alavanca(n):
    """Leva o toque até a tecla, que fica na face de baixo da placa."""
    x, y = TECLAS[n]
    c = bloco(x - 2.6, x + 2.6, y, 57, -5.9, -3.35) + bloco(x - 2.6, x + 2.6, 53, 57, -5.9, 4)
    return c - cilx(PINO_Y, PINO_Z, 1.0, x - 4, x + 4)


def insertos():
    a, b = desenho(); return poligono(a, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT), poligono(b, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT)


# ---- peças compradas ----
def hexagono(af, comp): return extrude(RegularPolygon(af / 2, 6, major_radius=False), comp)
def prensa(x):
    """Prensa-cabo PG7: rosca de 12,5 mm, corpo por fora e porca por dentro."""
    y = Y0 - PAREDE
    f = lambda y0, s: Pos(x, y0, ZG) * Rot(90, 0, 0) * s        # extrusão para -y
    corpo = f(y, hexagono(15, 5)) + f(y - 5, Cylinder(6.6, 9, align=(Align.CENTER, Align.CENTER, Align.MIN))) + cily(x, ZG, 6.2, y, Y0 + 5)
    return corpo - cily(x, ZG, 2.6, y - 20, Y0 + 9), f(Y0 + 4.6, hexagono(17, 4.5)) - cily(x, ZG, 6.25, Y0 - 1, Y0 + 9)
def antena():
    x, z = SMA; y = Y1 + PAREDE
    metal = cily(x, z, 3.1, Y1 - 6, y + 9) + Pos(x, y + 2, z) * Rot(90, 0, 0) * hexagono(8, 1.9) + Pos(x, Y1 - 0.1, z) * Rot(90, 0, 0) * hexagono(8, 2)
    return metal, cily(x, z, 4.6, y + 3.6, y + 16) - cily(x, z, 3.12, y, y + 9.05) + cily(x, z, 3.9, y + 15.9, y + 95)
def bateria():
    x, y = BAT; z = ZP + 0.6
    s = bloco(x - 10.4, x + 10.4, y - 38.8, y + 38.8, z, z + 14.6) - bloco(x - 9.4, x + 9.4, y - 36.5, y + 36.5, z + 1.2, z + 20) - bloco(x - 11, x + 11, y - 22, y + 22, z + 9, z + 20)
    return s, cily(x, z + 10.6, 9.2, y - 32.6, y + 32.6), bloco(x - 9, x + 9, y - 36, y + 36, ZP, z)
def vedacao():
    r = 0.99; return prisma(CAN_R + r, 4 + CAN_R + r, ZR - CAN_P, ZR) - prisma(CAN_R - r, 4 + CAN_R - r, ZR - CAN_P - 1, ZR + 1)
def pinos(): return [cilx(PINO_Y, PINO_Z, 0.875, x - 4.9, x + 4.9) for x, _ in TECLAS.values()]
def membrana(): return cilx(SHT[1], VENT_Z, 6.0, X1 + 0.1, X1 + 0.6)


# ---- placa e componentes ----
CSV = RAIZ.parent / 'Hardware/Fabrication/CampoNode_PickPlace.csv'
TAM = {'CAP_0402': (1, .5, .55), 'RES_0402': (1, .5, .4), 'CAP_0603': (1.6, .8, .9), 'CAP_0805': (2, 1.25, 1.35), 'RES_1206': (3.2, 1.6, 1.0), 'LED_0603': (1.6, .8, .8),
       'D_SMA': (5.2, 2.6, 2.4), 'SOD-323': (2.6, 1.3, 1.1), 'SOT-23-3': (2.6, 3.0, 1.15), 'SOT23-6': (2.8, 2.9, 1.3), 'FP-RT9080': (2.8, 2.9, 1.1), 'QFN-16': (3, 3, 1),
       'SOIC-8': (6.0, 4.9, 1.75), 'L_4030': (4.2, 4.2, 3.1), 'DFN-4': (1.5, 1.5, .6), 'U.FL': (3.1, 3.0, 1.25), 'RAK3172': (15.0, 15.5, 3.5), 'FP-ESP32': (13.2, 16.6, 2.4)}
BORNES = {'J3': (5.94, 2), 'J7': (14.5, 2), 'J6': (24.81, 3), 'J5': (38.62, 4)}


def placa():
    p = bloco(0, PW, 0, PH, -PT, 0)
    for x, y in FUROS: p -= cil(x, y, 1.6, -PT - 1, 1)
    return p


def pecas():
    """nome -> (sólido, tipo)."""
    o = {}
    for n, (x, k) in BORNES.items():
        m = 1.75 * k + 0.12; c = bloco(x - m, x + m, 0.4, 8.3, 0, 8.6); t = Part(); p = Part()
        for i in range(k):
            q = x + 3.5 * (i - (k - 1) / 2)
            c -= bloco(q - 1.3, q + 1.3, 0, 3.4, 0.8, 4.2) + cil(q, 5.05, 1.45, 7.4, 9)
            t += cil(q, 5.05, 1.4, 6.8, 8.2) - bloco(q - 2, q + 2, 4.8, 5.3, 7.7, 9); p += cil(q, 5.05, .5, -4.0, 0)
        o[n], o[n + 'm'], o[n + 't'] = (c, 'verdeborne'), (t, 'metal'), (p, 'metal')
    o['J1'] = (bloco(-0.6, 6.8, 27.25 - 4.47, 27.25 + 4.47, 0, 3.2) - bloco(-1, 5, 27.25 - 4.1, 27.25 + 4.1, .4, 2.8), 'metal'); o['J1l'] = (bloco(0.4, 5.5, 27.25 - 3.3, 27.25 + 3.3, 1.2, 1.95), 'preto')
    o['J2'] = (bloco(0.2, 7.8, 15.85, 21.75, 0, 4.8) - bloco(0, 6, 16.6, 21, .7, 4.1), 'branco')
    o['J8'] = (bloco(45.22, 49.47, 19.0, 25.0, 0, 2.95) - bloco(46.4, 50, 19.6, 24.4, .6, 2.4), 'branco')
    for n, x, y in (('SW1', 18.5, 34.6), ('SW2', 35.5, 43.0)): o[n] = (bloco(x - 2.6, x + 2.6, y - 2.6, y + 2.6, -PT - 1.15, -PT), 'metal'); o[n + 'b'] = (cil(x, y, 1.0, -PT - 1.5, -PT - 1.15), 'preto')
    for r in csv.DictReader(open(CSV, encoding='utf-8-sig')):
        d, f = r['Designator'], r['Footprint']
        if d in o or d.startswith(('TP', 'H', 'FID', 'JP')) or r['Comment'] == 'NC': continue
        a, b, h = next(v for k, v in TAM.items() if f.startswith(k))
        if float(r['Rotation']) % 180 == 90: a, b = b, a
        x, y = float(r['Center-X(mm)']), float(r['Center-Y(mm)']); z = (0, h) if r['Layer'] == 'TopLayer' else (-PT - h, -PT)
        if d == 'U3':                    # blindagem até o fim dos pads; antena na borda de cima
            o[d] = (bloco(x - 6.6, x + 6.6, 31.4, 48.0, 0, .8), 'preto'); o['U3b'] = (bloco(x - 6.1, x + 6.1, 32.0, 42.0, .8, 2.4), 'metal'); continue
        if d == 'U4': o[d] = (bloco(x - a / 2, x + a / 2, y - b / 2, y + b / 2, 0, .8), 'preto'); o['U4b'] = (bloco(x - 6.9, x + 6.9, y - 7, y + 7, .8, h), 'metal'); continue
        o[d] = (bloco(x - a / 2, x + a / 2, y - b / 2, y + b / 2, *z), 'ledv' if 'LED' in f else {'C': 'bege', 'L': 'cinza', 'F': 'bege', 'J': 'ouro'}.get(d[0], 'preto'))
    return o


def todas():
    a, b = insertos(); return {'base': base(), 'tampa': tampa(), 'cavalo': a, 'raio': b, 'alavanca_boot': alavanca('BOOT'), 'alavanca_reset': alavanca('RESET')}
VIRAR = {'tampa': Rot(180, 0, 0), 'alavanca_boot': Rot(0, 90, 0), 'alavanca_reset': Rot(0, 90, 0)}

if __name__ == '__main__':
    os.chdir(RAIZ)                      # o exportador de STL não aceita acento no caminho
    for n, s in todas().items():
        assert s.is_valid and len(s.solids()) == 1, (n, len(s.solids()))
        export_step(s, str(RAIZ / f'{n}.step'))
        q = VIRAR.get(n, Rot(0, 0, 0)) * s; b = q.bounding_box(); q = Pos(-b.center().X, -b.center().Y, -b.min.Z) * q
        assert export_stl(q, f'{n}.stl', tolerance=0.02, angular_tolerance=0.15)
        b = q.bounding_box().size; print(f'{n:15s} {b.X:6.1f} x {b.Y:5.1f} x {b.Z:5.1f} mm  {s.volume / 1000:6.2f} cm3')
