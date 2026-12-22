"""Emblema da tampa: cabeça de cavalo com a crina em forma de raio. Unidade: mm, centro em (0, 0)."""
import numpy as np
from shapely.geometry import Polygon, Point
from shapely.ops import unary_union
from shapely import affinity


def curva(pts, n=10):
    """Spline fechada; ponto com terceiro valor 1 é canto vivo."""
    P = [np.array(p[:2], float) for p in pts]; canto = [len(p) > 2 for p in pts]; out = []; N = len(P)
    for i in range(N):
        a, b, c, d = P[i - 1], P[i], P[(i + 1) % N], P[(i + 2) % N]
        L = np.linalg.norm(c - b)
        def tg(p, q, r, viva, sai):
            if viva: return (r - q) if sai else (q - p)
            v = r - p; return v / (np.linalg.norm(v) + 1e-9) * L
        m0 = (c - b) if canto[i] else tg(a, b, c, False, True)
        m1 = (c - b) if canto[(i + 1) % N] else tg(b, c, d, False, False)
        for t in np.linspace(0, 1, n, endpoint=False):
            out.append((2*t**3 - 3*t**2 + 1)*b + (t**3 - 2*t**2 + t)*m0 + (-2*t**3 + 3*t**2)*c + (t**3 - t**2)*m1)
    return Polygon(out).buffer(0)


# Cabeça olhando para a direita (y para cima)
CABECA = [(-0.2, 13.0, 1), (1.3, 11.0), (1.9, 8.7, 1), (3.6, 7.6), (5.0, 5.3), (6.6, 2.2), (8.5, -0.6), (9.6, -2.6), (9.3, -4.4), (7.9, -5.4),
          (6.4, -5.3), (5.2, -4.3), (3.7, -3.9), (1.9, -4.1), (0.3, -3.4), (-0.5, -4.6), (-0.2, -7.2), (1.2, -9.8), (3.4, -12.6, 1),
          (-2.6, -11.2), (-9.2, -12.6, 1), (-8.5, -9.0), (-7.4, -4.6), (-5.9, -0.2), (-4.3, 3.6), (-2.9, 7.2), (-1.7, 10.4)]
RAIO = [(-4.3, 13.0), (-12.2, 1.2), (-8.3, 1.8), (-13.4, -11.6), (-3.3, 4.6), (-7.0, 4.1), (-1.9, 13.0)]


def emblema(vao=0.9):
    raio = Polygon(RAIO).buffer(0)
    cab = curva(CABECA)
    olho = affinity.rotate(affinity.scale(Point(2.6, 4.2).buffer(1), 1.15, 0.62), -40)
    narina = affinity.rotate(affinity.scale(Point(7.9, -2.7).buffer(1), 0.75, 0.5), 50)
    cab = cab.difference(raio.buffer(vao, join_style=2)).difference(unary_union([olho, narina]))
    if cab.geom_type != 'Polygon': cab = max(cab.geoms, key=lambda g: g.area)
    cx = (min(cab.bounds[0], raio.bounds[0]) + max(cab.bounds[2], raio.bounds[2])) / 2
    return affinity.translate(cab, -cx, -0.2), affinity.translate(raio, -cx, -0.2)


if __name__ == '__main__':
    import sys, matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
    c, r = emblema(); f, a = plt.subplots(figsize=(6, 6)); a.set_facecolor('#20242a')
    for g, k in ((c, '#eceff2'), (r, '#ffc21a')):
        a.fill(*g.exterior.xy, color=k)
        for i in g.interiors: a.fill(*i.xy, color='#20242a')
    a.set_aspect('equal'); a.set_xlim(-15, 15); a.set_ylim(-15, 15); f.savefig(sys.argv[1], dpi=80); print(c.bounds, r.bounds)
