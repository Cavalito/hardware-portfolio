const $ = (id) => document.getElementById(id), T0 = 'transparent';
let R, speed = 1, paused = false, demo = null, ser = '', sel = 0, jan = 400, show = null, showT = 0, now = 0, ritmo = 1, frames = 0, giro = [0, 0];
const el = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
const cola = (id, nodes, cls) => { const p = $(id), fim = p.scrollHeight - p.scrollTop - p.clientHeight < 40, d = el('div', cls); d.append(...nodes); p.append(d); while (p.childElementCount > 200) p.firstChild.remove(); if (fim) p.scrollTop = 1e9; };
const say = (s) => { $('cap').textContent = s; }, press = (b, on) => b.setAttribute('aria-pressed', !!on);
const css = (v) => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
const PROB = [['', 'Nenhum'], ['encoder', 'Cabo do encoder solto'], ['ima', 'Ímã do eixo solto'], ['cabo', 'Cabo CAN solto'], ['nfault', 'Driver avisa falha'], ['curto', 'Curto entre fases A e B'], ['medida', 'Medida de corrente errada'], ['baixa', 'Fonte caiu para 8 V'], ['sem', 'Sem alimentação'], ['quente', 'Placa a 105 °C'], ['semfreio', 'Sem resistor de freio'], ['cristal', 'Cristal parado']];
const CARGA = [['', 'Sem carga'], ['leve', 'Atrito 0,05 Nm'], ['pesada', 'Atrito 0,2 Nm'], ['volante', 'Volante pesado'], ['empurra', 'Peso puxando 0,1 Nm'], ['travado', 'Eixo travado']];
const MODO = { 2: ['Velocidade', -3500, 3500, 50, 'rpm', 10], 3: ['Posição', -720, 720, 5, 'graus', 16384 / 360], 1: ['Torque', -10, 10, 0.5, 'A', 1000], 4: ['Seguir o outro', 0, 0, 1, '', 0] };
const RODIZIO = 200; /* no tempo real, mostra uma mensagem de comando ou movimento de cada vez */

