"""Caixa da fonte USB-C PD (PCB REV B, 70 x 50 mm). Gera STEP e STL.

Origem no canto inferior esquerdo da placa, z = 0 na face superior. Unidade: mm.
Uso: python caixa.py
"""
import csv, os, pathlib
from build123d import *
from emblema import emblema

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PW, PH, PT = 70.0, 50.0, 1.6            # placa
FOLGA, PAREDE = 0.5, 2.4                # folga em volta da placa, parede
PISO, APOIO, TETO = 2.4, 4.5, 2.2       # fundo, altura dos apoios, tampa
ALT = 14.8                              # altura livre sobre a placa (borne: 14,0 +/- 0,4)
SPLIT = 1.6                             # altura da junção base/tampa
LAB, LABF = 2.0, 0.15                   # encaixe da junção e sua folga
FUROS = [(3.5, 3.5), (66.5, 3.5), (3.5, 46.5), (66.5, 46.5)]
USB_Y, USB_Z = 12.5, 1.63
BORNE_X, BORNE_Y = 64.4, (9.96, 15.04)
ENC = (62.3, 35.1)
TELA = (21.0, 36.6, 26.0, 16.0)         # centro e tamanho da janela: conferir com o módulo OLED em mãos
LEDS = [(57.0, 48.4), (60.5, 48.4), (58.8, 4.1)]
EMB = (35.0, 13.0)
EMB_FUNDO, EMB_ALT, EMB_FOLGA = 1.0, 1.4, 0.12

Z0 = -PT - APOIO - PISO                 # face de baixo da caixa
ZP = -PT - APOIO                        # piso
ZT = ALT + TETO                         # face de cima da tampa
CX, CY = PW / 2, PH / 2


def bloco(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)


def cil(x, y, r, z0, z1):
    return Pos(x, y, (z0 + z1) / 2) * Cylinder(r, z1 - z0)


def prisma(afast, raio, z0, z1):
    return Pos(CX, CY, z0) * extrude(RectangleRounded(PW + 2 * afast, PH + 2 * afast, raio), z1 - z0)


def poligono(p, z0, z1):
    f = make_face(Polyline(*[(x, y) for x, y in p.exterior.coords]))
    for i in p.interiors:
        f -= make_face(Polyline(*[(x, y) for x, y in i.coords]))
    s = extrude(Pos(EMB[0], EMB[1], z0) * f, z1 - z0)
    return s if s.bounding_box().max.Z > z0 + 0.01 else extrude(Pos(EMB[0], EMB[1], z0) * f, z0 - z1)


def texto(t, x, y, tam, z, fundo):
    return Pos(x, y, z - fundo) * extrude(Text(t, tam, font='Arial', font_style=FontStyle.BOLD), fundo + 1)


EXT, INT = FOLGA + PAREDE, FOLGA
MEIO = FOLGA + 1.1


def base():
    c = prisma(EXT, 4.5, Z0, SPLIT)
    c = chamfer(c.faces().sort_by(Axis.Z)[0].edges(), 1.0)
    c -= prisma(INT, 2.1, ZP, SPLIT + 1)
    c -= prisma(MEIO + LABF, 3.2, SPLIT - LAB - LABF, SPLIT + 1)
    miolo = prisma(INT, 2.1, ZP - 0.5, -PT)
    for x, y in FUROS:
        c += (cil(x, y, 4.3, ZP - 0.5, -4.2) + cil(x, y, 3.1, -4.3, -PT)) & miolo
        c -= cil(x, y, 1.7, Z0 - 1, 0) + cil(x, y, 3.1, Z0 - 1, Z0 + 3.2)
    c -= aberturas()
    for k in range(7):                   # ventilação do fundo, sob a parte de potência
        c -= bloco(23 + 4 * k - 0.8, 23 + 4 * k + 0.8, 8, 24, Z0 - 1, ZP + 1)
    for x, y in ((13, 9), (57, 9), (13, 41), (57, 41)):
        c -= cil(x, y, 4.1, Z0 - 1, Z0 + 0.8)   # pés de borracha de 8 mm
    return c


def aberturas():
    usb = Pos(-1.5, USB_Y, USB_Z) * Rot(0, 90, 0) * extrude(RectangleRounded(6.8, 12.8, 2.4), 4, both=True)
    fios = bloco(69.6, 75, 7.6, 17.4, SPLIT - 0.4, 7.0)
    return usb + fios


