const $ = (id) => document.getElementById(id);
let R, speed = 1, paused = false, demo = null, sel = 0, jan = 20, show = null, showT = 0, now = 0, ritmo = 1, frames = 0, mx = null;
const el = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
const cola = (id, nodes, cls) => { const p = $(id), fim = p.scrollHeight - p.scrollTop - p.clientHeight < 40, d = el('div', cls); d.append(...nodes); p.append(d); while (p.childElementCount > 200) p.firstChild.remove(); if (fim) p.scrollTop = 1e9; };
const say = (s) => { $('cap').textContent = s; }, press = (b, on) => b.setAttribute('aria-pressed', !!on), poe = (e, t) => { if (e.textContent !== t) e.textContent = t; };
const css = (v) => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
const CANAL = ['RTD', 'Termopar', 'Laço 1', 'Laço 2', 'Junta fria'], UNID = [' °C', ' °C', ' mA', ' mA', ' °C'], CASAS = [2, 1, 3, 3, 2];
const PROB = [['', 'Nenhum'], ['fmais', 'RTD: fio F+ solto'], ['fmenos', 'RTD: fio F− solto'], ['smais', 'RTD: fio S+ solto'], ['smenos', 'RTD: fio S− solto'], ['rtd_aberto', 'RTD: elemento rompido'], ['rtd_curto', 'RTD em curto'], ['tc_aberto', 'Termopar aberto'], ['rt1', 'Sensor de junta fria rompido'], ['laco1_aberto', 'Laço 1 aberto'], ['laco1_curto', 'Laço 1 em curto com 24 V'], ['iso_curto', 'Alimentação isolada em curto'], ['iso_alta', 'Alimentação isolada alta'], ['spi', 'Ruído na SPI'], ['cabo', 'Cabo RS-485 solto'], ['sem', 'Sem energia']];
const SENS = [['rtd', 'Temperatura no RTD', -200, 850, 1, ' °C'], ['tc', 'Temperatura no termopar', -150, 1300, 1, ' °C'], ['i0', 'Corrente no laço 1', 0, 25, 0.1, ' mA'], ['i1', 'Corrente no laço 2', 0, 25, 0.1, ' mA'], ['borne', 'Temperatura no borne', -20, 60, 1, ' °C'], ['vin', 'Alimentação', 5, 33, 0.1, ' V']];
const le = (w, c) => (c === 'rtd' ? w.rtd.t : c === 'tc' ? w.tc.t : c === 'i0' ? w.i[0] : c === 'i1' ? w.i[1] : w[c]);
const poeS = (w, c, v) => { if (c === 'rtd') w.rtd.t = v; else if (c === 'tc') w.tc.t = v; else if (c === 'i0') w.i[0] = v; else if (c === 'i1') w.i[1] = v; else w[c] = v; };
function sensor(k, x) { R.mod[k].muda((w) => { for (const c in x) poeS(w, c, x[c]); }); sync(); }
function problema(k, p) {
  const m = R.mod[k]; m.prob = p; m.muda((w) => { w.defeito = ['spi', 'cabo', 'sem'].includes(p) ? '' : p; w.ruidoSpi = p === 'spi' ? 0.03 : 0; w.cabo = p !== 'cabo'; }); if ((p !== 'sem') !== m.world.liga) m.energia(p !== 'sem'); sync();
}
function config(k, x) { const c = R.cfg[k], reg = { rtd: 2, tc: 3, media: 5 }; Object.assign(c, x); for (const n in x) R.escreve(k + 1, reg[n], [x[n]], (r) => { if (!r.ok) R.aviso[k] = 'Configuração não aceita: ' + (r.porque || 'exceção ' + r.ex) + '.'; }); sync(); }
/* o valor que um calibrador ligado no borne informaria */
function padrao(k, canal) { const m = R.mod[k], w = m.world; return canal === 0 ? rtdOhm(w.rtd.t, w.rtd.tipo === 1 ? 100 : 1000) : canal === 1 ? tcMv(w.tc.tipo, w.tc.t) - tcMv(w.tc.tipo, w.borne) : canal === 4 ? w.borne : m.laco(canal - 2); }
function calibraTela(k, cmd) {
  const canal = R.cfg[k].canal, u = [' Ω', ' mV', ' mA', ' mA', ' °C'][canal], ref = padrao(k, canal), nome = ['', 'Primeiro ponto', 'Segundo ponto', 'Calibração apagada', 'Gravação', 'Reinício'][cmd];
  const fim = (r) => { R.aviso[k] = nome + (cmd < 3 ? ', ' + CANAL[canal] + ' em ' + num(ref, 3) + u : '') + ': ' + (r.ok ? 'aceito.' : r.ex ? 'recusado. O primeiro ponto deve vir antes e longe do segundo, com a medida boa.' : 'sem resposta.'); };
  if (cmd < 4) R.calibra(k + 1, canal, ref, cmd, fim); else R.escreve(k + 1, 9, [cmd], fim);
}
function boot() {
  R = new Rede(BIN); R.cfg = [0, 1].map(() => ({ rtd: 1, tc: 1, media: 1, canal: 2 })); R.aviso = ['', '']; show = null; for (const id of ['log', 'conv']) $(id).textContent = '';
  const hora = (t) => el('b', '', num(t / 1000, 2) + ' s  ');
  R.mod.forEach((m, k) => { m.prob = ''; m.onLog = (t, c, s) => cola('log', [hora(t), 'Placa ' + (k + 1) + ': ' + s], c); });
  const ant = [null, null]; let ult = -1e9;
  R.onBus = (t, a, r, porque) => {
    const k = a.end - 1, v = R.mestre.visto[a.end], q = ant[k] || { est: [], flags: 0, vivo: undefined }; let mudou = false;
    if (v && v.vivo !== undefined && v.vivo !== q.vivo) { cola('log', [hora(t), 'Mestre: placa ' + (k + 1) + (v.vivo ? ' responde' : ' não responde')], v.vivo ? '' : 'falha'); mudou = true; }
    if (r && v.est) { v.est.forEach((e, c) => { if (e !== q.est[c] && !(q.est[c] === undefined && e < 2)) { cola('log', [hora(t), 'Placa ' + (k + 1) + ', ' + CANAL[c] + ': ' + ESTADO[e]], e > 2 ? 'falha' : ''); mudou = true; } }); for (let b = 0; b < 8; b++) if (b !== 3 && (v.flags ^ q.flags) >> b & 1 && v.flags >> b & 1) cola('log', [hora(t), 'Placa ' + (k + 1) + ': ' + AVISO[b]], b < 3 ? 'falha' : ''); }
    if (v) ant[k] = { est: v.est ? [...v.est] : [], flags: v.flags || 0, vivo: v.vivo };
    if (speed === 1 && !mudou && a.pdu[0] === 4 && r && now - ult < 1000) return; ult = now;
    const [p, s] = R.texto(a, r, porque), d = comCrc([a.end, ...a.pdu]);
    cola('conv', [el('code', '', num(t / 1000, 2) + '  '), el('b', 'me', 'Mestre'), ' para a placa ' + a.end + ': ' + p + '  ', el('code', '', hex(d))]);
    cola('conv', [el('code', '', num(t / 1000, 2) + '  '), el('b', 'mo', 'Placa ' + a.end), ': ' + s + '  ', el('code', '', r ? hex(r.slice(0, 12)) + (r.length > 12 ? ' … (' + r.length + ' bytes)' : '') : '')], r ? '' : 'falha');
  };
  sync();
}
/* ---- montagem ---- */
const opt = (l) => l.map((p) => '<option value="' + p[0] + '">' + p[1] + '</option>').join('');
for (let k = 0; k < 2; k++) {
  const c = el('div', 'cmd'); c.id = 'c' + k;
  c.innerHTML = '<h3>Placa ' + (k + 1) + ', endereço ' + (k + 1) + '</h3><div class="lei">' + CANAL.slice(0, 4).map((n) => '<div><span>' + n + '</span><b></b></div>').join('') + '</div><p class="sabe"></p><div class="cfg"><label class="f">RTD<select class="kr">' + opt(TIPO_RTD.map((x, i) => [i, x])) + '</select></label><label class="f">Termopar<select class="kt">' + opt(TIPO_TC.map((x, i) => [i, i ? 'tipo ' + x : x])) + '</select></label><label class="f">Média<select class="km">' + opt([1, 2, 4, 8, 16].map((x) => [x, x === 1 ? 'sem média' : x + ' leituras'])) + '</select></label></div><details class="cal"><summary>Calibrar</summary><p>Usa o valor aplicado agora no sensor, como se fosse um calibrador ligado no borne.</p><div class="row"><select class="kc" aria-label="Canal a calibrar">' + opt(CANAL.map((x, i) => [i, x])) + '</select><button data-c="1">Primeiro ponto</button><button data-c="2">Segundo ponto</button><button data-c="3">Apagar</button><button data-c="4">Gravar na flash</button><button data-c="5">Reiniciar</button></div><p class="rc" aria-live="polite"></p></details>';
  $('cmds').append(c); const q = (s) => c.querySelector(s);
  q('.kr').onchange = (e) => config(k, { rtd: +e.target.value }); q('.kt').onchange = (e) => config(k, { tc: +e.target.value }); q('.km').onchange = (e) => config(k, { media: +e.target.value }); q('.kc').onchange = (e) => { R.cfg[k].canal = +e.target.value; };
  q('.cal').onclick = (e) => { if (e.target.dataset.c) calibraTela(k, +e.target.dataset.c); };
  const s = el('section', 'mod'); s.id = 'm' + k;
  s.innerHTML = '<header><h2>Placa ' + (k + 1) + ' <span class="tag"></span></h2><div class="leds"><span class="led" style="--c:#4dff7c"><i></i>PWR</span><span class="led" style="--c:#ffd23d"><i></i>COM</span><span class="led" style="--c:#ff5d5d"><i></i>FLT</span></div></header><canvas class="esq" role="img" aria-label="Sensores, conversor, isolação e microcontrolador da placa ' + (k + 1) + '"></canvas><p class="av"></p><div class="sen">' + SENS.map((x, i) => '<label><span>' + x[1] + ': <b></b></span><input type="range" data-i="' + i + '" min="' + x[2] + '" max="' + x[3] + '" step="' + x[4] + '"></label>').join('') + '</div><div class="l2"><label>RTD ligado<select class="tr">' + opt([[1, 'PT100'], [2, 'PT1000']]) + '</select></label><label>Termopar ligado<select class="tt">' + opt([1, 2, 3, 4].map((x) => [x, 'tipo ' + TIPO_TC[x]])) + '</select></label><label>Defeito<select class="pb">' + opt(PROB) + '</select></label><label>Programa<button class="tv">Travar</button></label></div>';
  $('mods').append(s); s.querySelector('.sen').oninput = (e) => { const x = SENS[+e.target.dataset.i]; sensor(k, { [x[0]]: +e.target.value }); };
  s.querySelector('.tr').onchange = (e) => { R.mod[k].muda((w) => { w.rtd.tipo = +e.target.value; }); }; s.querySelector('.tt').onchange = (e) => { R.mod[k].muda((w) => { w.tc.tipo = +e.target.value; }); }; s.querySelector('.pb').onchange = (e) => problema(k, e.target.value); s.querySelector('.tv').onclick = () => { if (R.mod[k].powered) R.mod[k].trava(); };
}
function sync() {
  for (let k = 0; k < 2; k++) {
    const c = $('c' + k), s = $('m' + k), w = R.mod[k].world, g = R.cfg[k]; c.querySelector('.kr').value = g.rtd; c.querySelector('.kt').value = g.tc; c.querySelector('.km').value = g.media; c.querySelector('.kc').value = g.canal;
    s.querySelectorAll('.sen label').forEach((l, i) => { const x = SENS[i], v = le(w, x[0]); l.querySelector('input').value = v; poe(l.querySelector('b'), num(v, x[4] < 1 ? 1 : 0) + x[5]); }); s.querySelector('.tr').value = w.rtd.tipo; s.querySelector('.tt').value = w.tc.tipo; s.querySelector('.pb').value = R.mod[k].prob;
  }
  press($('mon'), R.mestre.on); press($('curto'), R.curto); press($('ruido'), R.ruido); press($('pause'), paused); for (const [i, v] of [['vel', speed], ['sel', sel], ['jan', jan]]) for (const b of $(i).children) press(b, +b.dataset.v === v);
}
$('vel').onclick = (e) => { if (e.target.dataset.v) { speed = +e.target.dataset.v; sync(); } }; $('sel').onclick = (e) => { if (e.target.dataset.v) { sel = +e.target.dataset.v; sync(); } }; $('jan').onclick = (e) => { if (e.target.dataset.v) { jan = +e.target.dataset.v; sync(); } };
$('mon').onclick = () => { R.mestre.on = !R.mestre.on; sync(); }; $('curto').onclick = () => { R.curto = !R.curto; sync(); }; $('ruido').onclick = () => { R.ruido = R.ruido ? 0 : 0.004; sync(); }; $('reset').onclick = () => { demo = null; boot(); say('Tudo reiniciado.'); }; $('pause').onclick = () => { paused = !paused; sync(); };
/* ---- demonstração: tempos em milissegundos de quem assiste ---- */
const DEMO = [
  [0, 'Duas placas medem temperatura e corrente e respondem ao mestre pelo mesmo cabo.', () => { speed = 1; sel = 0; jan = 20; boot(); }],
  [5000, 'Dez vezes mais lento: o mestre pergunta a uma placa de cada vez. O canal aceso é o que o conversor está medindo.', () => { speed = 0.1; }],
  [15000, 'Tempo real. O termopar da placa 1 vai de 450 para 900 °C e a medida acompanha.', () => { speed = 1; sensor(0, { tc: 900 }); }],
  [21000, 'O borne esquenta de 25 para 50 °C. A placa mede essa junta fria e o termopar continua em 900 °C.', () => sensor(0, { borne: 50 })],
  [27000, 'O fio S+ do RTD soltou. A placa avisa “aberto” e não publica temperatura falsa.', () => { sensor(0, { borne: 25 }); problema(0, 'smais'); }],
  [33000, 'Fio de volta no lugar: a medida retorna sozinha.', () => problema(0, '')],
  [38000, 'Laço 1 em curto com os 24 V. O limitador segura a corrente perto de 37 mA.', () => problema(0, 'laco1_curto')],
  [44000, 'A alimentação isolada caiu. O conversor some, mas a placa continua respondendo e diz o que houve.', () => problema(0, 'iso_curto')],
  [50000, 'Defeito corrigido. O firmware religa o conversor e volta a medir.', () => problema(0, '')],
  [56000, 'Ruído no cabo: mensagens estragadas são recusadas pelo CRC e o mestre pergunta de novo.', () => { R.ruido = 0.004; }],
  [63000, 'O cabo da placa 1 soltou. A placa 2 segue normal.', () => { R.ruido = 0; problema(0, 'cabo'); }],
  [69000, 'Fim. Agora é com você: mude os sensores, provoque um defeito ou calibre um canal.', () => problema(0, '')],
];
$('demo').onclick = () => { demo = { t: 0, k: 0 }; paused = false; };
/* ---- tempo ---- */
function advance(dt, real = dt) {
  if (demo) { while (demo && demo.k < DEMO.length && demo.t >= DEMO[demo.k][0]) { const [, s, f] = DEMO[demo.k++]; f(); say(s); sync(); } demo.t += dt; if (demo.k >= DEMO.length) demo = null; }
  const alvo = dt * speed * MS, ini = R.cyc, end = ini + alvo, t0 = performance.now(); while (R.cyc < end) { R.run(Math.min(end, R.cyc + MS)); if (performance.now() - t0 > 45) break; } ritmo = ritmo * 0.95 + 0.05 * (R.cyc - ini) / (real * speed * MS);
}
let last = 0;
function frame(t) { const real = Math.max(1, Math.min(500, t - last)), dt = Math.min(50, real); last = t; if (!paused) { now += dt; advance(dt, real); } draw(); requestAnimationFrame(frame); }
/* ---- desenho ---- */
function tela(cv) { const W = cv.clientWidth, H = cv.clientHeight, d = devicePixelRatio || 1; if (!W) return null; if (cv.width !== Math.round(W * d) || cv.height !== Math.round(H * d)) { cv.width = Math.round(W * d); cv.height = Math.round(H * d); } const g = cv.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, W, H); return { cv, g, W, H }; }
/* canal que o conversor mede agora: 0 a 3 as entradas, 4 a junta fria, 5 as medidas internas */
function medindo(m) { const a = m.ads; if (!a.vivo || a.fim === INF) return -1; if (a.reg[9] >> 5 > 1 && a.reg[9] >> 5 < 5) return 5; return { 0x01: 0, 0x45: 1, 0x6c: 2, 0x7c: 3, 0x92: 4 }[a.reg[2]] ?? 5; }
function esquema(k) {
  const m = R.mod[k], s = tela($('m' + k).querySelector('.esq')); if (!s) return; const { g, W, H } = s, vivo = m.ads.vivo, lig = m.powered, on = medindo(m), v = R.mestre.visto[k + 1], est = v && v.est && v.vivo ? v.est : [];
  const caixa = (x, y, w, h, t, sub, ok) => { g.fillStyle = ok ? '#24483c' : '#22312b'; g.strokeStyle = ok ? '#5f9c86' : '#475a52'; g.lineWidth = 1.2; g.beginPath(); g.roundRect(x, y, w, h, 7); g.fill(); g.stroke(); g.fillStyle = ok ? '#fff' : '#8fa39a'; g.textAlign = 'center'; g.font = '600 12.5px system-ui'; g.fillText(t, x + w / 2, y + h / 2 - 2); g.font = '11.5px system-ui'; g.fillStyle = '#a9c0b5'; g.fillText(sub, x + w / 2, y + h / 2 + 13); };
  const xs = 8, ws = Math.min(118, W * 0.27), xa = W * 0.38, wa = Math.min(96, W * 0.2), xb = W * 0.66, xm = W - Math.min(104, W * 0.23) - 6, wm = W - xm - 6, hs = 32, n = ['RTD', 'Termopar', 'Laço 1', 'Laço 2', 'Junta fria'], hy = (H - 8) / 5;
  for (let i = 0; i < 5; i++) { const y = 4 + i * hy, ruim = est[i] > 2, cy = y + hs / 2; g.strokeStyle = ruim ? '#ff7a6b' : on === i ? '#ffd45c' : '#5f7a6f'; g.lineWidth = on === i ? 3 : 1.5; if (ruim) g.setLineDash([4, 4]); g.beginPath(); g.moveTo(xs + ws, cy); g.lineTo(xa, cy); g.stroke(); g.setLineDash([]); g.fillStyle = ruim ? '#5a2b28' : on === i ? '#6a5a1e' : '#1f3d33'; g.beginPath(); g.roundRect(xs, y, ws, hs, 6); g.fill(); g.fillStyle = '#e8f1ec'; g.font = '12.5px system-ui'; g.textAlign = 'left'; g.textBaseline = 'alphabetic'; g.fillText(n[i], xs + 9, cy + 4.5); }
  const cy = H / 2; g.strokeStyle = vivo && lig ? '#5f9c86' : '#475a52'; g.lineWidth = 2; g.beginPath(); g.moveTo(xa + wa, cy); g.lineTo(xm, cy); g.stroke();
  caixa(xa, 4, wa, H - 14, 'ADS124S08', vivo ? (on === 5 ? 'teste interno' : '24 bits') : 'sem energia', vivo); caixa(xm, 40, wm, H - 86, 'STM32', !lig ? 'sem energia' : m.travado ? 'travado' : 'firmware', lig && !m.travado);
  g.strokeStyle = '#ffd45c'; g.setLineDash([6, 5]); g.lineWidth = 1.5; g.beginPath(); g.moveTo(xb, 18); g.lineTo(xb, H - 6); g.stroke(); g.setLineDash([]); g.fillStyle = '#ffd45c'; g.font = '11.5px system-ui'; g.textAlign = 'center'; g.fillText('isolação', xb, 12);
  g.fillStyle = '#17342b'; g.fillRect(xb - 24, cy - 9, 48, 18); g.fillStyle = '#c5d8cf'; g.fillText(num(m.viso, 2) + ' V', xb, cy + 4); g.textAlign = 'left';
}
function fio() {
  const s = tela($('fio')); if (!s) return; const { g, W, H } = s, y = 54, X = [W / 4, 3 * W / 4], xm = W / 2, ink = css('--ink2'); g.lineCap = 'round';
  const lig = (a, b, c, d, w, col) => { g.strokeStyle = col; g.lineWidth = w; g.beginPath(); g.moveTo(a, b); g.lineTo(c, d); g.stroke(); };
  for (const o of [-3, 3]) { lig(xm + o, 0, xm + o, y + o, 2, ink); lig(X[0] - 30, y + o, X[1] + 30, y + o, 2, ink); X.forEach((x, k) => { if (R.mod[k].world.cabo) lig(x + o, y + o, x + o, H, 2, ink); else lig(x + o, y + 24, x + o + 8, H, 2, ink); }); }
  g.fillStyle = ink; g.font = '12px system-ui'; g.fillText('par RS-485, ' + BAUDS[R.mestre.baud] + ' bit/s', X[0] - 30, y - 12); if (R.curto) { g.fillStyle = css('--bad'); g.fillText('curto entre os fios', X[1] - 80, y - 12); g.fillRect(X[1] + 10, y - 5, 5, 10); }
  const Q = R.quadros, ult = Q[Q.length - 1], lento = speed < 1; if (lento) { if (ult && show !== ult) { show = ult; showT = now; } } else if (ult && now - showT > 900) { const de = [null, R.mod[0], null, R.mod[1]][Math.floor(now / 900) % 4]; show = Q.slice(-8).reverse().find((q) => q.quem === de) || ult; if (R.cyc - show.t > 1500 * MS) show = null; showT = now; }
  $('m0').classList.remove('fala'); $('m1').classList.remove('fala'); if (!show) return;
  const de = R.mod.indexOf(show.quem), N = de < 0 ? show.d.length : show.d.length > 2 && show.d[1] < 5 ? show.d[2] + 5 : 8, dur = (show.fim - show.t) / show.d.length * N, p = lento ? Math.min(1, Math.max(0, (R.cyc - show.t) / dur)) : Math.min(1, (now - showT) / 600), col = css(de < 0 ? '--s1' : '--s2'), sx0 = de < 0 ? xm : X[de]; if (de >= 0 && (!lento || p < 1)) $('m' + de).classList.add('fala');
  const alvo = []; if (de >= 0 && R.mestre.on) alvo.push([xm, 0]); if (de < 0) X.forEach((x, k) => { if (show.d[0] === k + 1) alvo.push([x, R.mod[k].world.cabo ? H : y]); });
  for (const [ax, ay] of alvo) { const a = [[sx0, de < 0 ? 0 : H], [sx0, y], [ax, y], [ax, ay]], L = [0, 1, 2].map((i) => Math.hypot(a[i + 1][0] - a[i][0], a[i + 1][1] - a[i][1])); let r = p * (L[0] + L[1] + L[2]), x = a[0]; g.globalAlpha = 0.45; for (let i = 0; i < 3 && r > 0; i++) { const u = L[i] ? Math.min(1, r / L[i]) : 1; x = [a[i][0] + (a[i + 1][0] - a[i][0]) * u, a[i][1] + (a[i + 1][1] - a[i][1]) * u]; lig(...a[i], ...x, 9, col); r -= L[i]; } g.globalAlpha = 1; g.fillStyle = R.curto ? css('--bad') : col; g.beginPath(); g.arc(x[0], x[1], 7, 0, 7); g.fill(); }
  const nb = Math.min(N, Math.max(1, Math.ceil(p * N))), v = R.mestre.visto[de + 1], t = de < 0 ? 'Mestre para a placa ' + show.d[0] + ': ' + (show.d[1] === 4 ? 'medidas?' : 'ajuste') : 'Placa ' + (de + 1) + ': ' + (lento ? 'byte ' + nb + ' de ' + N : v && v.est ? v.val.slice(0, 4).map((x, i) => (isNaN(x) ? ESTADO[v.est[i]] : num(x, i < 2 ? 1 : 2) + UNID[i])).join(' | ') : 'resposta');
  g.font = '600 13.5px system-ui'; const w = g.measureText(t).width, tx = Math.max(4, Math.min(xm + 14, W - w - 8)); g.fillStyle = css('--plane'); g.fillRect(tx - 4, 8, w + 8, 20); g.fillStyle = css('--ink'); g.fillText(t, tx, 23);
}
const passo = (x) => { const p = 10 ** Math.floor(Math.log10(x)), f = x / p; return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * p; };
function grafico(cv) {
  const s = tela(cv); if (!s) return; const { g, W, H } = s, c = +cv.dataset.g, L = 48, P = W - L - 6, t1 = R.ms / 1000, t0 = t1 - jan, h = R.hist[sel].filter((p) => p.t >= t0 - 0.3); let lo = INF, hi = -INF;
  for (const p of h) for (const v of [p.v[c], p.real[c]]) if (!isNaN(v)) { lo = Math.min(lo, v); hi = Math.max(hi, v); } if (lo === INF) { lo = 0; hi = 1; } const mn = c < 2 ? 4 : 1; if (hi - lo < mn) { const q = (hi + lo) / 2; lo = q - mn / 2; hi = q + mn / 2; }
  const st = passo((hi - lo) / 3); hi = Math.ceil(hi / st + 0.15) * st; lo = Math.floor(lo / st - 0.15) * st; const y = (v) => 6 + (hi - v) / (hi - lo) * (H - 26), x = (t) => L + (t - t0) / jan * P;
  g.font = '12px system-ui'; g.textAlign = 'right'; g.textBaseline = 'middle'; for (let v = Math.ceil(lo / st - 1e-9) * st; v <= hi + st * 1e-6; v += st) { g.strokeStyle = css('--grid'); g.lineWidth = 1; g.beginPath(); g.moveTo(L, y(v)); g.lineTo(W - 6, y(v)); g.stroke(); g.fillStyle = css('--ink2'); g.fillText(num(Math.abs(v) < st / 1e6 ? 0 : v, st < 0.1 ? 2 : st < 1 ? 1 : 0), L - 6, y(v)); }
  g.textBaseline = 'alphabetic'; for (let k = 0; k <= 2; k++) { g.textAlign = ['left', 'center', 'right'][k]; g.fillText(k === 2 ? 'agora' : '−' + jan * (2 - k) / 2 + ' s', L + P * k / 2, H - 4); }
  g.save(); g.beginPath(); g.rect(L, 0, P + 2, H - 18); g.clip(); const linha = (f, col, w, dash) => { g.strokeStyle = css(col); g.lineWidth = w; g.setLineDash(dash); g.beginPath(); let ini = true; for (const p of h) { const v = f(p); if (isNaN(v)) { ini = true; continue; } if (ini) g.moveTo(x(p.t), y(v)); else g.lineTo(x(p.t), y(v)); ini = false; } g.stroke(); g.setLineDash([]); };
  linha((p) => p.v[c], '--s1', 2.5, []); linha((p) => p.real[c], '--s2', 1.5, [5, 4]); g.restore();
  let tip = cv.nextElementSibling; if (!tip) { tip = el('div', 'tip'); cv.after(tip); } if (mx != null && mx > L && h.length) { const t = t0 + (mx - L) / P * jan, p = h.reduce((a, b) => (Math.abs(b.t - t) < Math.abs(a.t - t) ? b : a)); g.strokeStyle = css('--ink2'); g.lineWidth = 1; g.beginPath(); g.moveTo(mx, 4); g.lineTo(mx, H - 20); g.stroke(); tip.style.display = 'block'; tip.textContent = 'medido ' + (isNaN(p.v[c]) ? 'sem valor' : num(p.v[c], CASAS[c]) + UNID[c]) + ', real ' + num(p.real[c], CASAS[c]) + UNID[c]; tip.style.left = Math.max(0, Math.min(mx + 10, W - tip.offsetWidth - 4)) + 'px'; tip.style.top = cv.offsetTop + 4 + 'px'; } else tip.style.display = 'none';
}
const GC = [...document.querySelectorAll('canvas[data-g]')]; for (const c of GC) { c.onpointermove = (e) => { mx = e.offsetX; }; c.onpointerleave = () => { mx = null; }; }
function draw() {
  frames++; esquema(0); esquema(1); fio(); if (frames % 6 === 0) for (const c of GC) grafico(c); if (frames % 3) return;
  R.mod.forEach((m, k) => {
    const s = $('m' + k), v = R.mestre.visto[k + 1], c = $('c' + k), fala = R.mestre.on && v && v.vivo && v.est; const L = s.querySelectorAll('.led'); [m.v33 > 2, m.ledCom, m.ledFlt].forEach((x, i) => L[i].classList.toggle('on', !!x));
    poe(s.querySelector('.tag'), !m.powered ? 'sem energia' : m.travado ? 'programa travado' : 'medindo');
    c.querySelectorAll('.lei b').forEach((b, i) => { const n = !fala || isNaN(v.val[i]); poe(b, !fala ? '–' : n ? ESTADO[v.est[i]] : num(v.val[i], CASAS[i]) + UNID[i]); b.className = fala && v.est[i] > 2 ? 'ruim' : ''; });
    poe(s.querySelector('.av'), fala ? AVISO.filter((x, b) => b !== 3 && v.flags >> b & 1).concat(v.est.map((e, i) => (e > 2 && e !== 9 ? CANAL[i] + ': ' + ESTADO[e] : '')).filter(Boolean)).join('; ') : '');
    poe(c.querySelector('.sabe'), !R.mestre.on ? 'O mestre está desligado.' : !v || (!v.vivo && !v.est) ? 'Ainda não respondeu.' : !v.vivo ? 'Não responde. A última resposta chegou há ' + num((R.ms - v.t) / 1000, 0) + ' s.' : 'Junta fria ' + (isNaN(v.val[4]) ? ESTADO[v.est[4]] : num(v.val[4], 2) + ' °C') + ', RTD ' + (isNaN(v.ohm) ? 'sem leitura' : num(v.ohm, 3) + ' Ω') + ', termopar ' + (isNaN(v.mv) ? 'sem leitura' : num(v.mv, 3) + ' mV') + ', entrada ' + num(v.vin, 1) + ' V, ' + v.varr + ' varreduras.');
    poe(c.querySelector('.rc'), R.aviso[k]);
  });
  poe($('escala'), paused ? 'pausado em ' + num(R.ms / 1000, 2) + ' s' : 'Relógio da simulação: ' + num(R.ms / 1000, speed < 1 ? 3 : 1) + ' s. ' + (ritmo < 0.95 ? 'Seu computador não acompanha: rodando a ' + num(speed * ritmo * 100, 0) + ' % do tempo real.' : speed === 1 ? 'No ritmo do tempo real.' : ''));
  if (frames % 60 === 0) $('perf').textContent = 'Instruções executadas: ' + num(R.mod.reduce((a, m) => a + m.instructions, 0) / 1e6, 1) + ' milhões. Respostas: ' + R.mestre.ok + '. Pedidos sem resposta boa: ' + R.mestre.perdas + '.' + (R.mod.some((m) => m.warnings.length) ? ' Avisos do modelo: ' + R.mod.flatMap((m) => m.warnings).join('; ') : '');
}
boot(); requestAnimationFrame(frame);
