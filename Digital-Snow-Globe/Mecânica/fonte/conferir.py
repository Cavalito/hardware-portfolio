"""Confere colisões, folgas e o caminho de montagem da caixa, e a malha dos STL. Uso: python conferir.py"""
import trimesh
from caixa import *


def caixas(s): b = s.bounding_box(); return (b.min.X, b.min.Y, b.min.Z), (b.max.X, b.max.Y, b.max.Z)
def longe(a, b, d): (p, q), (r, s) = a, b; return any(p[i] - s[i] > d or r[i] - q[i] > d for i in range(3))
def vol(a, b):
    r = a & b
    return 0 if r is None else sum(s.volume for s in (r.solids() if hasattr(r, 'solids') else r))


class Peca:
    def __init__(self, s, cx=None): self.s = s; self.cx = cx or caixas(s)
    def move(self, t): return Peca(t * self.s)


def par(na, a, nb, b, minimo):
    """Distância entre duas peças; só olha a região comum, muito mais rápido que o corpo todo."""
    if longe(a.cx, b.cx, minimo): return ''
    (p, q), (r, s) = a.cx, b.cx
    lo = [max(p[i], r[i]) - 1 for i in range(3)]; hi = [min(q[i], s[i]) + 1 for i in range(3)]
    corte = bloco(lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]); x, y = a.s & corte, b.s & corte
    if not x or not y: return ''
    d = x.distance_to(y); v = vol(x, y) if d < 1e-6 else 0
    return f'COLISAO {na} x {nb}: {v:.2f} mm3' if v > 0.001 else f'folga {na} x {nb}: {d:.2f} mm' if d < minimo else ''


if __name__ == '__main__':
    a, b = insertos()
    cx = {'corpo': corpo(), 'cupula': cupula(), 'chassi': chassi(), 'tampa_bateria': tampa_celula(), 'botao': botao(), 'cavalo': a, 'raio': b}
    cx |= {f'M2.5_{i}': parafuso_z(*p) for i, p in enumerate(FUROS)} | {f'M3_{i}': parafuso_y(*p) for i, p in enumerate(FIX)} | {f'inserto_{i}': latao(*p) for i, p in enumerate(FIX)}
    pc = {k: v[0] for k, v in pecas().items()} | {'placa': placa(), 'celula': celula(), 'falante': falante(), 'plugue': plugue()}
    cx = {k: Peca(v) for k, v in cx.items()}; pc = {k: Peca(v) for k, v in pc.items()}
    # contatos de projeto: rosca no plástico, placa apoiada nas colunas, célula e alto-falante no berço, termistor na célula
    # por isso só colisão conta entre elas
    toca = {('chassi', 'placa'), ('chassi', 'celula'), ('chassi', 'falante')}
    L = list(cx); achados = []; n = 0
    for i, u in enumerate(L):
        for k in pc: n += 1; achados.append(par(u, cx[u], k, pc[k], 0.0001 if (u, k) in toca else 0.25))
        for w in L[i + 1:]:
            n += 1; achados.append('' if {u, w} & {'chassi'} and 'M2.5' in u + w else par(u, cx[u], w, cx[w], 0.1))
    for k in pc:
        if k not in ('celula', 'plugue', 'falante'):
            for g in ('celula', 'plugue', 'falante'): n += 1; achados.append(par(k, pc[k], g, pc[g], 0.25))
    # montagem: o corpo desce sobre a placa; a cúpula desce e gira; o botão anda até o fim do curso
    fixo = {k: v for k, v in pc.items() if k != 'plugue'} | {k: cx[k] for k in ('chassi', 'tampa_bateria', 'M2.5_0', 'M2.5_1')}
    for h in (1, 2, 4, 6, 9, 12, 16, 20, 25, 30, 36, 42, 50, 58):
        for m in ('corpo', 'botao'):
            q = cx[m].move(Pos(0, h, 0))
            for k, v in fixo.items(): n += 1; r = par(f'{m} a {h} mm', q, k, v, 0.0001); achados.append(r)
    for h, g in ((0, -10), (0, -20), (0, -30), (1.4, -30), (3, -30), (10, -30), (30, -30), (60, -30)):
        q = cx['cupula'].move(Pos(0, h, 0) * Rot(0, g, 0))
        for k, v in (pc | {'corpo': cx['corpo'], 'M2.5_0': cx['M2.5_0'], 'chassi': cx['chassi']}).items(): n += 1; achados.append(par(f'cupula a {h} mm e {g} graus', q, k, v, 0.0001))
    # travada: sem girar de volta, a cúpula não sobe
    preso = par('', cx['cupula'].move(Pos(0, 1.4, 0)), '', cx['corpo'], 0.0001)
    if 'COLISAO' not in preso: achados.append('COLISAO ausente: a cúpula sai sem girar')
    q = cx['botao'].move(Pos(0, 0, 0.6))
    for k in ('J2', 'placa', 'SW1', 'C13'): n += 1; achados.append(par('botao apertado', q, k, pc[k], 0.0001))
    achados = [x for x in achados if x]; print(*achados, sep='\n')
    ruim = sum(x.startswith('COL') for x in achados)
    for f in sorted(RAIZ.glob('*.stl')):
        m = trimesh.load(f); ruim += not m.is_watertight; e = m.extents
        print(f'{f.name}: {e[0]:.1f} x {e[1]:.1f} x {e[2]:.1f} mm, z minimo {m.bounds[0][2]:.2f}', '' if m.is_watertight else 'MALHA ABERTA')
    print('volumes da placa:', len(pc), '| pares conferidos:', n, '| problemas:', ruim)
