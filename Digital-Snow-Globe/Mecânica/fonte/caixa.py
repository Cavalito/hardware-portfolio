"""Base e cúpula do globo de neve. Gera STEP e STL.

Eixos: x para a direita, y para cima, z para quem olha. Origem no centro da placa, z = 0 no eixo do globo.
Unidade: mm. Uso: python caixa.py
"""
import csv, os, pathlib
from build123d import *
from shapely import affinity
from emblema import emblema

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PR, PT = 29.0, 1.586                    # placa: raio e espessura
ZF = -10.0                              # face da frente da placa
ZB = ZF - PT                            # face de trás
FUROS = [(-20.3, -13.5), (20.3, -13.5)]
USB, BOTAO, NTC = (10.0, -20.5), (0.3, -21.3), (16.75, -18.6)
USB_ALT, BOTAO_ALT = 7.46, 2.95         # quanto saem da face de trás

# cúpula: esfera de 80 mm com saia e três garras
CR, CP, CY0 = 40.0, 2.0, 8.0            # raio externo, parede, altura do centro
SR, SY = 35.0, -15.5                    # saia: raio externo e borda de baixo
GARRA_R, GARRA_H, GARRA_ANG = 36.5, 1.4, 14.0
ANGULOS = (90, 210, 330)

# corpo
TOPO, DECK, DECK_E = -12.2, -15.7, 1.6  # borda do colar, piso da cúpula e sua espessura
PAREDE = 2.4
PERFIL = [(38.5, -12.2), (38.5, -16.0), (39.6, -18.5), (40.6, -23.0), (42.2, -29.0), (44.6, -35.0), (45.6, -37.0), (45.6, -40.4)]
RASGO = (29.9, ZF + 1.0, -18.9)         # abertura do piso para a placa: meia largura, z da frente, z de trás
TUN = (3.3, 16.7, -24.1, -16.9)         # túnel do conector: x, x, y, y
TPAR = 1.2
BX, BR = -1.2, 3.2                      # haste do botão: eixo x e raio
MED_R, MED_Z, MED_Y = 11.6, 44.4, -26.4 # medalhão do emblema
EMB_ESC, EMB_FUNDO, EMB_ALT, EMB_FOLGA = 0.70, 1.0, 1.4, 0.12

# chassi
PISO, FUNDO = -38.0, -40.4              # face de cima e de baixo do fundo
FIX = [(-33, 13), (33, 13), (-33, -15), (33, -15)]   # M3 por baixo
CEL = (36.0, 5.4, 30.5)                 # célula: x, altura máxima, z
CZ = -12.0                              # centro da célula
CEL_FOLGA, CEL_CHEIA = 0.75, 7.2        # folga lateral; altura livre para a célula inchar
FAL = (20.0, 4.87, 13.0); FZ = 16.5     # alto-falante, voltado para baixo
PE = 3.0


def bloco(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)


def cz(x, y, r, z0, z1): return Pos(x, y, (z0 + z1) / 2) * Cylinder(r, z1 - z0)            # eixo em z
def cy(x, z, r, y0, y1): return Pos(x, (y0 + y1) / 2, z) * Rot(90, 0, 0) * Cylinder(r, y1 - y0)  # eixo em y


def torno(pts):
    return revolve(make_face(Polyline(*pts, close=True)), Axis.Y)


