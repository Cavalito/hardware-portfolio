"""Junta motor, rede, tela, página e binário em um único HTML. Uso: python montar.py caminho/noio.bin"""
import base64, pathlib, sys
d = pathlib.Path(__file__).parent
fw = pathlib.Path(sys.argv[1]).read_bytes()
# O motor pula voltas idênticas do laço principal: o endereço precisa ser o da chamada de system_ms em main
assert fw[0x214:0x218] == bytes.fromhex('00f040f9'), 'binário diferente: ajuste LACO em motor.js'
h = (d / 'pagina.html').read_text(encoding='utf-8')
for marca, nome in (('/*MOTOR*/', 'motor.js'), ('/*REDE*/', 'rede.js'), ('/*CENARIOS*/', 'cenarios.js'), ('/*TELA*/', 'tela.js')):
    h = h.replace(marca, (d / nome).read_text(encoding='utf-8'), 1)
h = h.replace('/*BIN*/', base64.b64encode(fw).decode(), 1)
(d.parent / 'simulador.html').write_text(h, encoding='utf-8', newline='\n')
print('simulador.html', len(h))
