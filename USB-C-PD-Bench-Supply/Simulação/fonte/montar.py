"""Junta motor, página e binário em um único HTML. Uso: python montar.py caminho/usb_pd_bench.bin"""
import base64, pathlib, sys
d = pathlib.Path(__file__).parent
h = (d / 'pagina.html').read_text(encoding='utf-8')
h = h.replace('/*MOTOR*/', (d / 'motor.js').read_text(encoding='utf-8'), 1)
h = h.replace('/*CENARIOS*/', (d / 'cenarios.js').read_text(encoding='utf-8'), 1)
h = h.replace('/*BIN*/', base64.b64encode(pathlib.Path(sys.argv[1]).read_bytes()).decode(), 1)
(d.parent / 'simulador.html').write_text(h, encoding='utf-8', newline='\n')
print('simulador.html', len(h))