def setor(r, a0, a1, y0, y1):
    """Fatia de cilindro entre dois ângulos, medidos no plano xz a partir de +x."""
    import math
    n = 12; P = [(0, 0)] + [(r * 1.4 * math.cos(math.radians(a0 + (a1 - a0) * k / n)), r * 1.4 * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]
    f = make_face(Polyline(*P, close=True))
    s = Pos(0, y0, 0) * Rot(-90, 0, 0) * extrude(f, y1 - y0)
    return s & cy(0, 0, r, y0, y1)


def cupula():
    ye, yi = CY0 - (CR**2 - SR**2)**0.5, CY0 - ((CR - CP)**2 - (SR - CP)**2)**0.5
    topo, e = CY0 + CR, 0.05            # topo com um ponto chato de 0,1 mm: a malha do STL fecha sem triângulo nulo
    q = 0.70710678
    fora = ThreePointArc((e, topo), (CR * q, CY0 + CR * q), (SR, ye)); r = CR - CP; dentro = ThreePointArc((SR - CP, yi), (r * q, CY0 + r * q), (e, topo - CP))
    P = [(SR, ye), (SR, SY), (SR - CP, SY), (SR - CP, yi)]; Q = [(e, topo - CP), (0, topo - CP), (0, topo), (e, topo)]
    c = revolve(make_face([fora, *[Line(u, v) for u, v in zip(P, P[1:])], dentro, *[Line(u, v) for u, v in zip(Q, Q[1:])]]), Axis.Y)
    for a in ANGULOS:
        c += setor(GARRA_R, a - GARRA_ANG / 2, a + GARRA_ANG / 2, SY, SY + GARRA_H) - cy(0, 0, SR - 0.6, SY - 1, SY + 3)
    return c


def corpo():
    c = torno([(0, PERFIL[0][1]), *PERFIL, (0, PERFIL[-1][1])])
    c = c + cz(0, MED_Y, MED_R, 30, MED_Z)
    # cavidade: acompanha a parede de fora
    c -= torno([(0, DECK - DECK_E), (36.1, DECK - DECK_E), (37.2, -18.9), (38.2, -23.0), (39.8, -29.0), (42.2, -35.0), (42.6, -36.6), (42.6, FUNDO - 1), (0, FUNDO - 1)])
    # encaixe da cúpula: entra reto e gira 30 graus até o batente
    c -= cy(0, 0, SR + 0.25, DECK, TOPO + 1)
    for a in ANGULOS:
        h = GARRA_ANG / 2 + 1.5
        c -= setor(GARRA_R + 0.3, a - 30 - h, a - 30 + h, DECK, TOPO + 1)
        c -= setor(GARRA_R + 0.3, a - 30 - h, a + h, DECK, DECK + GARRA_H + 0.5)
    # túnel do USB-C e guia do botão, fundidos na parede de trás
    dentro = torno([(0, DECK - 0.1), (37.5, DECK - 0.1), (39.4, -20), (42.5, -32), (0, -32)])
    x0, x1, y0, y1 = TUN
    c += bloco(BX - BR - 1.6, x1 + TPAR, y0 - TPAR - 0.6, DECK - 0.5, -45, -19.4) & dentro
    c -= bloco(x0, x1, y0, y1, -50, -19.0)
    c -= bloco(x0 - 0.0, x1 + 1.6, y0 - 1.6, y1, -50, -38.6)            # boca mais larga para os dedos
    c -= cz(BX, BOTAO[1], BR + 0.2, -50, -19.0)
    # abertura do piso
    c -= bloco(-RASGO[0], RASGO[0], DECK - DECK_E - 0.01, DECK + 1, RASGO[2], RASGO[1])
    for x, _ in FUROS: c -= bloco(x - 3, x + 3, DECK - DECK_E - 0.01, DECK + 1, RASGO[1] - 0.1, ZF + 2.4)   # passam as cabeças dos M2,5
    # torres dos parafusos de baixo
    for x, z in FIX:
        t = cy(x, z, 4.2, PISO + 0.2, -22) & torno([(0, -20), (39.0, -20), (41.0, -29), (43.5, -36), (43.5, -41), (0, -41)])
        c += t; c -= cy(x, z, 2.0, PISO - 1, -31.5)
    for g in desenho():
        c -= poligono(g.buffer(EMB_FOLGA, join_style=2), MED_Z - EMB_FUNDO, MED_Z + 1)
    return c


def poligono(p, z0, z1):
    f = make_face(Polyline(*[(x, y) for x, y in p.exterior.coords]))
    for i in p.interiors: f -= make_face(Polyline(*[(x, y) for x, y in i.coords]))
    s = extrude(Pos(0, MED_Y, z0) * f, z1 - z0)
    return s if s.bounding_box().max.Z > z0 + 0.01 else extrude(Pos(0, MED_Y, z0) * f, z0 - z1)


def desenho(): return [affinity.scale(g, EMB_ESC, EMB_ESC, origin=(0, 0)) for g in emblema()]
def insertos():
    a, b = desenho()
    return poligono(a, MED_Z - EMB_FUNDO, MED_Z - EMB_FUNDO + EMB_ALT), poligono(b, MED_Z - EMB_FUNDO, MED_Z - EMB_FUNDO + EMB_ALT)


def chassi():
    c = cy(0, 0, 42.3, FUNDO, PISO)
    for x, z in FIX:                     # pés em volta dos parafusos, com a cabeça embutida
        c += cy(x, z, 5.0, FUNDO - PE, FUNDO)
        c -= cy(x, z, 1.7, FUNDO - PE - 1, PISO + 1) + cy(x, z, 3.1, FUNDO - PE - 1, FUNDO - PE + 3.2)
    for x, y in FUROS:                   # colunas da placa: ela encosta na frente delas
        s = 1 if x > 0 else -1
        a, b = sorted((s * 18.5, s * 23.7))
        c += bloco(a, b, PISO - 0.5, y + 3.0, ZB - 6.8, ZB)
        c += bloco(a, b, PISO - 0.5, -30.5, ZB - 6.8, ZB + 5.0)       # pé mais largo
        c -= cz(x, y, 1.05, ZB - 6.0, ZB + 1)
    # berço da célula, com tampa de correr
    hx, hz = CEL[0] / 2 + CEL_FOLGA, CEL[2] / 2 + CEL_FOLGA
    y1 = PISO + CEL_CHEIA + 1.4 + 1.0
    for s in (-1, 1):
        a, b = sorted((s * hx, s * (hx + 2.2)))
        c += bloco(a, b, PISO - 0.5, y1, CZ - hz - 1.6, CZ + hz)
    c += bloco(-hx - 1, hx + 1, PISO - 0.5, PISO + CEL_CHEIA, CZ - hz - 1.6, CZ - hz)
    c += bloco(-hx - 1, hx + 1, PISO - 0.5, PISO + 5.0, CZ + hz, CZ + hz + 1.4)
    c -= bloco(-hx - 1.1, hx + 1.1, PISO + CEL_CHEIA, PISO + CEL_CHEIA + 1.4, CZ - hz - 0.3, 40)  # trilho
    c -= bloco(-16, -8, PISO + 2.0, PISO + 12, CZ - hz - 3, CZ - hz + 0.5)                       # saída dos fios
    # berço do alto-falante e grade
    fx, fz = FAL[0] / 2 + 0.3, FAL[2] / 2 + 0.3
    m = bloco(-fx - 1.4, fx + 1.4, PISO - 0.5, PISO + 3.0, FZ - fz - 1.4, FZ + fz + 1.4) - bloco(-fx, fx, PISO, PISO + 4, FZ - fz, FZ + fz)
    c += m - bloco(-fx - 2, -fx + 1, PISO, PISO + 4, FZ - 2.5, FZ + 2.5) - bloco(fx - 1, fx + 2, PISO, PISO + 4, FZ - 2.5, FZ + 2.5)
    for i in range(-3, 4):
        for j in (-1, 0, 1): c -= cy(i * 2.5, FZ + j * 3.2, 0.8, FUNDO - 1, PISO + 1)
    for t, z, s in (('SNOW GLOBE', -6, 4.6), ('REV A  2026', -14, 3.4)):
        c -= Pos(0, FUNDO + 0.5, z) * Rot(90, 0, 0) * extrude(Text(t, s, font='Arial', font_style=FontStyle.BOLD), 1)
    return c


def tampa_celula():
    hx, hz = CEL[0] / 2 + CEL_FOLGA, CEL[2] / 2 + CEL_FOLGA
    t = bloco(-hx - 0.85, hx + 0.85, PISO + CEL_CHEIA + 0.12, PISO + CEL_CHEIA + 1.28, CZ - hz, CZ + hz + 1.2)
    t -= bloco(9.5, 16.5, PISO, PISO + 12, CZ - 13, CZ - 5)               # o termistor passa e encosta na célula
    return t - cy(0, CZ + hz - 3, 3.0, PISO, PISO + 12)                    # para puxar com o dedo


def botao():
    y = BOTAO[1]; z0 = ZB - BOTAO_ALT - 0.35
    b = cz(BX, y, BR, -42.0, z0 - 3.2)
    b = chamfer(b.faces().sort_by(Axis.Z)[0].edges(), 0.6)
    return b + bloco(-3.6, 2.2, y - 4.0, y + 4.0, z0 - 3.4, z0)


def parafuso_z(x, y):                    # M2,5 x 8, da frente para as colunas
    return cz(x, y, 2.25, ZF, ZF + 1.7) + cz(x, y, 1.04, ZF - 7.3, ZF + 0.01)
def parafuso_y(x, z):                    # M3 x 8, por baixo
    y = FUNDO - PE + 3.2
    return cy(x, z, 2.75, y - 3.0, y) + cy(x, z, 1.45, y - 0.01, y + 8)
def latao(x, z): return cy(x, z, 2.0, PISO + 0.25, PISO + 4.25) - cy(x, z, 1.46, PISO, PISO + 5)


# ---- placa e componentes, com as medidas máximas dos datasheets ----
CSV = RAIZ.parent / 'Hardware/Fabrication/SnowGlobe_PickPlace.csv'
TAM = {'C_0603': (1.6, .8, .9), 'C_0805': (2.0, 1.25, 1.35), 'C_1206': (3.2, 1.6, 1.8), 'R_0603': (1.6, .8, .5), 'LED_0603': (1.6, .8, .7), 'L_0402': (1.1, .6, .6),
       'D_SMA': (5.6, 2.9, 2.62), 'SOT-23': (2.6, 3.0, 1.15), 'SOT-323': (2.4, 2.2, 1.1), 'VQFN': (3.1, 3.1, 1.0), 'LGA': (2.1, 2.1, 1.0), 'TQFP-48': (9.2, 9.2, 1.2),
       'LQFP-32': (9.2, 9.2, 1.6), 'SOIC-8': (6.2, 5.0, 1.75)}


def placa():
    p = cz(0, 0, PR, ZB, ZF)
    for x, y in FUROS: p -= cz(x, y, 1.35, ZB - 1, ZF + 1)
    return p


def pecas():
    """nome -> (sólido, tipo). Conectores à mão; as demais saem do pick and place."""
    o = {}; t = lambda h: (ZB - h, ZB)
    def b(x0, x1, y0, y1, h): return bloco(x0, x1, y0, y1, *t(h))
    x, y = USB; o['J1'] = (b(x - 4.47, x + 4.47, y - 1.58, y + 1.58, USB_ALT) - bloco(x - 4.1, x + 4.1, y - 1.2, y + 1.2, ZB - 8, ZB - 1.5), 'metal')
    o['J1l'] = (b(x - 3.3, x + 3.3, y - .35, y + .35, 6.6), 'preto')
    x, y = BOTAO; o['SW1'] = (b(x - 1.7, x + 1.7, y - 2.6, y + 2.6, 2.2), 'metal'); o['SW1b'] = (cz(x, y, 0.9, ZB - BOTAO_ALT, ZB - 2.2), 'preto')
    x, y = -8.0, -19.0; o['J2'] = (b(x - 3.95, x + 3.95, y - 4.5, y + 3.1, 5.5) - b(x - 3, x + 3, y - 5, y - 1, 4.6) , 'branco')
    x, y = -14.7, -18.69; o['J4'] = (b(x - 2.0, x + 2.0, y - 2.575, y + 1.675, 2.95), 'branco')
    x, y = -18.0, 10.25; o['J3'] = (b(x - 3.2, x + 3.2, y - 1.7, y + 1.7, 2.92), 'preto')
    o['J3p'] = (Part() + [bloco(x + 1.27 * i - .2, x + 1.27 * i + .2, y + s - .2, y + s + .2, ZB - 5.97, ZB - 2.92) for i in range(-2, 3) for s in (-.635, .635)], 'ouro')
    # termistor: sai da placa, dobra e desce até a célula
    x, y = NTC; yc = PISO + CEL[1]
    o['RT1'] = (Pos(13.0, yc + 1.5, CZ - 9) * Sphere(1.45), 'preto')
    fio = Part()
    for dy, dx in ((-1.27, 0.0), (1.27, 0.9)):
        P = [(x, y + dy, ZB), (x, y + dy, ZB - 3 - (dy > 0) * 1.0), (x - .2 - dx, -28.0, ZB - 5), (13.4 - dx, yc + 2.5, CZ - 9)]
        for q, r in zip(P, P[1:]): fio += sweep(Plane(origin=q, z_dir=Vector(*r) - Vector(*q)) * Circle(0.28), Line(q, r))
    o['RT1f'] = (fio, 'metal')
    for r in csv.DictReader(open(CSV, encoding='utf-8', newline='')):
        d, f = r['Designator'], r['Footprint']
        if d in o or d.startswith(('TP', 'MH', 'LG')): continue
        k = next((k for k in sorted(TAM, key=len, reverse=True) if f.startswith(k)), None)
        assert k, (d, f)
        a, l, h = TAM[k]
        if float(r['Rotation']) % 180 == 90: a, l = l, a
        x, y = float(r['Center-X(mm)']) - 29, float(r['Center-Y(mm)']) - 29
        z = (ZF, ZF + h) if r['Layer'] == 'TopLayer' else (ZB - h, ZB)
        o[d] = (bloco(x - a / 2, x + a / 2, y - l / 2, y + l / 2, *z), 'led' if d.startswith('LD') else {'C': 'bege', 'R': 'preto', 'F': 'cinza'}.get(d[0], 'preto'))
    return o


def celula():
    return bloco(-CEL[0] / 2, CEL[0] / 2, PISO, PISO + CEL[1], CZ - CEL[2] / 2, CZ + CEL[2] / 2)


def falante():
    return bloco(-10, 10, PISO, PISO + FAL[1], FZ - 6.5, FZ + 6.5)


def plugue():
    """Plugue USB-C com o maior corpo permitido (12,35 x 6,5 mm), encostado no conector."""
    x, y = USB; z = ZB - USB_ALT
    return bloco(x - 6.17, x + 6.17, y - 3.25, y + 3.25, z - 26, z - 0.3)


def todas():
    a, b = insertos()
    return {'corpo': corpo(), 'cupula': cupula(), 'chassi': chassi(), 'tampa_bateria': tampa_celula(), 'botao': botao(), 'cavalo': a, 'raio': b}


# posição de impressão: y para cima vira z para cima; corpo de boca para baixo; emblemas deitados
PE_ = Rot(90, 0, 0)
VIRAR = {'corpo': PE_, 'cupula': PE_, 'chassi': PE_, 'tampa_bateria': PE_, 'botao': Rot(180, 0, 0)}

if __name__ == '__main__':
    os.chdir(RAIZ)                      # o exportador de STL não aceita acento no caminho
    for n, s in todas().items():
        assert s.is_valid and len(s.solids()) == 1, (n, s.is_valid, [round(q.volume, 1) for q in s.solids()])
        export_step(s, str(RAIZ / f'{n}.step'))
        q = VIRAR.get(n, Rot(0, 0, 0)) * s
        v = [tuple(p) for p in q.tessellate(0.02, 0.15)[0]]; lo = [min(p[i] for p in v) for i in range(3)]; hi = [max(p[i] for p in v) for i in range(3)]
        q = Pos(-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]) * q
        assert export_stl(q, f'{n}.stl', tolerance=0.02, angular_tolerance=0.15)
        print(f'{n:14s} {hi[0] - lo[0]:6.1f} x {hi[1] - lo[1]:5.1f} x {hi[2] - lo[2]:5.1f} mm  {s.volume / 1000:6.2f} cm3')
