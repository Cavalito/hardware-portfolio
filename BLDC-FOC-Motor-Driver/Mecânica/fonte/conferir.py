"""Confere colisões e folgas entre caixa, placa montada, parafusos, ímã e motor, e a malha dos STL."""
import trimesh
from caixa import *


def monta():
    cav, raio = insertos(); n, s = ima(); corpo, tampas, eixo = motor()
    cx = {'base': base(), 'tampa': tampa(False), 'cavalo': cav, 'raio': raio, 'adaptador': adaptador(), 'porta_ima': porta_ima(),
          'ima_N': n, 'ima_S': s, 'motor': corpo, 'motor_tampas': tampas, 'eixo': eixo}
    cx |= {f'guia_{i}': guia_chata(x) for i, x in enumerate(LEDX)} | {f'M3x25_{i}': p for i, p in enumerate(parafusos_caixa())}
    cx |= {f'M3x8_{i}': p for i, p in enumerate(parafusos_motor())}
    cx |= {f'inserto_{i}': p for i, p in enumerate(insertos_latao())}
    return cx, {k: v[0] for k, v in pecas().items()} | {'placa': placa()}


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
    return f'COLISAO {na} x {nb}: {v:.2f} mm3' if v > 0.001 else f'folga {na} x {nb}: {d:.2f} mm' if d < minimo else ''


if __name__ == '__main__':
    cx, pc = monta(); L = list(cx)
    P = [(a, cx[a], b, pc[b], 0.4) for a in L for b in pc] + [(a, cx[a], b, cx[b], 0.1) for i, a in enumerate(L) for b in L[i + 1:]]
    achados = [r for q in P if (r := par(*q))]; print(*achados, sep='\n')
    ruim = sum(a.startswith('COL') for a in achados)
    for f in sorted(RAIZ.glob('*.stl')):
        m = trimesh.load(f); ruim += not m.is_watertight
        if not m.is_watertight: print(f.name, 'MALHA ABERTA')
    ei = ZIMA - IMA_H - 1.0 - caixas(cx['eixo'])[1][2]
    print(f'placa ao ímã: {-PT - ZIMA:.2f} mm | encapsulamento ao ímã: {pc["U5"].distance_to(cx["ima_N"]):.2f} mm | fundo do porta-ímã ao eixo: {ei:.2f} mm')
    print('volumes da placa:', len(pc), '| pares conferidos:', len(P), '| problemas:', ruim)
