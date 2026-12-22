"""Junta tudo em ../simulador.html. Uso: python montar.py
firmware.bin sai de `pio run`; simbolos.json traz os endereços das funções substituídas, lidos do firmware.elf."""
import base64, pathlib, struct, zlib
d = pathlib.Path(__file__).parent
fw = (d / 'firmware.bin').read_bytes()
assert fw[0] == 0xE9 and struct.unpack('<H', fw[12:14])[0] == 5, 'não é uma imagem do ESP32-C3'
h = (d / 'pagina.html').read_text(encoding='utf-8')
for marca, nome in (('/*DECOD*/', 'camponode_decoder.js'), ('/*MOTOR*/', 'motor.js'), ('/*REDE*/', 'rede.js'), ('/*CENARIOS*/', 'cenarios.js'), ('/*TELA*/', 'tela.js'), ('/*SIMB*/null', 'simbolos.json')):
    h = h.replace(marca, (d / nome).read_text(encoding='utf-8'), 1)
h = h.replace('/*BIN*/', base64.b64encode(zlib.compress(fw, 9)).decode(), 1)
(d.parent / 'simulador.html').write_text(h, encoding='utf-8', newline='\n')
print('simulador.html', len(h) // 1024, 'KB')
