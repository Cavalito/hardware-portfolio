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
por('base', 'caixa', [base()]); por('tampa', 'caixa', [tampa()]); por('botao', 'botao', [botao()])
por('cavalo', 'cavalo', [cav]); por('raio', 'raio', [raio]); por('placa', 'pcb', [placa()])
G = defaultdict(list)
for k, (s, tipo) in pecas().items(): G[('oled' if k.startswith('OLED') else 'placa', tipo)].append(s)
for (g, m), L in G.items(): por(g, m, L)
por('tampa', 'luzv', [guia(*LEDS[0]), guia(*LEDS[2])]); por('tampa', 'luzr', [guia(*LEDS[1])])
por('tampa', 'ouro', [cil(x, y, 2.0, 0.3, 4.3) - cil(x, y, 1.4, 0, 5) for x, y in FUROS])
por('parafuso', 'aco', [cil(x, y, 2.75, Z0 + 0.2, Z0 + 3.2) + cil(x, y, 1.45, Z0 + 3.2, Z0 + 13.2)
    - Pos(x, y, Z0 + 0.2) * extrude(RegularPolygon(1.45, 6), 1.6) for x, y in FUROS])
eixo = lambda x, w, h, r, c: Pos(x, USB_Y, USB_Z) * Rot(0, 90, 0) * extrude(RectangleRounded(h, w, r), c)
por('cabo', 'metal', [eixo(-1.2, 8.25, 2.4, 1.15, 6.6)])
por('cabo', 'preto', [eixo(-23.2, 11.6, 6.0, 2.2, 22), Pos(-60, USB_Y, USB_Z) * Rot(0, 90, 0) * extrude(Circle(1.9), 37)])
fio = lambda y: Pos(66.5, y, 3.9) * Rot(0, 90, 0) * extrude(Circle(1.25), 40)
por('fios', 'vermelho', [fio(BORNE_Y[1])]); por('fios', 'pretofio', [fio(BORNE_Y[0])])

img = Image.open(RAIZ.parent / 'Docs/img/pcb-top.png').convert('RGB')
assert img.size[0] > 1440
buf = io.BytesIO(); img.crop((40, 40, 1440, 1040)).resize((1400, 1000), Image.LANCZOS).save(buf, 'JPEG', quality=86)
dados = {'partes': saida, 'pcb': b64(buf.getvalue()), 'oled': b64((AQUI / 'tela_oled.bin').read_bytes())}
h = (AQUI / 'montagem_pagina.html').read_text(encoding='utf-8').replace('/*DADOS*/null', json.dumps(dados, separators=(',', ':')), 1)
(RAIZ / 'montagem.html').write_text(h, encoding='utf-8', newline='\n')
print('triangulos', sum(s['n'] for s in saida) // 3, '| KB', len(h) // 1024, img.size)
