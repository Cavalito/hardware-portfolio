"""Gera ../montagem.html: montagem 3D interativa, com tudo embutido. Uso: python montagem.py"""
import base64, io, json, math
from collections import defaultdict
import numpy as np
from PIL import Image
from caixa import *

AQUI = pathlib.Path(__file__).resolve().parent
b64 = lambda b: base64.b64encode(b).decode()


def malha(solido, tol=0.05, ang=0.3):
    v, f = solido.tessellate(tol, ang)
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
def por(grupo, mat, solidos, tol=0.05, ang=0.3):
    pn = [malha(PE_ * s, tol, ang) for s in solidos]          # na página, z é para cima
    P = np.concatenate([p for p, _ in pn]); N = np.concatenate([n for _, n in pn])
    saida.append({'g': grupo, 'm': mat, 'n': len(P), 'p': b64(P.tobytes()), 'v': b64(N.tobytes())})


cav, raio = insertos()
por('chassi', 'chassi', [chassi()]); por('tampabat', 'cinza', [tampa_celula()])
por('corpo', 'caixa', [corpo()], 0.04, 0.12); por('corpo', 'chassi', [botao()]); por('inserto', 'ouro', [latao(*p) for p in FIX])
por('cavalo', 'cavalo', [cav]); por('raio', 'raio', [raio]); por('placa', 'pcb', [placa()])
G = defaultdict(list); leds = []
for k, (s, tipo) in pecas().items(): (leds if tipo == 'led' else G[tipo]).append(s)
leds.sort(key=lambda s: s.bounding_box().center().Y)     # a neve assentada: as 48 células mais baixas
G['neve'], G['led'] = leds[:48], leds[48:]
for m, L in G.items(): por('placa', m, L)
por('celula', 'celula', [celula()]); por('falante', 'preto', [falante()])
por('m25', 'aco', [parafuso_z(*p) for p in FUROS]); por('m3', 'aco', [parafuso_y(*p) for p in FIX])
por('cupula', 'cupula', [cupula()], 0.03, 0.09)
x, y = USB; z = ZB - USB_ALT
por('cabo', 'cabo', [bloco(x - 5.6, x + 5.6, y - 2.9, y + 2.9, z - 24, z - 0.3), cz(x, y, 1.9, z - 70, z - 24)])

img = Image.new('RGB', (2048, 1024))
for k, n in enumerate(('pcb_top', 'pcb_bottom')):
    i = Image.open(RAIZ.parent / f'Docs/img/{n.replace("_", "-")}.png').convert('RGB'); f = i.width / 60
    img.paste(i.crop((round(f), round(f), round(59 * f), round(59 * f))).resize((1024, 1024), Image.LANCZOS), (1024 * k, 0))
buf = io.BytesIO(); img.save(buf, 'JPEG', quality=84)
dados = {'partes': saida, 'pcb': b64(buf.getvalue()), 'k': {'zb': FUNDO - PE}}
h = (AQUI / 'montagem_pagina.html').read_text(encoding='utf-8').replace('/*DADOS*/null', json.dumps(dados, separators=(',', ':')), 1)
(RAIZ / 'montagem.html').write_text(h, encoding='utf-8', newline='\n')
print('triangulos', sum(s['n'] for s in saida) // 3, '| KB', len(h) // 1024)
