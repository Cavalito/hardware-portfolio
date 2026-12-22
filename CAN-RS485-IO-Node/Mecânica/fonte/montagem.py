"""Gera ../montagem.html: montagem 3D interativa, com tudo embutido. Uso: python montagem.py"""
import base64, io, json, math
from collections import defaultdict
import numpy as np
from PIL import Image
from caixa import *

AQUI = pathlib.Path(__file__).resolve().parent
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


cav, raio = insertos()
por('base', 'caixa', [base()]); por('tampa', 'caixa', [tampa()]); por('tampinha', 'tampinha', [tampinha()])
por('cavalo', 'cavalo', [cav]); por('raio', 'raio', [raio]); por('placa', 'pcb', [placa()])
G = defaultdict(list)
for k, (s, tipo) in pecas().items(): G[tipo].append(s)
for m, L in G.items(): por('placa', m, L)
por('tampa', 'luzv', [guia(*p) for p in LEDS] + [guia_chata(BARRAS[2])]); por('tampa', 'cinza', [guia_chata(BARRAS[1])]); por('tampa', 'luza', [guia_chata(BARRAS[0])])
por('tampa', 'ouro', [cil(x, y, 2.0, 0.3, 4.3) - cil(x, y, 1.4, 0, 5) for x, y in FUROS])
def m3(x, y, z, comp): return cil(x, y, 2.75, z, z + 3) + cil(x, y, 1.45, z + 3, z + 3 + comp) - Pos(x, y, z) * extrude(RegularPolygon(1.45, 6), 1.6)
por('parafuso', 'aco', [m3(x, y, Z0 + 0.2, 10) for x, y in FUROS]); por('psup', 'aco', [m3(x, y, ZR + 0.3, 8) for x, y in FIX])
por('suporte', 'botao', [suporte()]); por('suporte', 'aco', [porca()])
por('mordente', 'cinza', [mordente()]); por('mordente', 'aco', [parafuso_mordente()]); por('trilho', 'zinco', [trilho()])
def fio(p, lado, comp=34):
    x, y = p; r = {'cima': Rot(-90, 0, 0), 'baixo': Rot(90, 0, 0), 'dir': Rot(0, 90, 0)}[lado]
    dx, dy = {'cima': (0, 1), 'baixo': (0, -1), 'dir': (1, 0)}[lado]
    return Pos(x + dx, y + dy, 3.1) * r * extrude(Circle(1.2), comp)
for n, cores in (('J1', ['verdefio', 'pretofio', 'vermelho']), ('J7', ['azulfio'] * 4 + ['vermelho', None]), ('J6', ['amarelofio'] * 4 + ['pretofio', None]),
                 ('J4', ['amarelofio', 'verdefio', 'pretofio', None]), ('J5', ['azulfio', 'amarelofio', 'pretofio', None])):
    for p, c in zip(polos(n), cores):
        if c: por('f' + BORNES[n][3], c, [fio(p, BORNES[n][3])])

img = Image.open(RAIZ.parent / 'Docs/img/pcb-top.png').convert('RGB')
assert img.size == (1880, 1380)
buf = io.BytesIO(); img.crop((40, 40, 1840, 1340)).save(buf, 'JPEG', quality=86)
dados = {'partes': saida, 'pcb': b64(buf.getvalue())}
h = (AQUI / 'montagem_pagina.html').read_text(encoding='utf-8').replace('/*DADOS*/null', json.dumps(dados, separators=(',', ':')), 1)
(RAIZ / 'montagem.html').write_text(h, encoding='utf-8', newline='\n')
print('triangulos', sum(s['n'] for s in saida) // 3, '| KB', len(h) // 1024, img.size)
