"""Junta núcleo, placa, cenários, tela, página, foto da placa e binário em um único HTML. Uso: python montar.py globe.bin"""
import base64, io, pathlib, sys
from PIL import Image
d = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(d.parents[1] / ('Mecânica' if (d.parents[1] / 'Mecânica').exists() else 'Caixa') / 'fonte'))
from emblema import emblema


def caminho(g):
    g = g.simplify(0.1)
    return ''.join('M' + 'L'.join('%.1f %.1f' % (x, -y) for x, y in list(r.coords)[:-1]) + 'Z' for r in [g.exterior, *g.interiors])


h = (d / 'pagina.html').read_text(encoding='utf-8')
for nome in ('nucleo', 'placa', 'cenarios', 'tela'):
    h = h.replace('/*%s*/' % nome.upper(), (d / (nome + '.js')).read_text(encoding='utf-8'), 1)
cavalo, raio = emblema()
h = h.replace('/*CAVALO*/', caminho(cavalo), 1).replace('/*RAIO*/', caminho(raio), 1)
foto = Image.open(d.parents[1] / 'Docs/img/pcb-top.png').convert('RGB')     # 1210 px, 20 px por mm e margem de 1 mm
m = (foto.width - 58 / 60 * foto.width) / 2
foto = foto.crop((round(m), round(m), round(foto.width - m), round(foto.height - m))).resize((760, 760), Image.LANCZOS)
b = io.BytesIO(); foto.save(b, 'JPEG', quality=80)
h = h.replace('/*FOTO*/', base64.b64encode(b.getvalue()).decode(), 1)
h = h.replace('/*BIN*/', base64.b64encode(pathlib.Path(sys.argv[1]).read_bytes()).decode(), 1)
(d.parent / 'simulador.html').write_text(h, encoding='utf-8', newline='\n')
print('simulador.html', len(h))