def tampa():
    c = prisma(EXT, 4.5, SPLIT, ZT)
    c = fillet(c.faces().sort_by(Axis.Z)[-1].edges(), 1.6)
    c += prisma(MEIO, 3.05, SPLIT - LAB, SPLIT + 1)
    c -= prisma(INT, 2.1, SPLIT - LAB - 1, ALT)
    miolo = prisma(INT + 0.5, 2.6, 0, ALT + 0.5)
    for x, y in FUROS:
        sx, sy = (-1 if x < CX else 1), (-1 if y < CY else 1)
        canto = bloco(min(x, x + 5 * sx), max(x, x + 5 * sx), min(y, y + 5 * sy), max(y, y + 5 * sy), 0, ALT + 0.5)
        c += (cil(x, y, 3.1, 0, ALT + 0.5) + canto) & miolo
        c -= cil(x, y, 2.0, -1, 6.5)     # inserto M3 de 4 mm
    for x, y in LEDS:
        c += cil(x, y, 2.2, 1.5, ALT + 0.5) & miolo
        c -= cil(x, y, 1.2, 0, ZT + 1)
    c -= aberturas()
    for y in BORNE_Y:
        c -= cil(BORNE_X, y, 2.2, ALT - 1, ZT + 1)
    c -= cil(*ENC, 5.5, ALT - 1, ZT + 1)
    x, y, w, h = TELA
    c -= bloco(x - w / 2, x + w / 2, y - h / 2, y + h / 2, ALT - 1, ZT + 1)
    c -= loft([Pos(x, y, ZT - 1.4) * Rectangle(w, h), Pos(x, y, ZT + 0.01) * Rectangle(w + 2.8, h + 2.8)])
    for k in range(8):                   # ventilação lateral
        for yy in (-6, PH - 1 + 0.6):
            c -= bloco(14 + 5 * k - 0.8, 14 + 5 * k + 0.8, yy, yy + 6, 6, 12.5)
    for g in emblema():
        c -= poligono(g.buffer(EMB_FOLGA, join_style=2), ZT - EMB_FUNDO, ZT + 1)
    c -= texto('+', 60.2, BORNE_Y[1], 5, ZT, 0.5) + texto('–', 60.2, BORNE_Y[0], 5, ZT, 0.5)
    c -= texto('USB-C', 8.0, USB_Y, 3.6, ZT, 0.5)
    return c


def botao():
    z0, z1 = ZT + 0.9, ZT + 10.4
    c = Pos(*ENC, z0) * extrude(Circle(8), z1 - z0)
    c = chamfer(c.edges().group_by(Axis.Z)[-1], 1.0)
    for a in range(0, 360, 20):
        if a != 100:
            c -= Pos(*ENC, 0) * Rot(0, 0, a - 10) * cil(8.7, 0, 1.2, z0 - 1, z1 + 1)
    c += cil(*ENC, 5.0, 12.7, z0 + 0.5)
    c -= cil(*ENC, 3.1, 12, 14.9)
    c -= cil(*ENC, 3.1, 12, 21.9) - bloco(ENC[0] - 4, ENC[0] + 4, ENC[1] - 4, ENC[1] - 1.6, 14.9, 23)
    c -= bloco(ENC[0] - 0.6, ENC[0] + 0.6, ENC[1] + 2.5, ENC[1] + 9, z1 - 0.8, z1 + 1)
    return c


def insertos():
    cav, raio = emblema()
    return poligono(cav, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT), poligono(raio, ZT - EMB_FUNDO, ZT - EMB_FUNDO + EMB_ALT)


def guia(x, y):
    return cil(x, y, 1.05, 1.5, ZT + 0.3)


# ---- placa e componentes, com as medidas dos datasheets ----
CSV = RAIZ.parent / 'Hardware/Fabrication/USB_PD_Bench_V2_PickPlace.csv'
STEP3D = RAIZ.parent / 'Hardware/Lib/3D'


def placa():
    p = Pos(CX, CY, -PT) * extrude(RectangleRounded(PW, PH, 1.5), PT)
    for x, y in FUROS: p -= cil(x, y, 1.6, -PT - 1, 1)
    return p


