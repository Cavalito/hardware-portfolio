/* Cenários automáticos. Colar no console de simulador.html: rodarCenarios() */
function rodarCenarios() {
  const out = [], S = (c, f) => {
    const s = new Simulator(BIN), L = [], o = { s, L, ser: '', step: (ms) => s.run((s.ms + ms) * 16000), st: () => STATES[s.supply().state] + (s.supply().state === 5 ? ':' + FAULTS[s.supply().fault] : '') };
    s.onLog = (t, k, x) => L.push([t, k, x]); s.onSerial = (x) => { o.ser += x; }; s.world.charger = c;
    o.click = (ms = 100) => { s.press(true); o.step(ms); s.press(false); o.step(100); }; o.cmd = (t, ms = 60) => { const n = o.ser.length; s.send(t + '\r'); o.step(ms); return o.ser.slice(n).trim(); };
    o.when = (re, after = 0) => { const e = L.find((q) => q[0] > after && re.test(q[2])); return e ? e[0] : null; };
    o.step(1200); let r; try { r = f(o, s); } catch (e) { r = ['ERRO', String(e)]; } o.warn = s.warnings; return [r, s, o]; };
  const T = (nome, c, f) => { const [[ok, info], s] = S(c, f); out.push({ nome, ok: ok === true, info, avisos: s.warnings, resets: s.stats.resets, pilha: 0x20002000 - s.stats.minSp }); };
  const liga = (o, v) => { if (v !== 5) { o.cmd('tensao ' + v); o.step(1500); } o.cmd('liga'); o.step(400); return o.st(); };
  T('Partida com 5 V: fica pronta, saída desligada', 'pd100', (o, s) => [o.st() === 'PRONTA' && !s.outEn && s.oled.on, o.st()]);
  for (const v of [5, 9, 12, 15, 20]) T('Pede ' + v + ' V e liga', 'pd100', (o, s) => { const e = liga(o, v); return [e === 'LIGADA' && Math.abs(s.board.vout - v) < 0.3, e + ' ' + s.board.vout.toFixed(2) + ' V']; });
  T('Encoder: 2 posições e clique pedem 12 V', 'pd100', (o, s) => { s.turn(2); o.step(300); const c = s.supply().cursor; o.click(); o.step(1500); return [c === 2 && s.supply().level === 2 && o.st() === 'PRONTA' && Math.abs(s.board.vbus - 12) < 0.2, 'cursor ' + c + ', VBUS ' + s.board.vbus.toFixed(2)]; });
  T('Segurar 1 s e girar muda o limite', 'pd100', (o, s) => { o.click(1200); s.turn(-5); o.step(200); const l = s.supply().limit; o.click(); return [l === 2500 && !s.supply().editing && !s.outEn, l + ' mA']; });
  T('Clique com a saída ligada desliga e não religa', 'pd100', (o, s) => { liga(o, 5); o.click(); o.step(1000); return [!s.outEn && o.st() === 'PRONTA', o.st()]; });
  T('Carregador sem 12 V: acusa e volta a 5 V', 'pd65', (o, s) => { o.cmd('tensao 12'); o.step(3500); return [o.st() === 'FALHA:SEM NEGOCIACAO' && !s.outEn && s.supply().level === 0, o.st()]; });
  T('Carregador sem PD pedindo 9 V', 'usb3', (o, s) => { o.cmd('tensao 9'); o.step(3500); return [o.st() === 'FALHA:SEM NEGOCIACAO' && !s.outEn, o.st()]; });
  for (const [c, m] of [['usb3', 3000], ['usb15', 1500], ['usba', 500]]) T('Limite em 5 V segue o anúncio: ' + m + ' mA', c, (o, s) => { liga(o, 5); return [s.supply().active === m, s.supply().active + ' mA']; });
  T('Medida: 1,00 A em 12 V', 'pd100', (o, s) => { liga(o, 12); s.world.loadA = 1; o.step(300); const t = o.cmd('status'); const m = /saida ([\d.]+) V, (-?[\d.]+) A/.exec(t); return [Math.abs(m[2] - s.board.iout) < 0.01 && Math.abs(m[1] - s.board.vout) < 0.02, m[0] + ' (placa: ' + s.board.iout.toFixed(3) + ' A)']; });
  T('Sobrecarga leve em 20 V (2,4 A)', 'pd100', (o, s) => { liga(o, 20); s.world.loadA = 2.4; const t = s.ms; o.step(1500); const w = o.when(/OUT_EN = 0/, t) - t; return [o.st() === 'FALHA:SOBRECORRENTE' && w > 490 && w < 530, 'desligou em ' + w.toFixed(0) + ' ms']; });
  T('Sobrecarga forte em 20 V (3 A)', 'pd100', (o, s) => { liga(o, 20); s.world.loadA = 3; const t = s.ms; o.step(500); const w = o.when(/OUT_EN = 0/, t) - t; return [o.st() === 'FALHA:SOBRECORRENTE' && w < 6, 'cortou em ' + w.toFixed(2) + ' ms']; });
  for (const v of [5, 9, 20]) T('Curto em ' + v + ' V, em 12 instantes diferentes', 'pd100', (o, s) => {
    let ina = 0, re = 0, seguro = 0, tmax = 0, pico = 0;
    for (let k = 0; k < 12; k++) {
      const e = liga(o, v); if (e !== 'LIGADA') return [false, 'não ligou: ' + e];
      o.step(k * 0.23); s.fast.i.fill(0); s.world.short = true; const t = s.ms, n = s.stats.resets; o.step(30); pico = Math.max(pico, ...s.fast.i);
      const off = o.when(/OUT_EN = 0|INA226: ALERT/, t); if (off) tmax = Math.max(tmax, off - t); o.step(300);
      if (s.stats.resets > n) re++; else if (o.st() === 'FALHA:SOBRECORRENTE') ina++;
      if (off && !s.outEn && !(o.when(/OUT_EN = 1/, t))) seguro++;
      s.world.short = false; o.step(2500); o.cmd('limpa'); o.step(800); if (s.supply().level) { o.cmd('tensao 5'); o.step(1200); }
    }
    return [seguro === 12, 'desligou em ' + seguro + ' de 12 (até ' + tmax.toFixed(1) + ' ms): ' + ina + ' pelo INA226, ' + re + ' por queda de energia; pico ' + pico.toFixed(0) + ' A']; });
  T('Ligar sobre um curto', 'pd100', (o, s) => { s.world.short = true; const n = s.stats.resets; o.cmd('liga'); o.step(1000); return [!s.outEn, o.st() + ', resets ' + (s.stats.resets - n)]; });
  for (const v of [5, 12, 20]) T('Ligar com capacitor de 470 uF em ' + v + ' V', 'pd100', (o, s) => { s.world.cap = true; const n = s.stats.resets, e = liga(o, v); return [e === 'LIGADA' || !s.outEn, e + ', pico ' + Math.max(...(s.capture ? s.capture.i : [0])).toFixed(0) + ' A, resets ' + (s.stats.resets - n)]; });
  T('Fonte externa de 14 V antes de ligar', 'pd100', (o, s) => { s.world.ext = true; o.step(100); o.cmd('liga'); o.step(400); return [o.st() === 'FALHA:RETORNO DE CARGA' && !s.outEn, o.st()]; });
  T('Fonte externa de 14 V com a saída ligada', 'pd100', (o, s) => { liga(o, 5); s.world.ext = true; const t = s.ms; o.step(500); return [o.st().startsWith('FALHA') && !s.outEn, o.st() + ' em ' + (o.when(/OUT_EN = 0/, t) - t).toFixed(0) + ' ms, VBUS chegou a ' + Math.max(...s.history.slice(-55).map((q) => q.vbus)).toFixed(1) + ' V']; });
  T('INA226 para de responder com a saída ligada', 'pd100', (o, s) => { liga(o, 12); s.world.inaMute = true; const t = s.ms; o.step(500); return [o.st() === 'FALHA:SEM MEDICAO' && !s.outEn, o.st() + ' em ' + (o.when(/OUT_EN = 0/, t) - t).toFixed(0) + ' ms']; });
  T('INA226 mudo: recusa ligar', 'pd100', (o, s) => { s.world.inaMute = true; o.step(200); o.cmd('liga'); o.step(500); return [o.st() === 'FALHA:SEM MEDICAO' && !o.when(/OUT_EN = 1/), o.st()]; });
  T('Sem display a fonte funciona e o display volta', 'pd100', (o, s) => { s.world.oledMute = true; o.step(500); const e = liga(o, 9); s.world.oledMute = false; o.step(2500); const f = s.oled.frames; o.step(1000); return [e === 'LIGADA' && s.oled.frames > f && s.stats.resets === 1, e + ', telas/s ' + (s.oled.frames - f)]; });
  T('Tirar e recolocar o cabo', 'pd100', (o, s) => { liga(o, 20); s.world.loadA = 1; o.step(200); s.plug(false); o.step(500); const p = s.powered; s.world.loadA = 0; s.plug(true); o.step(1200); return [!p && o.st() === 'PRONTA' && !s.outEn && s.supply().level === 0, 'apagou, voltou: ' + o.st()]; });
  T('Ida e volta por todas as tensões, 3 vezes', 'pd100', (o, s) => { let n = 0; for (let k = 0; k < 3; k++) for (const v of [9, 20, 5, 15, 12]) { o.cmd('tensao ' + v); o.step(900); if (o.st() === 'PRONTA' && Math.abs(s.board.vbus - v) < 0.3) n++; } return [n === 15 && !s.outEn, n + ' de 15']; });
  T('Console: comandos inválidos são recusados', 'pd100', (o, s) => { const a = [o.cmd('limite 9000'), o.cmd('tensao 7'), o.cmd('xyz'), o.cmd('x'.repeat(100), 120)]; return [/recusado/.test(a[0]) && /recusado/.test(a[1]) && /desconhecido/.test(a[2]) && a[3] === '' && /ok/.test(o.cmd('limite 800')), a.join(' | ')]; });
  T('60 s ligada com carga: sem reset nem desligamento', 'pd100', (o, s) => { liga(o, 15); s.world.loadA = 1.5; o.step(60000); return [o.st() === 'LIGADA' && s.stats.resets === 1, o.st() + ', maior volta do laço ' + (s.stats.maxLoop / 16000).toFixed(2) + ' ms']; });
  return out;
}
