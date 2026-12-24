"""Confere colisões e folgas entre a caixa e a placa montada, e a malha dos STL."""
import trimesh
from caixa import *

def monta():
    a, b = insertos(); sup, cel, fita = bateria(); met, haste = antena()
    cx = {'base': base(), 'tampa': tampa(False), 'cavalo': a, 'raio': b, 'alavanca_boot': alavanca('BOOT'), 'alavanca_reset': alavanca('RESET')}
    cp = {'suporte_bateria': sup, 'celula': cel, 'fita': fita, 'sma': met, 'antena': haste, 'vedacao': vedacao(), 'membrana': membrana()}
    for k, (x, _) in enumerate(PRENSA): cp[f'prensa_{k}'], cp[f'porca_{k}'] = prensa(x)
    for k, p in enumerate(pinos()): cp[f'pino_{k}'] = p
    cp['plugue_qwiic'] = bloco(49.5, 51.5, 19.6, 24.4, .4, 2.6) + bloco(51.5, 52.5, 20, 24, .4, 12)   # plugue e fios dobrados para cima
    for k, (x, y) in enumerate(FUROS): cp[f'parafuso_{k}'] = cil(x, y, 2.75, 0, 3)
    return cx | cp, {k: v[0] for k, v in pecas().items()} | {'placa': placa()}


def caixas(s): b = s.bounding_box(); return (b.min.X, b.min.Y, b.min.Z), (b.max.X, b.max.Y, b.max.Z)
def longe(a, b, d): (p, q), (r, s) = caixas(a), caixas(b); return any(p[i] - s[i] > d or r[i] - q[i] > d for i in range(3))
def vol(a, b):
    r = a & b
    return 0 if r is None else sum(s.volume for s in (r.solids() if hasattr(r, 'solids') else r))
def par(na, a, nb, b, minimo):
    if longe(a, b, minimo): return ''
    (p, q), (r, s) = caixas(a), caixas(b)       # recorta só a região comum: muito mais rápido que o corpo todo
    lo = [max(p[i], r[i]) - 1 for i in range(3)]; hi = [min(q[i], s[i]) + 1 for i in range(3)]
    corte = bloco(lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]); a, b = a & corte, b & corte
    if not a or not b: return ''
    d = a.distance_to(b); v = vol(a, b) if d < 1e-6 else 0
    return f'COLISAO {na} x {nb}: {v:.2f} mm3' if v > 0.001 else f'folga {na} x {nb}: {d:.2f} mm' if d < minimo and d > 0.005 else ''


if __name__ == '__main__':
    cx, pc = monta(); L = list(cx)
    P = [(a, cx[a], b, pc[b], 0.4) for a in L for b in pc] + [(a, cx[a], b, cx[b], 0.1) for i, a in enumerate(L) for b in L[i + 1:]]
    achados = [r for q in P if (r := par(*q))]; print(*achados, sep='\n')
    ruim = sum(a.startswith('COL') for a in achados)
    for f in sorted(RAIZ.glob('*.stl')):
        m = trimesh.load(f); ruim += not m.is_watertight
        if not m.is_watertight: print(f.name, 'MALHA ABERTA')
    print('peças da placa:', len(pc), '| pares conferidos:', len(P), '| problemas:', ruim)