def pecas():
    """nome -> (sólido, tipo). Peças altas à mão; as demais saem do pick and place."""
    o = {}
    o['J1'] = (Pos(-0.49, USB_Y, USB_Z) * Rot(0, 90, 0) * extrude(RectangleRounded(3.26, 8.94, 1.6), 7.35), 'metal')
    if o['J1'][0].bounding_box().min.X < -1: raise SystemExit('J1 invertido')
    o['J1i'] = (Pos(-0.5, USB_Y, USB_Z) * Rot(0, 90, 0) * extrude(RectangleRounded(2.56, 8.34, 1.25), 0.05), 'preto')
    b = bloco(59.1, 69.35, 7.42, 17.58, 0, 14)
    fuste = bloco(67.6, 70, 7, 18, 8.2, 15) + bloco(58, 60.3, 7, 18, 10, 15)
    furos = Part() + [bloco(66, 70, y - 1.6, y + 1.6, 2.3, 5.9) for y in BORNE_Y] + [cil(BORNE_X, y, 2.1, 12.6, 15) for y in BORNE_Y]
    o['J4'] = (b - fuste - furos, 'azul')
    o['J4p'] = (Part() + [cil(BORNE_X, y, 1.95, 9, 13) - bloco(60, 68, y - 0.35, y + 0.35, 12.3, 14) for y in BORNE_Y], 'metal')
    ex, ey = ENC
    o['SW3'] = (bloco(ex - 6.25, ex + 6.25, ey - 6.7, ey + 6.7, 0, 6.5), 'metal')
    o['SW3e'] = (cil(ex, ey, 3.5, 6.5, 11.5) + cil(ex, ey, 3.0, 11.5, 21.5) - bloco(ex - 4, ex + 4, ey - 4, ey - 1.5, 14.5, 22), 'metal')
    o['J5'] = (bloco(21 - 5.08, 21 + 5.08, 46.23, 48.77, 0, 8.5), 'preto')
    o['OLEDh'] = (bloco(21 - 5.08, 21 + 5.08, 46.23, 48.77, 8.5, 11.0), 'preto')
    m = bloco(21 - 13.65, 21 + 13.65, 21.7, 49.0, 11.0, 12.2)
    for x in (-11.8, 11.8):
        for y in (23.6, 47.1): m -= cil(21 + x, y, 1.1, 10, 13)
    o['OLED'] = (m, 'azulpcb')
    o['OLEDv'] = (bloco(21 - 13.35, 21 + 13.35, 25.6, 44.86, 12.2, 13.7), 'vidro')
    o['J2'] = (bloco(36.2, 43.0, 30.61, 35.39, 0, 2.5) + [cil(39.6 + 1.27 * i, 33 + s, 0.2, 2, 5.8) for i in range(-2, 3) for s in (-.635, .635)], 'preto')
    o['J3'] = (bloco(49.14 - 3.81, 49.14 + 3.81, 32.93, 35.47, 0, 2.5), 'preto')
    o['J3p'] = (Part() + [bloco(49.14 + d - .32, 49.14 + d + .32, 33.88, 34.52, 2.5, 8.5) for d in (-2.54, 0, 2.54)], 'ouro')
    for n, x in (('SW1', 40.4), ('SW2', 49.3)):
        o[n] = (bloco(x - 3, x + 3, 22.2, 28.2, 0, 3.4), 'cinza'); o[n + 'b'] = (cil(x, 25.2, 1.75, 3.4, 4.3), 'preto')
    dims = {}
    for r in csv.DictReader(l for l in open(CSV, encoding='cp1252') if l.startswith('"')):
        d, f = r['Designator'], r['Footprint']
        if d in o or d[0] in 'HTJ' or d == 'SW3' or d.startswith('LG'): continue
        if f not in dims:
            q = STEP3D / (f.replace('.', '_').replace(' ', '_') + '.step')
            if not q.exists(): print('sem modelo', d, f); continue
            dims[f] = import_step(q).bounding_box().size
        s, rot = dims[f], float(r['Rotation']) % 180
        w, h = (s.Y, s.X) if rot == 90 else (s.X, s.Y)
        x, y = float(r['Center-X(mm)']), float(r['Center-Y(mm)'])
        tipo = {'C': 'bege', 'R': 'preto', 'L': 'cinza', 'F': 'bege'}.get(d[0], 'preto')
        if 'LED' in f: tipo = 'ledv' if d == 'D8' else 'led'
        o[d] = (bloco(x - w / 2, x + w / 2, y - h / 2, y + h / 2, 0, s.Z), tipo)
    return o


if __name__ == '__main__':
    cav, raio = insertos()
    os.chdir(RAIZ)                      # o exportador de STL não aceita acento no caminho
    P = {'base': base(), 'tampa': tampa(), 'botao': botao(), 'cavalo': cav, 'raio': raio, 'guia_de_luz': guia(*LEDS[0])}
    for n, s in P.items():
        assert s.is_valid and len(s.solids()) == 1, (n, len(s.solids()))
        export_step(s, str(RAIZ / f'{n}.step'))
        q = Rot(180, 0, 0) * s if n in ('tampa', 'botao') else s   # STL já na posição de impressão
        q = Pos(0, 0, -q.bounding_box().min.Z) * q
        assert export_stl(q, f'{n}.stl', tolerance=0.02, angular_tolerance=0.15)
        b = s.bounding_box().size
        print(f'{n:8s} {b.X:6.1f} x {b.Y:5.1f} x {b.Z:5.1f} mm  {s.volume / 1000:6.2f} cm3')
