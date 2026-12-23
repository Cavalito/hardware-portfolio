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


cav, raio = insertos(); corpo, tampas, eixo = motor(); norte, sul = ima()
por('motor', 'motor', [corpo]); por('motor', 'zinco', [tampas]); por('eixo', 'aco', [eixo])
por('ima', 'cinza', [porta_ima()]); por('ima', 'norte', [norte]); por('ima', 'sul', [sul])
por('adaptador', 'peca', [adaptador()]); por('adaptador', 'ouro', insertos_latao()); por('pmotor', 'aco', parafusos_motor())
por('base', 'caixa', [base()]); por('tampa', 'caixa', [tampa()])
por('cavalo', 'cavalo', [cav]); por('raio', 'raio', [raio]); por('placa', 'pcb', [placa()])
G = defaultdict(list)
for k, (s, tipo) in pecas().items(): G[tipo].append(s)
for m, L in G.items(): por('placa', m, L)
por('tampa', 'luzv', [guia_chata(x) for x in LEDX[:2]]); por('tampa', 'cinza', [guia_chata(LEDX[2])])
por('parafuso', 'aco', parafusos_caixa())


def fio(p, lado, comp=34):
    x, y = p; r = {'cima': Rot(-90, 0, 0), 'esq': Rot(0, -90, 0), 'dir': Rot(0, 90, 0)}[lado]
    dx, dy = {'cima': (0, 1), 'esq': (-1, 0), 'dir': (1, 0)}[lado]
    return Pos(x + dx, y + dy, 3.1) * r * extrude(Circle(1.3), comp)


for n, cores in (('J1', ['pretofio', 'vermelho']), ('J3', ['branco', 'branco']), ('J4', ['pretofio', 'verdefio', 'amarelofio'])):
    for p, c in zip(polos(n), cores): por('f' + BORNES[n][3], c, [fio(p, BORNES[n][3])])
for p, c in zip(polos('J2'), ('amarelofio', 'verdefio', 'azulfio')):      # fases: saem do borne e descem até o motor
    x, y = p; z = ZM - 14
    por('fdir', c, [sweep(Plane(origin=(x + 1, y, 3.1), z_dir=(1, 0, 0)) * Circle(1.3),
                          path=Spline((x + 1, y, 3.1), (x + 14, y, 1.5), (x + 13, y, z + 8), (EIXO[0] + MOTOR_D / 2 - 2, 32 + (y - 31.5) * .6, z), tangents=((1, 0, 0), (-1, 0, 0))))])
# resistor de freio externo, em corpo de alumínio
rx, ry = -48, 51.5
cr = bloco(rx - 8, rx + 8, ry - 14, ry + 14, -8, 6)
for k in range(6): cr -= bloco(rx - 9, rx + 9, ry - 12.5 + 4.4 * k, ry - 10.5 + 4.4 * k, 1.5, 7)
cr += bloco(rx - 14, rx + 14, ry - 14, ry + 14, -8, -5.6)
for a in (-1, 1):
    for b in (-1, 1): cr -= cil(rx + 11 * a, ry + 11 * b, 1.7, -9, 0)
por('resistor', 'ouro', [cr]); por('resistor', 'metal', [bloco(rx - 1.5, rx + 1.5, ry + s * 17.5 - 4, ry + s * 17.5 + 4, -1.6, -0.6) for s in (-1, 1)])

img = Image.open(RAIZ.parent / 'Docs/img/pcb-top.png').convert('RGB')
assert img.size == (1804, 1452)
buf = io.BytesIO(); img.crop((22, 22, 1782, 1430)).save(buf, 'JPEG', quality=86)
dados = {'partes': saida, 'pcb': b64(buf.getvalue()), 'k': {'zb': ZM - MOTOR_L - 21, 'eixo': EIXO}}
h = (AQUI / 'montagem_pagina.html').read_text(encoding='utf-8').replace('/*DADOS*/null', json.dumps(dados, separators=(',', ':')), 1)
(RAIZ / 'montagem.html').write_text(h, encoding='utf-8', newline='\n')
print('triangulos', sum(s['n'] for s in saida) // 3, '| KB', len(h) // 1024)
