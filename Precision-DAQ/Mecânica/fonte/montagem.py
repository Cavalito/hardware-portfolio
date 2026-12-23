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
por('inserto', 'ouro', insertos_latao())
por('base', 'caixa', [base()]); por('tampa', 'caixa', [tampa()])
por('cavalo', 'cavalo', [cav]); por('raio', 'raio', [raio]); por('placa', 'pcb', [placa()])
G = defaultdict(list)
for k, (s, tipo) in pecas().items(): G[tipo].append(s)
for m, L in G.items(): por('placa', m, L)
por('tampa', 'luzv', [guia_chata(LEDX[0])]); por('tampa', 'luza', [guia_chata(LEDX[1])]); por('tampa', 'cinza', [guia_chata(LEDX[2])])
por('parafuso', 'aco', parafusos())


def fio(p, lado, comp=34):
    x, y = p; r = {'cima': Rot(-90, 0, 0), 'esq': Rot(0, -90, 0), 'dir': Rot(0, 90, 0)}[lado]
    dx, dy = {'cima': (0, 1), 'esq': (-1, 0), 'dir': (1, 0)}[lado]
    return Pos(x + dx, y + dy, 3.1) * r * extrude(Circle(1.3), comp)


for n, cores in (('J4', ['vermelho', 'vermelho', 'branco', 'branco']), ('J5', ['amarelofio', 'vermelho']), ('J6', ['vermelho', 'pretofio']), ('J7', ['vermelho', 'pretofio']),
                 ('J1', ['vermelho', 'pretofio']), ('J2', ['amarelofio', 'verdefio', 'pretofio'])):
    for p, c in zip(polos(n)[::-1] if n in ('J4', 'J5', 'J6', 'J7') else polos(n), cores): por('f' + BORNES[n][3], c, [fio(p, BORNES[n][3])])

img = Image.open(RAIZ.parent / 'Docs/img/pcb-top.png').convert('RGB')
assert img.size == (1848, 1177)
buf = io.BytesIO(); img.crop((22, 22, 1826, 1155)).save(buf, 'JPEG', quality=86)
dados = {'partes': saida, 'pcb': b64(buf.getvalue()), 'k': {'zb': Z0}}
h = (AQUI / 'montagem_pagina.html').read_text(encoding='utf-8').replace('/*DADOS*/null', json.dumps(dados, separators=(',', ':')), 1)
(RAIZ / 'montagem.html').write_text(h, encoding='utf-8', newline='\n')
print('triangulos', sum(s['n'] for s in saida) // 3, '| KB', len(h) // 1024)
