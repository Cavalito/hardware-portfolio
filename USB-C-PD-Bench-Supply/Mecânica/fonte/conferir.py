"""Confere colisões e folgas entre a caixa e a placa montada, e a malha dos STL."""
import trimesh
from caixa import *

cav, raio = insertos()
cx = {'base': base(), 'tampa': tampa(), 'botao': botao(), 'cavalo': cav, 'raio': raio} | {f'guia_{i}': guia(*p) for i, p in enumerate(LEDS)}
pc = {k: v[0] for k, v in pecas().items()} | {'placa': placa()}
vol = lambda a, b: (lambda r: 0 if r is None else sum(s.volume for s in (r.solids() if hasattr(r, 'solids') else r)))(a & b)
ruim = 0
def par(n, a, m, b, minimo):
    global ruim
    d = a.distance_to(b); v = vol(a, b) if d < 1e-6 else 0
    if v > 0.001: ruim += 1; print(f'COLISAO {n} x {m}: {v:.2f} mm3')
    elif d < minimo: print(f'folga {n} x {m}: {d:.2f} mm')
for n, a in cx.items():
    for m, b in pc.items(): par(n, a, m, b, 0.5)
L = list(cx)
for i, n in enumerate(L):
    for m in L[i + 1:]: par(n, cx[n], m, cx[m], 0.2)
for dz in (-0.5,):
    par('botao apertado', Pos(0, 0, dz) * cx['botao'], 'tampa', cx['tampa'], 0.2)
for n in ('base', 'tampa', 'botao', 'cavalo', 'raio', 'guia_de_luz'):
    t = trimesh.load(RAIZ / f'{n}.stl'); print(n, 'malha fechada' if t.is_watertight else 'MALHA ABERTA', len(t.faces)); ruim += not t.is_watertight
print('pecas conferidas:', len(pc), '| problemas:', ruim)
