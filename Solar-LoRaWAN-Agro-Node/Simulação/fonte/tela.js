const $ = (id) => document.getElementById(id), br = (v, n = 1) => v.toFixed(n).replace('.', ',');
const el = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
const cola = (id, nodes, cls) => { const p = $(id), fim = p.scrollHeight - p.scrollTop - p.clientHeight < 40, d = el('div', cls); d.append(...nodes); p.append(d); while (p.childElementCount > 200) p.firstChild.remove(); if (fim) p.scrollTop = 1e9; };
const say = (s) => { $('cap').textContent = s; }, press = (b, on) => b.setAttribute('aria-pressed', !!on), css = (v) => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
const COR = ['--s1', '--s2', '--s3'], hhmm = (t) => { const h = (6 + t / HORA) % 24, m = Math.floor(h * 60 + 1e-6); return String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0'); }, rel = (t) => hhmm(t) + ':' + String(Math.floor(t / S % 60)).padStart(2, '0');
let R, speed = 1, paused = false, demo = null, sel = 0, met = 0, ser, ats, ondas = [], now = 0;
const DEF = [['', 'Nenhum defeito'], ['sonda', 'Sonda de solo desligada'], ['sht', 'Sensor de ar com defeito'], ['solo', 'Sensor capacitivo solto'], ['chuva', 'Contato do pluviômetro preso'], ['antena', 'Antena solta'], ['painel', 'Painel solar coberto']];
const CMD = [['Enviar a cada 5 minutos', { interval_min: 5 }], ['Enviar a cada 15 minutos', { interval_min: 15 }], ['Enviar a cada 60 minutos', { interval_min: 60 }], ['Pedir status', { status: true }], ['Ligar envio confirmado', { confirmed: true }], ['Desligar envio confirmado', { confirmed: false }], ['Desligar a sonda', { modbus_enabled: false }], ['Ligar a sonda', { modbus_enabled: true }], ['Reiniciar o nó', { reboot: true }]];
const MET = [['Solo', '%', 1, (d) => d.soil_moisture_pct ?? d.soil_cap_moisture_pct], ['Ar', '°C', 1, (d) => d.air_temp_c], ['Bateria', 'V', 2, (d) => d.battery_v], ['Chuva', 'mm por envio', 1, (d) => d.rain_mm]];
function boot() {
  R = new Rede(PROG); ser = ['', '', '']; ats = [[], [], []]; ondas = []; $('conv').textContent = ''; $('tempo').value = '0';
  R.onRede = (t, k, c, s) => cola('conv', [el('code', '', rel(t) + '  '), s], c === 'ruim' ? 'ruim' : '');
  R.no.forEach((x, i) => {
    x.onTexto = (s) => { ser[i] = (ser[i] + s).slice(-5000); }; x.onLog = (t, k, c, s) => cola('conv', [el('code', '', rel(t) + '  '), 'Nó ' + k + ': ' + s], c);
    x.onAT = (t, k, d, s) => { const n = [t, d, s]; ats[i].push(n); if (ats[i].length > 150) ats[i].shift(); if (i === sel) linhaAT(n); };
  }); troca();
}
const linhaAT = ([t, d, s]) => cola('at', [el('code', '', rel(t) + '  '), (d === '>' ? 'Processador: ' : 'Módulo LoRa: ') + s]);
function troca() { $('at').textContent = ''; ats[sel].forEach(linhaAT); for (const q of document.querySelectorAll('.qn')) q.textContent = 'nó ' + (sel + 1); sync(); }
/* ---- montagem ---- */
for (let k = 0; k < 3; k++) {
  const c = el('section', 'mod'); c.id = 'n' + k; c.style.setProperty('--c', `var(${COR[k]})`);
  c.innerHTML = '<header><h2>Nó ' + (k + 1) + '</h2><span class="est"></span></header><div class="leds"><span class="led v"><i></i>LED da placa</span><span class="led"><i></i>Sensores</span><span class="led"><i></i>12 V da sonda</span><span class="led"><i></i>Rádio</span><span class="led"><i></i>BLE</span></div><table><thead><tr><th></th><th>No campo</th><th>No servidor</th></tr></thead><tbody>' + ['Solo', 'Ar', 'Bateria', 'Chuva total'].map((n) => '<tr><td>' + n + '</td><td></td><td></td></tr>').join('') + '</tbody></table><div class="row" style="margin-top:10px"><button>Virar a basculada</button><button>BOOT</button><button>Segurar BOOT 10 s</button><button>RESET</button></div><label>Distância até o gateway: <b class="km"></b><input type="range" min="-7" max="15" step="0.25"></label><label>Carga da bateria: <b class="pc"></b><input type="range" min="1" max="100"></label><label>Defeito<select>' + DEF.map((d) => '<option value="' + d[0] + '">' + d[1] + '</option>').join('') + '</select></label>';
  $('mods').append(c); const x = () => R.no[k], [b1, b2, b3, b4] = c.querySelectorAll('button'), [r1, r2] = c.querySelectorAll('input');
  b1.onclick = () => x().bascula(); b2.onclick = () => { x().toque(300); if (x().estado === 'dormindo') say('O nó está dormindo: o BOOT só é lido com ele acordado. Aperte RESET para acordar.'); }; b3.onclick = () => x().toque(10400); b4.onclick = () => x().reset();
  r1.oninput = () => { x().km = 2 ** (r1.value / 2.5); }; r2.oninput = () => { x().soc = r2.value / 100; };
  c.querySelector('select').onchange = (e) => defeito(k, e.target.value);
  const tr = el('tr'); tr.innerHTML = '<td><span class="dot" style="background:var(' + COR[k] + ')"></span>Nó ' + (k + 1) + '</td><td></td><td></td><td></td><td></td><td></td>'; $('srv').append(tr);
}
CMD.forEach((c, i) => { const o = el('option', '', c[0]); o.value = i; $('ccmd').append(o); }); MET.forEach((m, i) => { const b = el('button', '', m[0]); b.dataset.v = i; $('met').append(b); });
$('leg').innerHTML = [1, 2, 3].map((n) => '<span><i style="background:var(' + COR[n - 1] + ')"></i>Nó ' + n + '</span>').join('');
function defeito(k, d) { const x = R.no[k]; for (const f in x.falha) x.falha[f] = f === d; x.fio(d === 'chuva' ? 0 : 1); $('n' + k).querySelector('select').value = d; }
function clima(v) { $('tempo').value = v; R.setChuva(v === 'n' ? 0 : +v); if (v === 'n') R.nuvem = 1; }
function manda(k, i) { R.pede(k, CMD[i][1], CMD[i][0].toLowerCase()); }
function pula(k, antes = 1) { const t = Math.min(...R.no.filter((x, i) => k == null || i === k).map((x) => x.tDesp)); if (t < INF) R.run(Math.max(R.t, t - antes * S)); else R.run(R.t + 60 * S); }
function sync() { press($('pause'), paused); press($('gw'), R.gateway); $('gw').textContent = R.gateway ? 'Gateway ligado' : 'Gateway desligado'; for (const [id, v] of [['vel', speed], ['sel', sel], ['met', met]]) for (const b of $(id).children) press(b, +b.dataset.v === v); R.no.forEach((x, k) => { $('n' + k).querySelector('select').value = Object.keys(x.falha).find((f) => x.falha[f]) || ''; }); }
$('vel').onclick = (e) => { if (e.target.dataset.v) { speed = +e.target.dataset.v; sync(); } }; $('sel').onclick = (e) => { if (e.target.dataset.v) { sel = +e.target.dataset.v; troca(); } }; $('met').onclick = (e) => { if (e.target.dataset.v) { met = +e.target.dataset.v; sync(); } };
$('pula').onclick = () => { speed = 1; pula(); sync(); }; $('tempo').onchange = (e) => clima(e.target.value); $('gw').onclick = () => { R.gateway = !R.gateway; sync(); }; $('pause').onclick = () => { paused = !paused; sync(); }; $('reset').onclick = () => { demo = null; speed = 1; boot(); say('Tudo reiniciado.'); };
$('cenv').onclick = () => manda(+$('cno').value, +$('ccmd').value);
$('con').onsubmit = (e) => { e.preventDefault(); const i = $('con').querySelector('input'), x = R.no[sel]; if (x.c.on) x.digita(i.value); else ser[sel] += '\n[o nó está dormindo: aperte RESET para acordar]\n'; i.value = ''; };
/* ---- demonstração: tempos em milissegundos de quem assiste ---- */
const DEMO = [
  [0, 'Três placas iguais, em três pontos da fazenda. Cada uma liga, cria a própria chave e prepara o rádio.', () => { speed = 1; boot(); }],
  [4500, 'Cada nó pede para entrar na rede. O gateway ouve, o servidor confere a chave e responde: pode entrar.', () => {}],
  [12000, 'Já dentro da rede, cada um manda um status e a primeira leitura.', () => {}],
  [20000, 'Tempo acelerado. O nó fica 3 minutos acordado para ser configurado pelo celular, depois dorme.', () => { speed = 60; }],
  [25000, 'O nó 1 acorda sozinho: liga os sensores, mede, transmite e volta a dormir em menos de 5 segundos.', () => { pula(0); speed = 1; }],
  [33000, 'Começou a chover forte. Cada virada da canequinha acorda o nó por um instante, só para contar.', () => { clima('40'); speed = 10; }],
  [41000, 'No envio seguinte, a chuva somada vai junto. Compare “No campo” com “No servidor”.', () => { pula(0); speed = 1; }],
  [49000, 'O servidor quer o nó 2 falando a cada 5 minutos. A ordem espera na fila até ele acordar e falar.', () => { manda(2, 0); pula(1); }],
  [58000, 'O gateway caiu. Os nós continuam medindo e contando, mas ninguém ouve.', () => { R.gateway = false; pula(2); }],
  [66000, 'Gateway de volta. Agora a sonda do nó 3 foi desligada: ele avisa e manda o resto.', () => { R.gateway = true; defeito(2, 'sonda'); pula(2); }],
  [75000, 'O sol voltou. Um dia inteiro em 24 segundos: o painel carrega de dia e a bateria segura a noite.', () => { defeito(2, ''); clima('0'); speed = 3600; }],
  [99000, 'Fim da demonstração. Agora é com você: afaste um nó, descarregue a bateria, faça chover, mande ordens.', () => { speed = 1; }],
];
$('demo').onclick = () => { demo = { t: 0, k: 0 }; paused = false; };
/* ---- desenhos ---- */
const ctx = (id) => { const c = $(id), d = devicePixelRatio || 1, w = c.clientWidth, h = c.clientHeight; if (c.width !== Math.round(w * d) || c.height !== Math.round(h * d)) { c.width = Math.round(w * d); c.height = Math.round(h * d); } const g = c.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, w, h); g.font = '12.5px system-ui,"Segoe UI",sans-serif'; return [g, w, h]; };
const mix = (a, b, f) => 'rgb(' + a.map((v, i) => Math.round(v + (b[i] - v) * f)).join() + ')';
function mapa() {
  const [g, w, h] = ctx('mapa'), hr = R.hora(), dia = Math.max(0, Math.min(1, Math.sin((hr - 5.5) / 13 * Math.PI) * 2.2)), nu = R.nuvem, small = w < 620;
  const ceu = g.createLinearGradient(0, 0, 0, h * .42); ceu.addColorStop(0, mix([14, 22, 48], nu ? [120, 134, 148] : [92, 160, 220], dia)); ceu.addColorStop(1, mix([32, 40, 70], nu ? [170, 180, 188] : [190, 220, 240], dia)); g.fillStyle = ceu; g.fillRect(0, 0, w, h);
  const ch = h * .3; g.fillStyle = mix([20, 34, 26], [86, 132, 74], dia); g.beginPath(); g.moveTo(0, h); g.lineTo(0, ch + 10); g.quadraticCurveTo(w * .3, ch - 16, w * .6, ch + 6); g.quadraticCurveTo(w * .85, ch + 16, w, ch - 4); g.lineTo(w, h); g.fill();
  g.strokeStyle = mix([28, 46, 34], [74, 116, 62], dia); g.lineWidth = 2; for (let i = 0; i < 7; i++) { const y = ch + 22 + (h - ch) * (i / 7) ** 1.3; g.beginPath(); g.moveTo(0, y); g.quadraticCurveTo(w / 2, y - 10, w, y + 4); g.stroke(); }
  if (hr > 5.6 && hr < 18.4) { const f = (hr - 6) / 12; g.globalAlpha = nu ? .35 : 1; g.fillStyle = '#ffd34d'; g.beginPath(); g.arc(w * (.06 + .5 * f), h * .26 - Math.sin(f * Math.PI) * h * .15, 13, 0, 7); g.fill(); g.globalAlpha = 1; }
  if (R.chuva) { g.strokeStyle = 'rgba(200,225,245,.55)'; g.lineWidth = 1.2; g.beginPath(); for (let i = 0; i < R.chuva * 4; i++) { const x = (i * 97.3 + now * .03) % w, y = (i * 53.7 + now * .45 * (1 + i % 3 * .2)) % h; g.moveTo(x, y); g.lineTo(x - 2, y + 11); } g.stroke(); }
  const gx = w * (small ? .74 : .78), gy = h * .34, sx = w - (small ? 34 : 62), pos = R.no.map((x, k) => [Math.max(30, gx - 30 - Math.min(1, Math.log2(1 + x.km) / Math.log2(65)) * (gx - 70)), h * (.5 + .2 * k)]);
  const txt = (s, x, y, a = 'center', c = '#fff') => { g.textAlign = a; g.lineWidth = 3; g.strokeStyle = 'rgba(0,0,0,.55)'; g.lineJoin = 'round'; g.strokeText(s, x, y); g.fillStyle = c; g.fillText(s, x, y); };
  /* gateway e servidor */
  g.strokeStyle = '#dfe6ea'; g.lineWidth = 3; g.beginPath(); g.moveTo(gx - 13, h * .82); g.lineTo(gx, gy); g.lineTo(gx + 13, h * .82); g.moveTo(gx - 9, h * .66); g.lineTo(gx + 9, h * .66); g.moveTo(gx - 5, h * .5); g.lineTo(gx + 5, h * .5); g.stroke(); g.fillStyle = R.gateway ? '#4dff7c' : '#dc3c3d'; g.beginPath(); g.arc(gx, gy, 6, 0, 7); g.fill(); txt(R.gateway ? 'Gateway' : 'Gateway desligado', gx, h * .82 + 18);
  g.setLineDash([4, 5]); g.strokeStyle = 'rgba(255,255,255,.6)'; g.lineWidth = 1.5; g.beginPath(); g.moveTo(gx + 14, h * .6); g.lineTo(sx - 18, h * .6); g.stroke(); g.setLineDash([]); g.fillStyle = '#22303a'; g.fillRect(sx - 17, h * .46, 34, 58); g.fillStyle = '#5b7383'; for (let i = 0; i < 4; i++) g.fillRect(sx - 12, h * .46 + 7 + i * 13, 24, 5); txt('Servidor', sx, h * .46 + 76);
  /* ondas */
  for (const a of R.ondas) if (!a.visto) { a.visto = now; if (R.t - a.fim < 3 * S * speed) ondas.push(a); } ondas = ondas.filter((a) => now - a.visto < 1900); let n = 0;
  for (const a of ondas) {
    const [x, y] = pos[a.no.k - 1], f = Math.min(1, (now - a.visto) / 1500), [x0, y0, x1, y1] = a.desce ? [gx, gy, x, y - 24] : [x, y - 24, gx, gy], cor = a.desce ? '#ffd34d' : a.ok === false ? '#ff6b6b' : '#fff', lim = !a.desce && a.ok === false && a.motivo === 'sinal fraco demais' ? .6 : 1;
    g.strokeStyle = cor; g.lineWidth = 2; for (let i = 0; i < 3; i++) { const r = ((f * 2 + i / 3) % 1) * 46; g.globalAlpha = (1 - r / 46) * (1 - f * .5); g.beginPath(); g.arc(x0, y0, r, 0, 7); g.stroke(); } g.globalAlpha = 1;
    const p = Math.min(lim, f * 1.2), px = x0 + (x1 - x0) * p, py = y0 + (y1 - y0) * p; g.setLineDash([3, 5]); g.globalAlpha = .7; g.beginPath(); g.moveTo(x0, y0); g.lineTo(px, py); g.stroke(); g.setLineDash([]); g.globalAlpha = 1; g.fillStyle = cor; g.beginPath(); g.arc(px, py, 6, 0, 7); g.fill();
    const s = a.desce ? a.texto : a.ok === false ? 'perdida: ' + a.motivo : a.tipo === 'join' ? 'quero entrar' : a.porta === 3 ? 'status' : 'leitura'; if (n < 5) txt(s, Math.max(70, Math.min(w - 80, px)), py - 11 - (a.desce ? 0 : 1), 'center', cor); n++;
  }
  /* nós */
  R.no.forEach((x, k) => {
    const [px, py] = pos[k], on = x.c.on || x.partindo; g.strokeStyle = '#d6dde0'; g.lineWidth = 3; g.beginPath(); g.moveTo(px, py + 16); g.lineTo(px, py - 22); g.stroke(); g.fillStyle = '#1d3f8a'; g.save(); g.translate(px - 11, py - 16); g.rotate(-.5); g.fillRect(-10, -4, 20, 8); g.restore();
    g.fillStyle = css(COR[k]); g.beginPath(); g.roundRect(px - 9, py - 8, 18, 18, 3); g.fill(); g.strokeStyle = on ? '#ffe27a' : 'rgba(0,0,0,.35)'; g.lineWidth = on ? 3 : 1; g.stroke(); txt('Nó ' + (k + 1) + ' · ' + br(x.km) + ' km' + (small ? '' : ' · ' + ESTADO(x)), px + 15, py + 8, 'left');
  });
  txt('Dia ' + (1 + Math.floor((6 + R.t / HORA) / 24)) + ', ' + rel(R.t), w - 10, 20, 'right');
}
const ESTADO = (x) => x.estado === 'dormindo' ? 'dormindo' : x.estado === 'sem bateria' ? 'sem bateria' : x.partindo ? 'ligando' : x.rak.tx ? 'transmitindo' : x.v12() || x.sens() ? 'medindo' : x.c.on ? 'acordado' : 'desligado';
function eixos(g, w, h, y0, y1, casas, un) { const L = 46, B = h - 22, T = 10; g.strokeStyle = css('--grid'); g.fillStyle = css('--ink2'); g.lineWidth = 1; g.textAlign = 'right'; const passo = [.02, .05, .1, .2, .5, 1, 2, 5, 10, 20, 50, 100].find((p) => (y1 - y0) / p <= 5) || 200, Y = (v) => B - (v - y0) / (y1 - y0) * (B - T); for (let v = Math.ceil(y0 / passo - 1e-9) * passo; v <= y1 + 1e-9; v += passo) { g.beginPath(); g.moveTo(L, Y(v)); g.lineTo(w - 8, Y(v)); g.stroke(); g.fillText(br(v, passo < .1 ? 2 : passo < 1 ? 1 : 0), L - 7, Y(v) + 4); } return [L, B, T, Y]; }
const hov = {}; for (const id of ['g24', 'gc']) { const c = $(id); c.onpointermove = (e) => { hov[id] = e.offsetX; }; c.onpointerleave = () => { hov[id] = null; c.nextElementSibling.style.display = 'none'; }; }
const dica = (id, x, w, linhas) => { const t = $(id).nextElementSibling; t.replaceChildren(...linhas.map((l) => el('div', '', l))); t.style.display = 'block'; t.style.top = '8px'; t.style.left = (x > w / 2 ? x - t.offsetWidth - 10 : x + 10) + 'px'; };
function g24() {
  const [g, w, h] = ctx('g24'), M = MET[met], t1 = Math.max(24, R.t / HORA), t0 = t1 - 24, D = [1, 2, 3].map((k) => R.srv[k].hist.filter((q) => q.t >= t0 && M[3](q) != null)), V = D.flat().map(M[3]);
  if (!V.length) { g.fillStyle = css('--ink2'); g.textAlign = 'center'; g.fillText('Nenhuma leitura desta medida chegou ainda', w / 2, h / 2); return; }
  let a = met === 3 ? 0 : Math.min(...V), b = Math.max(...V), m = Math.max((b - a) * .12, [2, 1, .05, .5][met]); if (met !== 3) a -= m; b += m; const [L, B, T, Y] = eixos(g, w, h, a, b), X = (t) => L + (t - t0) / 24 * (w - 8 - L);
  g.textAlign = 'center'; g.fillStyle = css('--ink2'); for (let q = Math.ceil(t0 / 4) * 4; q <= t1; q += 4) if (X(q) > L + 12 && X(q) < w - 24) g.fillText(hhmm(q * HORA), X(q), h - 5); g.textAlign = 'left'; g.fillText(M[1], L + 4, T + 4);
  D.forEach((d, k) => { g.strokeStyle = g.fillStyle = css(COR[k]); g.lineWidth = 2; g.lineJoin = 'round'; g.beginPath(); d.forEach((q, i) => { const x = X(q.t), y = Y(M[3](q)); if (i && q.t - d[i - 1].t < 1.6) g.lineTo(x, y); else g.moveTo(x, y); }); g.stroke(); const u = d[d.length - 1]; if (u) { g.beginPath(); g.arc(X(u.t), Y(M[3](u)), 4, 0, 7); g.fill(); } });
  if (hov.g24 > L) { const t = t0 + (hov.g24 - L) / (w - 8 - L) * 24; g.strokeStyle = css('--axis'); g.lineWidth = 1; g.beginPath(); g.moveTo(hov.g24, T); g.lineTo(hov.g24, B); g.stroke(); const l = [hhmm(t * HORA)]; D.forEach((d, k) => { let p = null; for (const q of d) if (!p || Math.abs(q.t - t) < Math.abs(p.t - t)) p = q; if (p && Math.abs(p.t - t) < 1) l.push('Nó ' + (k + 1) + ': ' + br(M[3](p), M[2]) + ' ' + M[1]); }); dica('g24', hov.g24, w, l); }
}
function gc() {
  const x = R.no[sel], [g, w, h] = ctx('gc'); const vivo = x.c.on && x.ciclo.length > 3 || !x.ultimo.length, C = vivo ? x.ciclo : x.ultimo; if (!C.length) return; const t1 = C[C.length - 1][1]; let t0 = C[0][0]; if (t1 - t0 > 20 * S) t0 = Math.max(t0, t1 - 20 * S); const dur = Math.max(5 * S, t1 - t0), [L, B, T, Y] = eixos(g, w, h, 0, 170), X = (t) => L + (t - t0) / dur * (w - 8 - L);
  g.fillStyle = css('--ink2'); g.textAlign = 'center'; for (let s = 0; s <= dur / S; s += dur > 10 * S ? 2 : 1) if (X(t0 + s * S) < w - 20) g.fillText(s + ' s', X(t0 + s * S), h - 5);
  const V = C.filter((q) => q[1] > t0); g.beginPath(); g.moveTo(X(Math.max(t0, V[0][0])), Y(0)); for (const q of V) { g.lineTo(X(Math.max(t0, q[0])), Y(q[2])); g.lineTo(X(q[1]), Y(q[2])); } g.lineTo(X(t1), Y(0)); g.fillStyle = css('--s1'); g.globalAlpha = .18; g.fill(); g.globalAlpha = 1; g.strokeStyle = css('--s1'); g.lineWidth = 2; g.stroke();
  $('cs').textContent = 'Dormindo gasta 0,02 mA. ' + (vivo ? 'Ciclo em andamento.' : 'Último ciclo completo.') + ' Passe o mouse para ver o que está ligado.';
  if (hov.gc > L) { const t = t0 + (hov.gc - L) / (w - 8 - L) * dur, q = V.find((v) => t >= v[0] && t <= v[1]); if (q) dica('gc', hov.gc, w, [br((t - t0) / S, 2) + ' s: ' + q[3], br(q[2], 0) + ' mA']); }
}
function painel() {
  R.no.forEach((x, k) => {
    const c = $('n' + k), s = R.srv[k + 1], d = s.dados || {}, e = c.querySelector('.est'); let t = ESTADO(x); if (t === 'dormindo') { const f = Math.max(0, (x.tDesp - x.t) / S); t += ', acorda em ' + (f > 90 ? Math.round(f / 60) + ' min' : Math.ceil(f) + ' s'); } e.textContent = t;
    const L = c.querySelectorAll('.led'); [x.led(), x.sens(), x.v12(), x.rak.tx || x.rak.rx, x.ble].forEach((v, i) => L[i].classList.toggle('on', !!v));
    const T = c.querySelectorAll('tbody tr'), p = (i, a, b) => { T[i].children[1].textContent = a; T[i].children[2].textContent = b; }, so = d.soil_moisture_pct ?? d.soil_cap_moisture_pct;
    p(0, br(x.soloReal) + ' %', so != null ? br(so) + ' %' : '–'); p(1, br(R.temp(k + 1)) + ' °C', d.air_temp_c != null ? br(d.air_temp_c) + ' °C' : '–'); p(2, br(x.vbat / 1000, 2) + ' V', d.battery_v ? br(d.battery_v, 2) + ' V' : '–'); p(3, br(x.tips * .2) + ' mm', br(s.chuva) + ' mm');
    c.querySelector('.km').textContent = br(x.km) + ' km'; c.querySelector('.pc').textContent = Math.round(x.soc * 100) + ' %'; const [r1, r2] = c.querySelectorAll('input'); if (document.activeElement !== r1) r1.value = Math.log2(x.km) * 2.5; if (document.activeElement !== r2) r2.value = x.soc * 100;
    const q = $('srv').children[k].children, m = s.ult != null ? Math.floor((R.t - s.ult) / S) : null; q[1].textContent = s.dados ? R.resumo(d) + '. Há ' + (m < 90 ? m + ' s' : Math.round(m / 60) + ' min') + (s.avisos && s.avisos.length ? '. Aviso: ' + s.avisos.join(', ') : '') : 'nada ainda'; q[2].textContent = s.ult != null ? Math.round(s.rssi) + ' dBm, SF' + s.sf : '–'; q[3].textContent = s.ok; q[4].textContent = s.perdidos; q[5].textContent = s.fila.map((f) => f.texto).join('; ') || 'vazia';
  });
  const p = $('ser'), fim = p.scrollHeight - p.scrollTop - p.clientHeight < 40; if (p.textContent !== ser[sel]) { p.textContent = ser[sel]; if (fim) p.scrollTop = 1e9; }
  if ($('tab').parentElement.open) { const l = [1, 2, 3].flatMap((k) => R.srv[k].hist.slice(-12).map((q) => ({ k, ...q }))).sort((a, b) => b.t - a.t).slice(0, 24), f = (v, n) => v == null ? '–' : br(v, n); $('tab').innerHTML = '<table><tr><th>Hora</th><th>Nó</th><th>Solo %</th><th>Ar °C</th><th>Umidade %</th><th>Bateria V</th><th>Chuva mm</th></tr>' + l.map((q) => '<tr><td>' + hhmm(q.t * HORA) + '</td><td>' + q.k + '</td><td>' + f(q.soil_moisture_pct ?? q.soil_cap_moisture_pct, 1) + '</td><td>' + f(q.air_temp_c, 1) + '</td><td>' + f(q.air_humidity_pct, 0) + '</td><td>' + f(q.battery_v, 2) + '</td><td>' + f(q.rain_mm, 1) + '</td></tr>').join('') + '</table>'; }
}
/* ---- tempo ---- */
function advance(dt) {
  if (demo) { while (demo && demo.k < DEMO.length && demo.t >= DEMO[demo.k][0]) { const [, s, f] = DEMO[demo.k++]; say(s); f(); sync(); } demo.t += dt; if (demo.k >= DEMO.length) demo = null; }
  const fim = R.t + dt * 1000 * speed, t0 = performance.now(); while (R.t < fim) { R.run(Math.min(fim, R.t + 20 * S)); if (performance.now() - t0 > 40) break; }
}
let last = 0, tp = 0;
function frame(t) { const dt = Math.min(50, t - last); last = t; now = t; try { if (!paused) advance(dt); mapa(); if (t - tp > 120) { tp = t; painel(); g24(); gc(); } } catch (e) { say('Erro na simulação: ' + e.message); console.error(e); return; } requestAnimationFrame(frame); }
let PROG; const PRONTO = (async () => {
  const b = Uint8Array.from(atob(FW), (c) => c.charCodeAt(0)); PROG = new Programa(new Uint8Array(await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('deflate'))).arrayBuffer()), SIMB);
  boot(); say('Clique em “Rodar demonstração” ou mexa nos controles.'); requestAnimationFrame((t) => { last = t; frame(t); });
})(); PRONTO.catch((e) => say('Este navegador não conseguiu abrir o firmware: ' + e.message));
