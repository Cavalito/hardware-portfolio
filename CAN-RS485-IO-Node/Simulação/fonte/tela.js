const $ = (id) => document.getElementById(id), br = (v, n) => v.toFixed(n).replace('.', ',');
let R, can = false, speed = 1, paused = false, demo = null, ser = '', sel = 0, real = 0, show = null, showT = 0, now = 0;
const el = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
const cola = (id, nodes, cls) => { const p = $(id), fim = p.scrollHeight - p.scrollTop - p.clientHeight < 40, d = el('div', cls); d.append(...nodes); p.append(d); while (p.childElementCount > 250) p.firstChild.remove(); if (fim) p.scrollTop = 1e9; };
const say = (s) => { $('cap').textContent = s; };
const PROB = [['', 'Nenhum problema'], ['cabo', 'Cabo da rede solto'], ['curto', 'Curto na saída S1'], ['quente', 'DRV8803 superaquecido'], ['baixa', 'Alimentação caiu para 8 V'], ['sem', 'Sem alimentação'], ['inv', 'Fios de 24 V invertidos'], ['cristal', 'Cristal parado'], ['ruido', 'Ruído de 2 ms na entrada E1']];
function problema(k, p) {
  const m = R.mod[k], w = m.world; w.cable = p !== 'cabo'; if ((p === 'curto') !== (w.load[0] === 'curto')) m.setLoad(0, p === 'curto' ? 'curto' : 'lampada'); if ((p === 'quente') !== w.hot) m.setHot(p === 'quente');
  w.vin = p === 'baixa' ? 8 : 24; if ((p === 'sem') === w.power) m.power(p !== 'sem'); w.reversed = p === 'inv'; if ((p === 'cristal') === w.xtal) m.setXtal(p !== 'cristal'); if (p === 'ruido') { m.pulse(0, 2); p = ''; } m.prob = p; sync();
}
function boot(c) {
  if (c != null) can = c; R = new Rede(BIN, can); ser = ''; show = null; for (const id of ['log', 'conv', 'ser']) $(id).textContent = '';
  R.mod.forEach((m, k) => { m.prob = ''; m.onLog = (t, c, s) => cola('log', [el('b', '', br(t / 1000, 3) + ' s  '), 'M' + (k + 1) + ' ' + s], c); });
  R.mod[0].onSerial = (c) => { ser = (ser + c).slice(-3000); };
  R.onBus = (t, q, h, s) => cola('conv', [el('code', '', br(t / 1000, 3) + '  '), el('b', q === 'mestre' ? 'me' : 'mo', q === 'mestre' ? 'Mestre' : q[0].toUpperCase() + q.slice(1)), ': ' + s + '  ', el('code', '', h)]);
  sync();
}
/* ---- montagem da tela ---- */
for (let k = 0; k < 3; k++) {
  const c = el('section', 'mod'); c.id = 'm' + k; c.innerHTML = '<header><h2>Módulo <span class="ad"></span></h2><span class="tag"></span></header><div class="leds"><span class="led" style="--c:#4dff7c"><i></i>RUN</span><span class="led" style="--c:#ff5d5d"><i></i>ERR</span><span class="led" style="--c:#ffd34d"><i></i>COM</span><span class="vin" style="margin-left:auto"></span></div><div class="io"><span>Entradas</span>' + [1, 2, 3, 4].map((n) => '<button class="e" aria-pressed="false">E' + n + '</button>').join('') + '<span>Saídas</span>' + [1, 2, 3, 4].map((n) => '<span class="lamp">S' + n + '</span>').join('') + '</div><div class="l2"><div class="dip" role="group" aria-label="Chave DIP">' + [1, 2, 3, 4, 5, 6, 7, 8].map((n) => '<button aria-label="posição ' + n + '" title="' + (n < 7 ? 'endereço, vale ' + (1 << n - 1) : n === 7 ? 'velocidade alta' : 'CAN em vez de RS-485') + '"></button>').join('') + '</div><button class="rs">RESET</button><span class="dt" style="flex:1 1 90px"></span></div><div class="l2"><select aria-label="Problema no módulo">' + PROB.map((p) => '<option value="' + p[0] + '">' + p[1] + '</option>').join('') + '</select></div>';
  $('mods').append(c);
  c.querySelectorAll('.e').forEach((b, i) => { b.onclick = () => { R.entrada(k + 1, i, !R.mod[k].world.di[i]); sync(); }; });
  c.querySelectorAll('.dip button').forEach((b, i) => { b.onclick = () => { R.mod[k].world.dip ^= 1 << i; R.mod[k].dipNovo = true; sync(); }; });
  c.querySelector('.rs').onclick = () => { R.mod[k].dipNovo = false; R.mod[k].pressReset(); sync(); };
  c.querySelector('select').onchange = (e) => problema(k, e.target.value);
  const tr = el('tr'); tr.innerHTML = '<td>' + (k + 1) + '</td><td><span class="bits">' + [1, 2, 3, 4].map((n) => '<button aria-pressed="false" aria-label="saída ' + n + ' do módulo ' + (k + 1) + '">S' + n + '</button>').join('') + '</span></td><td class="t"></td>'; $('mt').append(tr);
  tr.querySelectorAll('button').forEach((b, i) => { b.onclick = () => { R.mestre.want[k + 1] ^= 1 << i; sync(); }; });
}
const press = (b, on) => b.setAttribute('aria-pressed', !!on);
function sync() {
  R.mod.forEach((m, k) => {
    const c = $('m' + k); c.querySelector('.ad').textContent = m.addr() + (m.addr() ? '' : ' (inválido)');
    c.querySelectorAll('.e').forEach((b, i) => press(b, m.world.di[i])); c.querySelectorAll('.dip button').forEach((b, i) => press(b, m.world.dip >> i & 1)); c.querySelector('select').value = m.prob;
    c.querySelector('.dt').textContent = m.dipNovo ? 'A chave só vale depois do RESET' : 'endereço ' + m.addr() + ', ' + (m.isCan() ? 'CAN' : 'RS-485');
    $('mt').children[k].querySelectorAll('button').forEach((b, i) => press(b, R.mestre.want[k + 1] >> i & 1));
  });
  press($('mon'), R.mestre.on); press($('curto'), R.short); press($('crc'), R.mestre.crcErrado); $('crc').hidden = R.can; $('regra').checked = R.mestre.regra; press($('pause'), paused);
  for (const b of $('tipo').children) press(b, !!+b.dataset.v === R.can); for (const b of $('vel').children) press(b, +b.dataset.v === speed); for (const b of $('sel').children) press(b, +b.dataset.v === sel);
}
$('tipo').onclick = (e) => { if (e.target.dataset.v) { demo = null; boot(!!+e.target.dataset.v); say(can ? 'Rede CAN: cada módulo avisa sozinho quando algo muda.' : 'Rede RS-485: o mestre chama um módulo por vez.'); } };
$('vel').onclick = (e) => { if (e.target.dataset.v) { speed = +e.target.dataset.v; sync(); } };
$('sel').onclick = (e) => { if (e.target.dataset.v) { sel = +e.target.dataset.v; sync(); } };
$('mon').onclick = () => { R.mestre.on = !R.mestre.on; sync(); }; $('curto').onclick = () => { R.short = !R.short; sync(); }; $('crc').onclick = () => { R.mestre.crcErrado = !R.mestre.crcErrado; sync(); };
$('regra').onchange = (e) => { R.mestre.regra = e.target.checked; }; $('reset').onclick = () => { demo = null; boot(); say('Tudo reiniciado.'); }; $('pause').onclick = () => { paused = !paused; sync(); };
/* ---- demonstração: tempos em milissegundos do relógio de quem assiste ---- */
const vel = (v) => { speed = v; };
const DEMO = [
  [0, 'Três módulos e um mestre no mesmo par de fios. Cada um parte, lê o próprio endereço na chave DIP e fica escutando.', () => { vel(1); boot(false); }],
  [4000, 'Agora 100 vezes mais lento. O mestre chama pelo endereço: todos ouvem, só o módulo chamado responde.', () => vel(0.01)],
  [19000, 'De volta ao tempo real. O mestre manda o módulo 2 ligar as saídas S1 e S2.', () => { vel(1); R.mestre.want[2] = 3; }],
  [23000, 'Ligando os módulos entre si: a entrada de um aciona a saída do próximo. O mestre faz a ponte.', () => { R.mestre.want[2] = 0; R.mestre.regra = true; }],
  [26000, 'Botão ligado na entrada E1 do módulo 1. Repare na saída S1 do módulo 2.', () => R.entrada(1, 0, true)],
  [30000, 'Entrada E1 do módulo 2: acende a saída do módulo 3.', () => R.entrada(2, 0, true)],
  [34000, 'O cabo do módulo 3 soltou. Sem ouvir o mestre, ele desliga as saídas sozinho em 2 s. Os outros continuam.', () => problema(2, 'cabo')],
  [40000, 'Cabo religado: o módulo 3 volta com o próximo comando.', () => problema(2, '')],
  [44000, 'Curto na saída S1 do módulo 2. O driver corta em microssegundos e o módulo guarda a falha.', () => problema(1, 'curto')],
  [49000, 'Curto retirado. A saída só volta depois de um comando de desligar: o botão do módulo 1 foi solto.', () => { problema(1, ''); R.entrada(1, 0, false); }],
  [52000, 'Botão apertado de novo: a saída volta.', () => R.entrada(1, 0, true)],
  [56000, 'Agora a mesma placa em CAN, com a posição 8 da chave ligada. Aqui ninguém precisa ser chamado.', () => { boot(true); R.mestre.regra = true; }],
  [60000, '100 vezes mais lento: a entrada do módulo 1 muda, ele avisa a todos na hora e o mestre manda acionar o módulo 2.', () => { vel(0.01); R.entrada(1, 0, true); }],
  [66500, 'Tempo real. No CAN, se dois falam juntos, vence o menor identificador e o outro espera a vez.', () => { vel(1); R.entrada(2, 0, true); }],
  [71000, 'O mestre foi desligado. Em 2 s, todos os módulos desligam as saídas por conta própria.', () => { R.mestre.on = false; }],
  [77000, 'Fim da demonstração. Agora é com você: aperte as entradas, mude a chave DIP, provoque um defeito.', () => { R.mestre.on = true; }],
];
$('demo').onclick = () => { demo = { t: 0, k: 0 }; paused = false; };
/* ---- tempo ---- */
function advance(dt) {
  if (demo) { while (demo && demo.k < DEMO.length && demo.t >= DEMO[demo.k][0]) { const [, s, f] = DEMO[demo.k++]; say(s); f(); sync(); } demo.t += dt; if (demo.k >= DEMO.length) demo = null; }
  const end = R.cyc + dt * speed * MS, t0 = performance.now(); while (R.cyc < end) { R.run(Math.min(end, R.cyc + 2 * MS)); if (performance.now() - t0 > 40) break; }
}
let last = 0;
function frame(t) { const dt = Math.min(50, t - last); last = t; if (!paused) { now += dt; const a = performance.now(); advance(dt); real = real * 0.95 + 0.05 * (performance.now() - a) / (dt || 16); } draw(); requestAnimationFrame(frame); }
/* ---- desenho ---- */
const css = (v) => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
function tela(id) { const cv = $(id), W = cv.clientWidth, H = cv.clientHeight, d = devicePixelRatio || 1; if (!W) return null; if (cv.width !== Math.round(W * d) || cv.height !== Math.round(H * d)) { cv.width = Math.round(W * d); cv.height = Math.round(H * d); } const g = cv.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, W, H); return { cv, g, W, H }; }
/* Em tempo real passam dezenas de mensagens por segundo: mostra uma por vez, por 0,7 s */
function escolhe() {
  const q = R.quadros[R.quadros.length - 1]; if (!q) { show = null; return; }
  if (speed < 0.05) { if (show !== q) { show = q; showT = now; } } else if (!show || !R.quadros.includes(show) && now - showT > 700 || now - showT > 700 && q !== show) { let c = q; if (show && speed === 1) { const i = R.quadros.indexOf(show); if (i >= 0 && show.quem === 'mestre' && R.quadros[i + 1]) c = R.quadros[i + 1]; } show = c; showT = now; }
}
function andamento() { if (!show) return 1; const p = (R.cyc - show.t) / (show.fim - show.t); return speed < 0.05 ? Math.min(1, Math.max(0, p)) : Math.min(1, (now - showT) / 450); }
const idx = (q) => q.quem === 'mestre' ? -1 : R.mod.indexOf(q.quem);
function destino(q) { if (q.tipo === 'can') return q.id < 0x180 ? q.id & 63 : 0; return q.quem === 'mestre' ? q.bytes[0] : 0; }
function fio() {
  const s = tela('fio'); if (!s) return; const { g, W, H } = s, y = 62, X = [1 / 6, 3 / 6, 5 / 6].map((f) => f * W), xm = W / 3; g.lineCap = 'round';
  const ink = css('--ink2'), line = (a, b, c, d, w, col) => { g.strokeStyle = col; g.lineWidth = w; g.beginPath(); g.moveTo(a, b); g.lineTo(c, d); g.stroke(); };
  for (const o of [-3, 3]) { line(xm + o, 0, xm + o, y + o, 2, ink); line(X[0] - 30, y + o, X[2] + 30, y + o, 2, ink); X.forEach((x, k) => { if (R.mod[k].world.cable) line(x + o, y + o, x + o, H, 2, ink); else line(x + o, y + 26, x + o + 8, H, 2, ink); }); }
  g.fillStyle = ink; g.font = '12px system-ui'; g.textAlign = 'left'; g.fillText(R.can ? 'par CAN' : 'par RS-485', X[0] - 30, y - 12); if (R.short) { g.fillStyle = css('--bad'); g.fillText('curto entre os fios', X[2] - 80, y - 12); g.fillRect(X[2] + 8, y - 5, 5, 10); }
  $('mods').querySelectorAll('.mod').forEach((c) => { c.classList.remove('fala', 'ouve'); }); const tags = ['', '', ''];
  if (show && (speed < 0.05 || now - showT < 700)) {
    const p = andamento(), de = idx(show), col = css(de < 0 ? '--s1' : '--s2'), sx = de < 0 ? xm : X[de], para = destino(show), mal = show.falhou || R.short;
    const pt = (kx, ky, f) => { /* caminho: origem, tronco, destino */ const a = [[sx, de < 0 ? 0 : H], [sx, y], [kx, y], [kx, ky]], L = []; let T = 0; for (let i = 1; i < 4; i++) { const l = Math.hypot(a[i][0] - a[i - 1][0], a[i][1] - a[i - 1][1]); L.push(l); T += l; } let r = f * T; for (let i = 0; i < 3; i++) { if (r <= L[i] || i === 2) { const u = L[i] ? Math.min(1, r / L[i]) : 1; return [a[i][0] + (a[i + 1][0] - a[i][0]) * u, a[i][1] + (a[i + 1][1] - a[i][1]) * u]; } r -= L[i]; } };
    const alvo = []; if (de >= 0 && R.mestre.on) alvo.push([xm, 0]); X.forEach((x, k) => { if (k !== de && R.mod[k].world.cable && R.mod[k].powered) alvo.push([x, H]); });
    g.globalAlpha = 0.45; for (const [ax, ay] of alvo) { g.strokeStyle = col; g.lineWidth = 9; g.beginPath(); for (let f = 0; f <= p + 1e-6; f += 0.02) { const q = pt(ax, ay, f); if (f) g.lineTo(...q); else g.moveTo(...q); } g.stroke(); } g.globalAlpha = 1;
    for (const [ax, ay] of alvo) { const q = pt(ax, ay, p); g.fillStyle = mal ? css('--bad') : col; g.beginPath(); g.arc(q[0], q[1], 7, 0, 7); g.fill(); g.strokeStyle = css('--plane'); g.lineWidth = 2; g.stroke(); }
    g.fillStyle = css('--ink'); g.font = '600 13.5px system-ui'; g.textAlign = 'left'; const txt = (de < 0 ? 'Mestre: ' : 'Módulo ' + R.mod[de].addr() + ': ') + show.texto + (show.falhou ? ' (não chegou)' : ''), tx = Math.max(4, Math.min(xm + 14, W - g.measureText(txt).width - 6)); g.fillStyle = css('--plane'); g.fillRect(tx - 4, 12, g.measureText(txt).width + 8, 20); g.fillStyle = css('--ink'); g.fillText(txt, tx, 27);
    R.mod.forEach((m, k) => { if (k === de) { tags[k] = show.tipo === 485 && show.bytes[0] !== m.addr() ? '' : 'falando'; $('m' + k).classList.add('fala'); } else if (p > 0.95 && m.world.cable && m.powered && !R.short) { if (de < 0 && para === m.addr()) { tags[k] = 'é para mim'; $('m' + k).classList.add('ouve'); } else tags[k] = show.tipo === 'can' && de >= 0 ? 'confirmo' : 'não é comigo'; } });
    if (de >= 0) $('m' + de).querySelector('.tag').textContent = 'falando';
  }
  tags.forEach((t, k) => { const e = $('m' + k).querySelector('.tag'), v = !R.mod[k].powered ? 'apagado' : !R.mod[k].world.cable ? 'fora da rede' : t; if (e.textContent !== v) e.textContent = v; });
}
function lupa() {
  const s = tela('lupa'); if (!s || !show) return; const { g, W } = s, q = show, n = q.bits.length, L = 46, x = (k) => L + k * (W - L - 8) / n, can = q.tipo === 'can', col = css(q.quem === 'mestre' ? '--s1' : '--s2'), p = speed < 0.05 ? andamento() : 1, lim = Math.ceil(n * p);
  const nv = can ? (b) => b ? [2.5, 2.5] : [3.5, 1.5] : (b) => b ? [3.5, 1.5] : [1.5, 3.5], y = (v) => 14 + (4 - v) * 26;
  g.font = '12px system-ui'; g.fillStyle = css('--ink2'); g.textAlign = 'left'; g.fillText(can ? 'CANH' : 'fio A', 0, y(3.5) + 4); g.fillText(can ? 'CANL' : 'fio B', 0, y(1.5) + 4);
  if (!can) for (let k = 0; k < q.bytes.length; k++) { const a = x(k * 11), b = x(k * 11 + 11); g.strokeStyle = css('--grid'); g.lineWidth = 1; g.beginPath(); g.moveTo(a, 8); g.lineTo(a, 112); g.stroke(); if (k * 11 < lim && (b - a > 17 || k % 2 === 0)) { g.fillStyle = css('--ink'); g.textAlign = 'center'; g.fillText(q.bytes[k].toString(16).toUpperCase().padStart(2, '0'), (a + b) / 2, 126); } }
  for (const w of [0, 1]) { g.strokeStyle = w ? css('--ink2') : col; g.lineWidth = w ? 1.5 : 2; g.beginPath(); for (let k = 0; k < lim; k++) { const v = y(nv(q.bits[k])[w]); if (k) g.lineTo(x(k), v); else g.moveTo(x(k), v); g.lineTo(x(k + 1), v); } g.stroke(); }
  g.fillStyle = css('--ink2'); g.textAlign = 'left'; const r = can ? 'identificador ' + q.id.toString(16).toUpperCase() + ', ' + q.d.length + ' bytes: ' + hex(q.d) : q.bytes.length > 3 ? 'endereço ' + q.bytes[0] + ', função ' + (q.bytes[1] & 127) + (q.bytes[1] & 128 ? ' recusada' : '') + ', dados, e os 2 últimos bytes são o CRC' : ''; g.fillText(r, L, 145);
  $('lt').textContent = (q.quem === 'mestre' ? 'mestre' : 'módulo ' + q.quem.addr()) + ', ' + q.texto; $('ls').textContent = n + ' bits em ' + br((q.fim - q.t) / MS, 2) + ' ms. ' + (can ? 'Fios afastados valem 0; juntos valem 1.' : 'Fio A acima do B vale 1; abaixo vale 0.');
}
function linhas() {
  const s = tela('tempo'); if (!s) return; const { cv, g, W } = s, L = 74, x1 = Math.max(10, R.ms / 1000), x0 = x1 - 10, x = (t) => L + (t - x0) / 10 * (W - L - 8), m = R.mod[sel], H = m.history, h = 19;
  const rows = [['Mestre', '--s1', 0], ['Módulo 1', '--s2', 1], ['Módulo 2', '--s2', 2], ['Módulo 3', '--s2', 3], ...[0, 1, 2, 3].map((k) => ['Entrada E' + (k + 1), '--s3', k, 'fw']), ...[0, 1, 2, 3].map((k) => ['Saída S' + (k + 1), '--s3', k, 'on'])]; g.font = '12px system-ui';
  rows.forEach(([n, c, k, f], i) => { const y = 4 + i * h; g.fillStyle = css('--ink2'); g.textAlign = 'left'; g.fillText(n, 0, y + 12); g.strokeStyle = css('--grid'); g.lineWidth = 1; g.beginPath(); g.moveTo(L, y + 15); g.lineTo(W - 8, y + 15); g.stroke(); g.fillStyle = css(c); const D = f ? H : R.bus, on = (d) => f ? d[f] >> k & 1 : d.w >> k & 1; let a = null; for (let j = Math.max(0, D.length - 1001); j < D.length; j++) { const d = D[j]; if (d.t < x0) continue; if (on(d)) { if (a == null) a = d.t - 0.01; } else if (a != null) { g.fillRect(x(a), y + 2, Math.max(1, x(d.t - 0.01) - x(a)), 11); a = null; } } if (a != null) g.fillRect(Math.max(L, x(a)), y + 2, x(Math.min(x1, R.ms / 1000)) - Math.max(L, x(a)), 11); });
  g.fillStyle = css('--ink2'); g.textAlign = 'center'; for (let t = Math.ceil(x0 / 2) * 2; t <= x1; t += 2) g.fillText(t + ' s', Math.min(x(t), W - 16), 248);
  const tip = cv.nextElementSibling; if (cv.mx != null && cv.mx > L && H.length) { const t = x0 + (cv.mx - L) / (W - L - 8) * 10, d = H.reduce((a, b) => Math.abs(b.t - t) < Math.abs(a.t - t) ? b : a); g.strokeStyle = css('--ink2'); g.beginPath(); g.moveTo(cv.mx, 4); g.lineTo(cv.mx, 232); g.stroke(); tip.style.display = 'block'; tip.textContent = br(d.t, 2) + ' s, entradas ' + bin(d.fw, 4) + ', saídas ' + bin(d.on, 4) + ', ' + br(d.vin, 1) + ' V, ' + br(d.i, 2) + ' A'; tip.style.left = Math.max(0, Math.min(cv.mx + 10, W - tip.offsetWidth - 4)) + 'px'; tip.style.top = '6px'; } else tip.style.display = 'none';
}
$('tempo').onpointermove = (e) => { $('tempo').mx = e.offsetX; }; $('tempo').onpointerleave = () => { $('tempo').mx = null; };
let frames = 0;
function draw() {
  frames++; escolhe(); fio();
  R.mod.forEach((m, k) => { const c = $('m' + k); c.querySelectorAll('.led').forEach((l, i) => l.classList.toggle('on', m.powered && !!(m.leds >> i & 1))); c.querySelectorAll('.lamp').forEach((l, i) => l.classList.toggle('on', !!m.drv.on[i])); });
  if (frames % 4) return; lupa(); linhas(); if (R.mestre.regra) sync();
  R.mod.forEach((m, k) => { $('m' + k).querySelector('.vin').textContent = br(m.board.v, 1) + ' V'; const v = R.mestre.visto[k + 1], e = $('mt').children[k].lastChild, n = v && v.vin != null ? br(v.vin, 1) + ' V, entradas ' + [0, 1, 2, 3].filter((i) => v.di >> i & 1).map((i) => 'E' + (i + 1)).join(' ') + (v.di ? '' : 'desligadas') + (v.flags ? '. Aviso: ' + FLAGS.filter((f, i) => v.flags >> i & 1).map((f) => f[1]).join(', ') : '') : ''; const t = !R.mestre.on ? 'mestre desligado' : !v ? 'ainda não respondeu' : v.mudo ? 'não responde' : n; if (e.textContent !== t) e.textContent = t; });
  $('lat').textContent = R.latencia ? 'Última: da entrada do módulo ' + R.latencia.de + ' até a saída do módulo ' + R.latencia.para + ', ' + br(R.latencia.ms, 0) + ' ms.' : '';
  if ($('ser').textContent !== ser) { $('ser').textContent = ser.replace(/\r/g, ''); $('ser').scrollTop = 1e9; }
  if (frames % 60 === 0) { $('perf').textContent = 'Instruções executadas: ' + Math.round(R.mod.reduce((a, m) => a + m.instructions, 0) / 1e6) + ' milhões. Mensagens respondidas: ' + R.mestre.ok + ', perdidas: ' + R.mestre.perdidas + '. Uso do seu computador: ' + Math.round(real * 100) + ' %.'; if (document.querySelector('details').open) $('tab').innerHTML = '<table><tr><th>Tempo (s)</th><th>Entradas</th><th>Saídas</th><th>Tensão (V)</th><th>Corrente (A)</th></tr>' + R.mod[sel].history.filter((q, k) => k % 50 === 0).slice(-20).map((q) => '<tr><td>' + [br(q.t, 1), bin(q.fw, 4), bin(q.on, 4), br(q.vin, 2), br(q.i, 2)].join('</td><td>') + '</td></tr>').join('') + '</table>'; }
}
boot(); requestAnimationFrame(frame);
