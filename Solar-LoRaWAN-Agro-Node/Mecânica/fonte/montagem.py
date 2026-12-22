"""Gera ../montagem.html: montagem 3D interativa, com tudo embutido. Uso: python montagem.py"""
import base64, io, json, math
from collections import defaultdict
import numpy as np
from PIL import Image
from caixa import *

b64 = lambda b: base64.b64encode(b).decode()


def malha(solido, tol=0.05):
    v, f = solido.tessellate(tol, 0.3)
    v = np.array([tuple(p) for p in v]); f = np.array(f)
    n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    a = np.linalg.norm(n, axis=1); ok = a > 1e-9; f, n = f[ok], n[ok]; u = n / a[ok][:, None]
    viz = defaultdict(list); ch = np.round(v * 1000).astype(int)
    for i, t in enumerate(f):
        for k in t: viz[tuple(ch[k])].append(i)
    P, N = [], []
    for i, t in enumerate(f):
        for k in t:
            w = np.array(viz[tuple(ch[k])]); w = w[u[w] @ u[i] > 0.82]; s = n[w].sum(0)
            P.append(v[k]); N.append(s / (np.linalg.norm(s) + 1e-12))
    return np.round(np.array(P) * 100).astype('<i2'), np.round(np.array(N) * 127).astype('i1')


saida = []
def por(grupo, mat, solidos, tol=0.05):
    pn = [malha(s, tol) for s in solidos]
    P = np.concatenate([p for p, _ in pn]); N = np.concatenate([n for _, n in pn])
    saida.append({'g': grupo, 'm': mat, 'n': len(P), 'p': b64(P.tobytes()), 'v': b64(N.tobytes())})


cav, raio = insertos(); sup, cel, fita = bateria(); met, haste = antena()
por('base', 'caixa', [base()]); por('tampa', 'caixa', [tampa()]); por('cavalo', 'cavalo', [cav]); por('raio', 'raio', [raio]); por('placa', 'pcb', [placa()])
G = defaultdict(list)
for k, (s, tipo) in pecas().items(): G[tipo].append(s)
for m, L in G.items(): por('placa', m, L)
por('base', 'ouro', [cil(x, y, 1.99, ZR - 4.2, ZR - .1) - cil(x, y, 1.4, ZR - 5, ZR + 1) for x, y in CANTOS] + [cil(x, y, 1.99, -PT - 4.1, -PT - .05) - cil(x, y, 1.4, -7, 0) for x, y in FUROS])
por('alavanca', 'amarelofio', [alavanca(n) for n in TECLAS]); por('alavanca', 'preto', pinos()); por('membrana', 'branco', [membrana()]); por('vedacao', 'vedacao', [vedacao()])
def m3(x, y, z, comp): return cil(x, y, 2.75, z, z + 3) - Pos(x, y, z + 1.4) * extrude(RegularPolygon(1.45, 6), 2) + cil(x, y, 1.45, z - comp, z)
por('ppla', 'aco', [m3(x, y, 0.02, 6) for x, y in FUROS]); por('ptam', 'aco', [m3(x, y, ZT, 10) for x, y in CANTOS])
por('bateria', 'preto', [sup]); por('bateria', 'azul', [cel]); por('bateria', 'branco', [fita])
g = [prensa(x) for x, _ in PRENSA]; por('prensa', 'pretofio', [a for a, _ in g]); por('porca', 'cinza', [b for _, b in g])
por('antena', 'ouro', [met]); por('antena', 'preto', [haste])
def tubo(pts, r):
    c = Spline(*pts) if len(pts) > 2 else Line(*pts); return sweep(Plane(origin=c @ 0, z_dir=c % 0) * Circle(r), path=c)
por('coaxial', 'cinza', [tubo([(44.7, 29, 1.9), (43.2, 30.5, 7), (41.2, 38, 9), (42.5, 48, 7.5), (44, 51.9, 7)], 0.6)], 0.15)
for dx, m in ((-1, 'vermelho'), (1, 'pretofio')): por('bateria', m, [tubo([(-42 + 5 * dx, -21.3, 2), (-28.5, -12 + dx, 3), (-15, 10 + dx, 3.5), (0.5, 18.8 + dx, 2.4)], 0.65)], 0.15)
CABO = {'SOL': (['vermelho', 'pretofio'], 'J3'), 'CHUVA': (['branco', 'branco'], 'J7'), 'SOLO': (['vermelho', 'amarelofio', 'pretofio'], 'J6'), 'SONDA': (['vermelho', 'azulfio', 'amarelofio', 'pretofio'], 'J5')}
for gx, t in PRENSA:
    cores, n = CABO[t]; x, k = BORNES[n]; por('cabos', 'cinza', [tubo([(gx, Y0 + 5.5, ZG), (gx, Y0 - 55, ZG)], 2.5)], 0.15)
    for i, c in enumerate(cores): q = x + 3.5 * (i - (k - 1) / 2); d = (i - (k - 1) / 2) * 1.1; por('cabos', c, [tubo([(gx + d, Y0 + 5, ZG), (gx + d + (q - gx - d) * .5, Y0 + 14, ZG + 1.4), (q, -5, 2.6), (q, 2.6, 2.5)], 0.6)], 0.15)

img = Image.open(RAIZ.parent / 'Docs/img/pcb-top.png').convert('RGB')
assert img.size[0] >= 1836 and img.size[1] >= 1764
buf = io.BytesIO(); img.crop((36, 36, 1836, 1764)).save(buf, 'JPEG', quality=86)
dados = {'partes': saida, 'pcb': b64(buf.getvalue())}
h = (AQUI / 'montagem_pagina.html').read_text(encoding='utf-8').replace('/*DADOS*/null', json.dumps(dados, separators=(',', ':')), 1)
(RAIZ / 'montagem.html').write_text(h, encoding='utf-8', newline='\n')
print('triangulos', sum(s['n'] for s in saida) // 3, '| KB', len(h) // 1024)