function problema(k, p) {
  const m = R.mod[k], w = m.w; m.prob = p; Object.assign(w, { encoder: p !== 'encoder', ima: p !== 'ima', cabo: p !== 'cabo', nfault: p === 'nfault', curto: p === 'curto', erroMed: p === 'medida' ? 6 : 0, fonte: p === 'baixa' ? 8 : 24, temp: p === 'quente' ? 105 : 32, resistor: p !== 'semfreio' });
  m.energia(p !== 'sem'); const x = p !== 'cristal'; if (x !== w.cristal) { w.cristal = x; m.aperta(); } sync();
}
function carga(k, c) { const w = R.mod[k].w; R.mod[k].cg = c; Object.assign(w, { tipo: c === 'empurra' ? 'empurra' : 'atrito', carga: { leve: 0.05, pesada: 0.2, empurra: 0.1 }[c] || 0, inercia: c === 'volante' ? 5e-4 : 0, travado: c === 'travado' }); sync(); }
/* valor da tela para o valor da mensagem; a posição é relativa ao ponto em que o motor foi ligado */
function manda(k, x) {
  const c = R.mestre.cmd[k + 1], u = R.ui[k]; Object.assign(u, x); if ('modo' in x) { if (!('val' in x)) u.val = 0; const v = R.mestre.visto[k + 1]; u.zero = v ? v.pos || 0 : 0; } if (x.liga && !c.liga) { const v = R.mestre.visto[k + 1]; u.zero = v ? v.pos || 0 : 0; }
  c.liga = u.liga; c.modo = u.modo; c.limite = u.lim; c.valor = u.modo === 4 ? 2 - k : Math.round(u.val * MODO[u.modo][5]) + (u.modo === 3 ? u.zero : 0); sync();
}
function boot() {
  R = new Rede(BIN); R.ui = [0, 1].map(() => ({ liga: false, modo: 2, val: 1000, lim: 10, zero: 0 })); ser = ''; show = null; for (const id of ['log', 'conv', 'ser']) $(id).textContent = '';
  R.mod.forEach((m, k) => { m.prob = m.cg = ''; m.onLog = (t, c, s) => cola('log', [el('b', '', num(t / 1000, 3) + ' s  '), 'M' + (k + 1) + ' ' + s], c); manda(k, {}); }); R.mod[0].onSerial = (c) => { ser = (ser + c).slice(-3000); };
  let ult = 0; const est = [0, 0].map(() => ''); R.onBus = (t, q) => { if (q.id > 0x280) { const k = R.mod.indexOf(q.quem), e = q.d[0] & 15, f = q.d[2] | q.d[3] << 8, s = ESTADOS[e] + (f ? ': ' + FALHAS.filter((x, i) => f >> i & 1).map((x) => x[1]).join('; ') : ''); if (s !== est[k]) { est[k] = s; cola('log', [el('b', '', num(t / 1000, 3) + ' s  '), 'M' + (k + 1) + ' ' + s], f ? 'bad' : ''); } } const cmd = q.id < 0x180; if (speed === 1 && now - ult < RODIZIO && !(cmd && R.mudou)) return; if (cmd) R.mudou = false; ult = now; const n = q.quem ? 'Módulo ' + (q.id & 63) : 'Mestre'; cola('conv', [el('code', '', num(t / 1000, 3) + '  '), el('b', q.quem ? 'mo' : 'me', n), ': ' + R.texto(q) + '  ', el('code', '', q.id.toString(16).toUpperCase() + ' ' + hex(q.d))]); };
  sync();
}
/* ---- montagem ---- */
for (let k = 0; k < 2; k++) {
  const c = el('div', 'cmd'); c.id = 'c' + k; c.innerHTML = '<h3>Comando para o módulo ' + (k + 1) + '</h3><div class="row"><button class="li"></button><span class="seg mo">' + [2, 3, 1, 4].map((m) => '<button data-v="' + m + '">' + (m === 4 ? 'Seguir M' + (2 - k) : MODO[m][0]) + '</button>').join('') + '</span></div><label class="f"><span class="vt"></span><input type="range" class="vv"></label><label class="f"><span class="lt"></span><input type="range" class="ll" min="1" max="20" step="1"></label><p class="sabe"></p>';
  $('cmds').append(c); const q = (s) => c.querySelector(s);
  q('.li').onclick = () => { const v = R.mestre.visto[k + 1], f = v && v.estado === 4; if (f) R.mestre.cmd[k + 1].limpa = true; manda(k, { liga: f ? false : !R.ui[k].liga }); };
  q('.mo').onclick = (e) => { if (e.target.dataset.v) manda(k, { modo: +e.target.dataset.v }); }; q('.vv').oninput = (e) => manda(k, { val: +e.target.value }); q('.ll').oninput = (e) => manda(k, { lim: +e.target.value });
  const s = el('section', 'mod'); s.id = 'm' + k; const opt = (l) => l.map((p) => '<option value="' + p[0] + '">' + p[1] + '</option>').join('');
  s.innerHTML = '<header><h2>Módulo ' + (k + 1) + ' <span class="tag"></span></h2><div class="leds"><span class="led" style="--c:#4dff7c"><i></i>RUN</span><span class="led" style="--c:#ff5d5d"><i></i>FAULT</span></div></header><div class="corpo"><canvas class="mot" role="img" aria-label="Motor ' + (k + 1) + ' visto de frente"></canvas><div class="num">' + ['Velocidade', 'Ângulo', 'Iq', 'Id', 'VBUS', 'Entrada', 'Torque', 'Freio'].map((n) => '<div><span>' + n + '</span><b></b></div>').join('') + '</div></div><p class="av"></p><div class="l2"><label>Carga no eixo<select class="cg">' + opt(CARGA) + '</select></label><label>Defeito<select class="pb">' + opt(PROB) + '</select></label><label>Placa<button class="rs">RESET</button></label></div>';
  $('mods').append(s); s.querySelector('.cg').onchange = (e) => carga(k, e.target.value); s.querySelector('.pb').onchange = (e) => problema(k, e.target.value); s.querySelector('.rs').onclick = () => { if (!R.mod[k].apagado) R.mod[k].aperta(); };
}
function sync() {
  for (let k = 0; k < 2; k++) {
    const c = $('c' + k), u = R.ui[k], M = MODO[u.modo], q = (s) => c.querySelector(s), v = q('.vv'); v.min = M[1]; v.max = M[2]; v.step = M[3]; v.value = u.val; v.disabled = u.modo === 4; q('.vt').textContent = u.modo === 4 ? 'Copia o movimento do módulo ' + (2 - k) + ', que ouve direto no cabo' : M[0] + ' pedida: '.replace('pedida', u.modo === 1 ? 'pedido' : 'pedida') + num(u.val, u.modo === 1 ? 1 : 0) + ' ' + M[4];
    q('.ll').value = u.lim; q('.lt').textContent = 'Corrente máxima: ' + u.lim + ' A' + (u.lim > 10 ? ' (acima de 10 A, só por até 2 s)' : ''); for (const b of q('.mo').children) press(b, +b.dataset.v === u.modo);
    $('m' + k).querySelector('.cg').value = R.mod[k].cg; $('m' + k).querySelector('.pb').value = R.mod[k].prob;
  }
  R.mudou = true; press($('mon'), R.mestre.on); press($('curto'), R.curto); press($('pause'), paused); for (const [i, v] of [['vel', speed], ['sel', sel], ['jan', jan]]) for (const b of $(i).children) press(b, +b.dataset.v === v);
}
$('vel').onclick = (e) => { if (e.target.dataset.v) { speed = +e.target.dataset.v; sync(); } }; $('sel').onclick = (e) => { if (e.target.dataset.v) { sel = +e.target.dataset.v; sync(); } }; $('jan').onclick = (e) => { if (e.target.dataset.v) { jan = +e.target.dataset.v; sync(); } };
$('mon').onclick = () => { R.mestre.on = !R.mestre.on; sync(); }; $('curto').onclick = () => { R.curto = !R.curto; sync(); }; $('reset').onclick = () => { demo = null; boot(); say('Tudo reiniciado.'); }; $('pause').onclick = () => { paused = !paused; sync(); };
$('env').onclick = () => { const t = $('lin').value.trim(); if (t) { R.mod[0].escreve(t + '\r'); $('lin').value = ''; } }; $('lin').onkeydown = (e) => { if (e.key === 'Enter') $('env').click(); };
/* ---- demonstração: tempos em milissegundos do relógio de quem assiste ---- */
const vel = (v, j) => { speed = v; if (j) jan = j; }, zera = (k) => { R.mestre.cmd[k + 1].limpa = true; manda(k, { liga: false }); };
const DEMO = [
  [0, 'Dois acionamentos no mesmo cabo CAN. As placas partem com a ponte desligada e configuram o driver.', () => { boot(); vel(1, 400); sel = 0; }],
  [3500, 'Primeira ligação: o firmware gira o campo devagar para descobrir a posição dos ímãs em relação ao encoder. Depois grava na flash.', () => { manda(0, { liga: true, modo: 2, val: 0 }); manda(1, { liga: true, modo: 2, val: 0 }); manda(0, { val: 0 }); }],
  [9500, 'Módulo 1 a 1000 rpm. O controle mede as correntes 30 mil vezes por segundo.', () => manda(0, { val: 1000 })],
  [14000, 'O eixo ganhou uma carga. Agora 100 vezes mais lento: as três correntes são senoides, uma atrás da outra, e empurram os ímãs.', () => { carga(0, 'pesada'); vel(0.01, 40); }],
  [23000, 'Tempo real. Com carga, o Iq sobe para manter a velocidade; o Id fica em zero.', () => vel(1, 8000)],
  [28000, 'O módulo 2 passa a seguir o módulo 1. Ele ouve a posição direto do outro, sem o mestre no meio.', () => { carga(0, ''); manda(0, { val: 0 }); }],
  [30000, 'O módulo 2 passa a seguir o módulo 1. Ele ouve a posição direto do outro, sem o mestre no meio.', () => { manda(1, { modo: 4 }); manda(0, { modo: 3 }); }],
  [32500, 'Módulo 1 vai para 270 graus. O módulo 2 acompanha.', () => manda(0, { val: 270 })],
  [36500, 'E volta para 90 graus negativos.', () => manda(0, { val: -90 })],
  [41000, 'Freada com um volante pesado: o motor vira gerador, o VBUS sobe e o resistor de freio queima a energia.', () => { manda(1, { modo: 2, val: 0 }); carga(0, 'volante'); manda(0, { modo: 2, val: 3000 }); }],
  [44500, 'Freando.', () => manda(0, { val: 0 })],
  [48000, 'O cabo do encoder solta com o motor girando. O firmware percebe em menos de meio milissegundo e desliga a ponte.', () => { carga(0, ''); manda(0, { val: 1500 }); }],
  [50500, 'Cabo do encoder solto. A ponte desliga e o motor para por inércia.', () => problema(0, 'encoder')],
  [55000, 'Defeito corrigido. O motor só volta depois de o mestre desligar, limpar a falha e ligar de novo.', () => { problema(0, ''); zera(0); }],
  [57500, 'Religado.', () => manda(0, { liga: true, val: 1000 })],
  [61000, 'O mestre foi desligado. Em 0,2 s os dois módulos param por conta própria.', () => { manda(1, { val: 1000 }); }],
  [63000, 'O mestre foi desligado. Em 0,2 s os dois módulos param por conta própria.', () => { R.mestre.on = false; }],
  [68000, 'Fim. Agora é com você: mude a velocidade, ponha carga, provoque um defeito.', () => { R.mestre.on = true; zera(0); zera(1); }],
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
/* Motor de frente: 12 bobinas em volta, 8 ímãs no rotor */
function motor(k) {
  const m = R.mod[k], s = tela($('m' + k).querySelector('.mot')); if (!s) return; const { g, W, H } = s, r = Math.min(W, H) / 2 - 4, q = m.iFase || [0, 0, 0], cor = ['#5aa6f5', '#ff8d4f', '#23d3b0'], M = 4; g.translate(W / 2, H / 2);
  g.fillStyle = '#2b3b35'; g.beginPath(); g.arc(0, 0, r, 0, 7); g.fill();
  for (let j = 0; j < 12; j++) { /* bobina j: eixo magnético da fase repetido a cada volta elétrica */
    const f = j % 3, a = -(j * PI2 / 12); g.save(); g.rotate(a); const x = Math.min(1, Math.abs(q[f]) / 6); g.fillStyle = '#4c5f57'; g.fillRect(r * 0.62, -r * 0.1, r * 0.3, r * 0.2); g.globalAlpha = 0.18 + 0.82 * x; g.fillStyle = cor[f]; g.fillRect(r * 0.67, -r * 0.155, r * 0.2, r * 0.31); g.globalAlpha = 1; g.fillStyle = '#fff'; g.font = '600 ' + Math.round(r * 0.11) + 'px system-ui'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.translate(r * 0.77, 0); g.rotate(-a); g.fillText('ABC'[f], 0, 0); g.restore();
  }
  g.save(); g.rotate(-m.th); g.fillStyle = '#8a9a93'; g.beginPath(); g.arc(0, 0, r * 0.5, 0, 7); g.fill();
  for (let j = 0; j < 2 * M; j++) { g.fillStyle = j % 2 ? '#e9eeec' : '#d8474a'; g.beginPath(); const a = (j - 0.44) * Math.PI / M, b = (j + 0.44) * Math.PI / M; g.arc(0, 0, r * 0.57, a, b); g.arc(0, 0, r * 0.44, b, a, true); g.fill(); }
  g.fillStyle = '#cfd8d4'; g.beginPath(); g.arc(0, 0, r * 0.16, 0, 7); g.fill(); g.strokeStyle = '#17342b'; g.lineWidth = 3; g.beginPath(); g.moveTo(0, 0); g.lineTo(r * 0.4, 0); g.stroke(); g.restore();
  g.setTransform(1, 0, 0, 1, 0, 0);
}
function fio() {
  const s = tela($('fio')); if (!s) return; const { g, W, H } = s, y = 54, X = [W / 4, 3 * W / 4], xm = W / 2, ink = css('--ink2'); g.lineCap = 'round';
  const lig = (a, b, c, d, w, col) => { g.strokeStyle = col; g.lineWidth = w; g.beginPath(); g.moveTo(a, b); g.lineTo(c, d); g.stroke(); };
  for (const o of [-3, 3]) { lig(xm + o, 0, xm + o, y + o, 2, ink); lig(X[0] - 30, y + o, X[1] + 30, y + o, 2, ink); X.forEach((x, k) => { if (R.mod[k].w.cabo) lig(x + o, y + o, x + o, H, 2, ink); else lig(x + o, y + 24, x + o + 8, H, 2, ink); }); }
  g.fillStyle = ink; g.font = '12px system-ui'; g.fillText('par CAN, 500 kbit/s', X[0] - 30, y - 12); if (R.curto) { g.fillStyle = css('--bad'); g.fillText('curto entre os fios', X[1] - 80, y - 12); g.fillRect(X[1] + 10, y - 5, 5, 10); }
  const ult = R.quadros[R.quadros.length - 1]; if (speed < 0.05) { if (ult && show !== ult) { show = ult; showT = now; } } else if (ult && now - showT > 800) { const de = [null, R.mod[0], R.mod[1]][Math.floor(now / 800) % 3]; show = R.quadros.slice(-12).reverse().find((q) => q.quem === de) || ult; if (R.cyc - show.t > 100 * MS) show = null; showT = now; }
  $('m0').classList.remove('fala'); $('m1').classList.remove('fala'); if (!show) return;
  const p = speed < 0.05 ? Math.min(1, Math.max(0, (R.cyc - show.t) / (show.fim - show.t))) : Math.min(1, (now - showT) / 500), de = R.mod.indexOf(show.quem), col = css(de < 0 ? '--s1' : '--s2'), sx0 = de < 0 ? xm : X[de]; if (de >= 0) $('m' + de).classList.add('fala');
  const alvo = []; if (de >= 0 && R.mestre.on) alvo.push([xm, 0]); X.forEach((x, k) => { if (k !== de && R.mod[k].w.cabo && !R.mod[k].apagado) alvo.push([x, H]); });
  for (const [ax, ay] of alvo) { const a = [[sx0, de < 0 ? 0 : H], [sx0, y], [ax, y], [ax, ay]], L = [0, 1, 2].map((i) => Math.hypot(a[i + 1][0] - a[i][0], a[i + 1][1] - a[i][1])); let r = p * (L[0] + L[1] + L[2]), x = a[0]; g.globalAlpha = 0.45; for (let i = 0; i < 3 && r > 0; i++) { const u = L[i] ? Math.min(1, r / L[i]) : 1; x = [a[i][0] + (a[i + 1][0] - a[i][0]) * u, a[i][1] + (a[i + 1][1] - a[i][1]) * u]; lig(...a[i], ...x, 9, col); r -= L[i]; } g.globalAlpha = 1; g.fillStyle = show.falhou ? css('--bad') : col; g.beginPath(); g.arc(x[0], x[1], 7, 0, 7); g.fill(); }
  g.font = '600 13.5px system-ui'; const t = (de < 0 ? 'Mestre ' : 'Módulo ' + (de + 1) + ': ') + R.texto(show), w = g.measureText(t).width, tx = Math.max(4, Math.min(xm + 14, W - w - 8)); g.fillStyle = css('--plane'); g.fillRect(tx - 4, 8, w + 8, 20); g.fillStyle = css('--ink'); g.fillText(t, tx, 23);
}
const GR = [{ c: ['a', 'b', 'c'], col: ['--s1', '--s2', '--s3'], n: ['A', 'B', 'C'], min: 2, u: ' A', d: 1 }, { c: ['iq', 'id'], col: ['--s1', '--s2'], n: ['Iq', 'Id'], min: 2, u: ' A', d: 1 }, { c: ['rpm'], col: ['--s1'], n: ['velocidade'], min: 100, u: ' rpm', d: 0 }, { c: ['v'], col: ['--s1'], n: ['VBUS'], fixo: [0, 36], u: ' V', d: 1 }];
const passo = (x) => { const p = 10 ** Math.floor(Math.log10(x)), f = x / p; return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * p; };
let mx = null;
function grafico(cv) {
  const s = tela(cv); if (!s) return; const { g, W, H } = s, G = GR[+cv.dataset.g], h = R.mod[sel].hist, L = 44, P = W - L - 6, t1 = Math.max(R.ms, jan), t0 = t1 - jan, B = h.N - 1, ns = Math.min(h.n, Math.min(h.N, jan * 5 + 2)), i0 = h.n - ns; let lo = 0, hi = 0;
  if (G.fixo) [lo, hi] = G.fixo; else { for (const c of G.c) { const v = h[c]; for (let i = i0; i < h.n; i++) { const x = v[i & B]; if (x < lo) lo = x; if (x > hi) hi = x; } } if (hi < G.min) hi = G.min; if (lo > -G.min && (G.c.length > 1 || lo < -1)) lo = -G.min; }
  const st = passo((hi - lo) / 3); if (!G.fixo) { hi = Math.ceil(hi / st) * st; lo = Math.floor(lo / st) * st; } const y = (v) => 6 + (hi - v) / (hi - lo) * (H - 26), x = (t) => L + (t - t0) / jan * P;
  g.font = '12px system-ui'; g.textAlign = 'right'; g.textBaseline = 'middle'; for (let v = Math.ceil(lo / st) * st; v <= hi + 1e-9; v += st) { g.strokeStyle = css(Math.abs(v) < 1e-9 ? '--axis' : '--grid'); g.lineWidth = 1; g.beginPath(); g.moveTo(L, y(v)); g.lineTo(W - 6, y(v)); g.stroke(); g.fillStyle = css('--ink2'); g.fillText(num(v, st < 1 ? 1 : 0), L - 6, y(v)); }
  g.textBaseline = 'alphabetic'; g.textAlign = 'center'; const sg = jan > 1000; for (let k = 0; k <= 4; k++) { const t = -jan + k * jan / 4; g.textAlign = k === 0 ? 'left' : k === 4 ? 'right' : 'center'; g.fillText(k === 4 ? 'agora' : sg ? num(t / 1000, 0) + ' s' : num(t, 0) + ' ms', L + P * k / 4, H - 4); }
  if (G.c[0] === 'v') { g.fillStyle = css('--s2'); let a = null; for (let i = i0; i <= h.n; i++) { const on = i < h.n && h.fr[i & B] > 0; if (on && a == null) a = h.t[i & B]; else if (!on && a != null) { const e = h.t[i - 1 & B]; g.fillRect(Math.max(L, x(a)), H - 26, Math.max(1.5, x(e) - Math.max(L, x(a))), 6); a = null; } } }
  const px = Math.max(1, Math.floor(ns / P / 2)); G.c.forEach((c, j) => { const v = h[c]; g.strokeStyle = css(G.col[j]); g.lineWidth = 2; g.lineJoin = 'round'; g.beginPath(); let ini = true; for (let i = i0; i < h.n; i += px) { const t = h.t[i & B]; if (t < t0) continue; let q = v[i & B]; if (px > 1) { for (let z = 1; z < px && i + z < h.n; z++) { const w = v[i + z & B]; if (Math.abs(w) > Math.abs(q)) q = w; } } const X = x(t), Y = y(q); if (ini) { g.moveTo(X, Y); ini = false; } else g.lineTo(X, Y); } g.stroke(); });
  let tip = cv.nextElementSibling; if (!tip) { tip = el('div', 'tip'); cv.after(tip); } if (mx != null && mx > L && h.n) { const t = t0 + (mx - L) / P * jan; let i = h.n - 1 - Math.round((h.t[h.n - 1 & B] - t) * 5); if (i < i0) i = i0; if (i > h.n - 1) i = h.n - 1; g.strokeStyle = css('--ink2'); g.lineWidth = 1; g.beginPath(); g.moveTo(mx, 4); g.lineTo(mx, H - 20); g.stroke(); tip.style.display = 'block'; tip.textContent = G.c.map((c, j) => G.n[j] + ' ' + num(h[c][i & B], G.d) + G.u).join(', '); tip.style.left = Math.max(0, Math.min(mx + 10, W - tip.offsetWidth - 4)) + 'px'; tip.style.top = cv.offsetTop + 4 + 'px'; } else tip.style.display = 'none';
}
const GC = [...document.querySelectorAll('canvas[data-g]')]; for (const c of GC) { c.onpointermove = (e) => { mx = e.offsetX; }; c.onpointerleave = () => { mx = null; }; }
const poe = (e, t) => { if (e.textContent !== t) e.textContent = t; };
function draw() {
  frames++; motor(0); motor(1); fio(); if (frames % 2) for (const c of GC) grafico(c); if (frames % 6) return;
  R.mod.forEach((m, k) => {
    const s = $('m' + k), v = R.mestre.visto[k + 1], c = $('c' + k), b = s.querySelectorAll('.num b'), novo = v && R.ms - v.t < 400 && R.mestre.on, a = m.th / PI2 * 360; s.querySelectorAll('.led').forEach((l, i) => l.classList.toggle('on', !m.apagado && !!(m.leds >> i & 1)));
    [num(m.w_ * 60 / PI2, 0) + ' rpm', num((a % 360 + 360) % 360, 0) + '°', num(m.iq || 0, 1) + ' A', num(m.id || 0, 1) + ' A', num(m.vbus, 1) + ' V', num(Math.max(0, m.iFonte), 1) + ' A', num(m.torque * 1000, 0) + ' mNm', m.freio ? (m.w.resistor ? 'ligado' : 'sem resistor') : 'desligado'].forEach((t, i) => poe(b[i], t.replace(/^-0(,0)? /, '0$1 ')));
    poe(s.querySelector('.tag'), m.apagado ? 'sem energia' : m.tim.moe ? 'ponte ligada' : 'ponte desligada');
    const f = novo ? v.falhas : 0; poe(s.querySelector('.av'), f ? 'Falha: ' + FALHAS.filter((x, i) => f >> i & 1).map((x) => x[1]).join('; ') : '');
    poe(c.querySelector('.sabe'), !R.mestre.on ? 'O mestre está desligado.' : !v ? 'Ainda não respondeu.' : !novo ? 'Não responde.' : 'Resposta: ' + ESTADOS[v.estado] + ', ' + (R.ms - v.tm < 100 ? v.rpm + ' rpm, ' : 'sem velocidade, ') + num(v.iq || 0, 1) + ' A, ' + num(v.vbus || 0, 1) + ' V, ' + v.temp + ' °C.' + (v.bits & 128 ? ' Pico de corrente esgotado.' : '') + (v.estado === 4 ? ' Clique em limpar falha e depois em ligar.' : ''));
    const li = c.querySelector('.li'), fa = novo && v.estado === 4; poe(li, fa ? 'Limpar falha' : R.ui[k].liga ? 'Desligar' : 'Ligar'); press(li, R.ui[k].liga && !fa);
  });
  const e = speed * Math.min(1, ritmo); poe($('escala'), paused ? 'pausado em ' + num(R.ms / 1000, 2) + ' s' : 'Relógio da simulação: ' + num(R.ms / 1000, speed < 0.05 ? 4 : 2) + ' s. ' + (ritmo < 0.95 ? 'Seu computador não acompanha: rodando a ' + num(e * 100, 0) + ' % do tempo real.' : speed === 1 ? 'No ritmo do tempo real.' : ''));
  if ($('ser').textContent !== ser) { $('ser').textContent = ser.replace(/\r/g, ''); $('ser').scrollTop = 1e9; }
  if (frames % 60 === 0) $('perf').textContent = 'Instruções executadas: ' + Math.round(R.mod.reduce((a, m) => a + m.instr, 0) / 1e6) + ' milhões. Quadros no cabo: ' + R.total + '. Interrupção de controle mais longa: ' + num(Math.max(...R.mod.map((m) => m.isrMax || 0)) / US, 1) + ' µs de 33,3 µs.' + (R.mod.some((m) => m.avisos.length) ? ' Avisos do modelo: ' + R.mod.flatMap((m) => m.avisos).join('; ') : '');
}
boot(); requestAnimationFrame(frame);
