/* Tela do simulador: o globo desenhado, o arrasto, o som e os medidores. */
const $ = (id) => document.getElementById(id), poe = (id, t) => { const e = $(id); if (e.textContent !== t) e.textContent = t; };
const cv = $('globo'), g = cv.getContext('2d'), DPR = Math.min(2, window.devicePixelRatio || 1), reduz = matchMedia('(prefers-reduced-motion: reduce)').matches;
const CAVALO = new Path2D('/*CAVALO*/'), RAIO = new Path2D('/*RAIO*/');
let P, W = 0, H = 0, K = 4, fundo = null, foto = null, ant = 0, falaT = 0, visto = -1e9;
let arr = null, base = 0, pos = { x: 0, y: 0 }, vel = { x: 0, y: 0 }, ang = 0, agita = 0, gx = 0, gy = 0, hist = [], histT = 0, solta = 0, flocos = [];

/* ---------- placa ---------- */
function liga(soc) {
  P = new Placa(BIN); P.world.soc = soc === undefined ? 0.8 : soc;
  P.onLog = (ms, k, t) => { const d = document.createElement('div'), b = document.createElement('b'); b.textContent = num(ms / 1000, 2) + ' s  '; d.append(b, t); $('log').append(d); while ($('log').childElementCount > 120) $('log').firstChild.remove(); $('log').scrollTop = 1e9; };
  P.onSom = (v) => { if (som) fila.push(v); };
}
const muda = (x) => P.muda((w) => Object.assign(w, x));
const fala = (t, ms) => { poe('cap', t); falaT = performance.now() + (ms || 5000); };

/* ---------- som: só existe depois de um clique em Música ---------- */
let som = null, fila = [], somT = 0, filtro = null;
function abreSom() { if (som) { som.resume(); return; } const A = window.AudioContext || window.webkitAudioContext; if (!A) return; som = new A(); filtro = som.createBiquadFilter(); filtro.type = 'highpass'; filtro.frequency.value = 350; const v = som.createGain(); v.gain.value = 0.5; filtro.connect(v); v.connect(som.destination); }
function tocaFila() {
  if (!som || fila.length < 400) return; const n = fila.length, b = som.createBuffer(1, n, 15625); b.getChannelData(0).set(fila); fila = [];
  const s = som.createBufferSource(); s.buffer = b; s.connect(filtro); if (somT < som.currentTime + 0.02 || somT > som.currentTime + 0.5) somT = som.currentTime + 0.09; s.start(somT); somT += n / 15625;
}

/* ---------- cenário ---------- */
const PM = 3.5, CENTRO = 5; /* passo dos LEDs e altura do centro da matriz, em mm */
function mede() {
  const r = cv.getBoundingClientRect(); W = Math.round(r.width); H = Math.round(r.height); cv.width = W * DPR; cv.height = H * DPR; K = Math.min(H / 128, W / 126); const q = $('graf'), s = q.getBoundingClientRect(); q.width = s.width * DPR; q.height = s.height * DPR;
  fundo = document.createElement('canvas'); fundo.width = cv.width; fundo.height = cv.height; const c = fundo.getContext('2d'); c.scale(DPR, DPR);
  const ceu = c.createLinearGradient(0, 0, 0, H); ceu.addColorStop(0, '#0a1424'); ceu.addColorStop(0.62, '#1c3354'); ceu.addColorStop(1, '#2a4467'); c.fillStyle = ceu; c.fillRect(0, 0, W, H);
  let s0 = 9; const rn = () => (s0 = (s0 * 16807) % 2147483647) / 2147483647; const chao = H * 0.8;
  c.fillStyle = '#fff'; for (let k = 0; k < 70; k++) { c.globalAlpha = 0.15 + rn() * 0.5; c.beginPath(); c.arc(rn() * W, rn() * chao * 0.72, 0.5 + rn() * 0.8, 0, 7); c.fill(); } c.globalAlpha = 1;
  const pinheiro = (x, y, h, cor) => { c.fillStyle = cor; for (let k = 0; k < 4; k++) { const a = y - h * (0.12 + k * 0.21), l = h * (0.27 - k * 0.052); c.beginPath(); c.moveTo(x, a - h * 0.32); c.lineTo(x + l, a); c.lineTo(x - l, a); c.fill(); } c.fillRect(x - h * 0.025, y - h * 0.13, h * 0.05, h * 0.13); };
  c.fillStyle = '#223c5f'; c.beginPath(); c.moveTo(0, chao); for (let x = 0; x <= W; x += 8) c.lineTo(x, chao - 24 - 15 * Math.sin(x / W * 5 + 0.7) - 7 * Math.sin(x / W * 13)); c.lineTo(W, chao); c.fill();
  for (let k = 0; k < 26; k++) { const x = (k + rn()) / 26 * W; pinheiro(x, chao + 2, 26 + rn() * 34, '#16304c'); }
  for (let k = 0; k < 9; k++) { const x = (k + rn()) / 9 * W; if (Math.abs(x - W / 2) < 40 * K) continue; pinheiro(x, chao + 8, 80 + rn() * 60, '#0f2339'); }
  const neve = c.createLinearGradient(0, chao, 0, H); neve.addColorStop(0, '#b9cbe2'); neve.addColorStop(1, '#7f97b8'); c.fillStyle = neve; c.beginPath(); c.moveTo(0, H); c.lineTo(0, chao + 6); for (let x = 0; x <= W; x += 8) c.lineTo(x, chao + 5 * Math.sin(x / W * 7 + 2)); c.lineTo(W, H); c.fill();
  flocos = []; for (let k = 0; k < Math.round(W / 14); k++) flocos.push([rn() * W, rn() * H * 0.85, 0.6 + rn() * 1.3, rn() * 6]);
}
const CORPO = [[38.5, -12.2], [38.5, -16], [39.6, -18.5], [40.6, -23], [42.2, -29], [44.6, -35], [45.6, -37], [45.6, -40.4]];
function desenha(t) {
  const c = g; c.setTransform(1, 0, 0, 1, 0, 0); c.drawImage(fundo, 0, 0); c.setTransform(DPR, 0, 0, DPR, 0, 0);
  c.fillStyle = '#fff'; for (const f of flocos) { if (!reduz) { f[1] += f[2] * 0.22; f[0] += Math.sin(t / 1500 + f[3]) * 0.12; if (f[1] > H * 0.84) { f[1] = -4; } } c.globalAlpha = 0.14 + f[2] * 0.12; c.beginPath(); c.arc(f[0], f[1], f[2], 0, 7); c.fill(); } c.globalAlpha = 1;
  let luz = 0; for (const [, , i] of LEDS) luz += P.matriz.luz(i); const brilho = Math.min(1, luz / 45);
  const X0 = W / 2 + pos.x, Y0 = H * 0.86 - 43.4 * K + pos.y, chao = H * 0.86, alto = Math.max(0, -pos.y) / 120;
  /* sombra e luz na neve do chão */
  if (brilho > 0.02) { const l = c.createRadialGradient(X0, chao - 4, 5, X0, chao - 4, 95 * K); l.addColorStop(0, `rgba(214,232,255,${0.5 * brilho})`); l.addColorStop(1, 'rgba(214,232,255,0)'); c.save(); c.translate(0, (chao - 4) * 0.72); c.scale(1, 0.28); c.fillStyle = l; c.fillRect(0, chao - 4 - 95 * K, W, 190 * K); c.restore(); }
  c.save(); c.translate(X0, chao + 1); c.scale(1, 0.13); const sb = c.createRadialGradient(0, 0, 20 * K, 0, 0, (54 + 20 * alto) * K); sb.addColorStop(0, `rgba(10,20,36,${0.62 - 0.35 * Math.min(1, alto)})`); sb.addColorStop(1, 'rgba(10,20,36,0)'); c.fillStyle = sb; c.beginPath(); c.arc(0, 0, 80 * K, 0, 7); c.fill(); c.restore();
  if (P.world.usb) { c.strokeStyle = '#e9edf3'; c.lineWidth = 2.6 * K; c.lineCap = 'round'; c.beginPath(); c.moveTo(X0 + 26 * K * Math.cos(ang), Y0 + 26 * K); c.bezierCurveTo(X0 + 62 * K, Y0 + 20 * K, W / 2 + 52 * K, H * 0.93, W + 10, H * 0.9); c.stroke(); }
  /* o globo gira em torno do meio da cúpula */
  c.save(); c.translate(X0, Y0 - 4 * K); c.rotate(ang); c.scale(K, -K); c.translate(0, -4);
  const gl = c.createRadialGradient(0, 8, 10, 0, 8, 40); gl.addColorStop(0, `rgba(${16 + 40 * brilho | 0},${32 + 48 * brilho | 0},${52 + 58 * brilho | 0},.94)`); gl.addColorStop(1, `rgba(${22 + 60 * brilho | 0},${44 + 66 * brilho | 0},${72 + 76 * brilho | 0},.9)`);
  c.save(); c.beginPath(); c.arc(0, 8, 40, 0, 7); c.clip(); c.fillStyle = gl; c.fillRect(-41, -14, 82, 64);
  /* placa: quem olha um pouco de cima vê a borda do colar mais baixa que as últimas linhas */
  c.save(); c.translate(0, 5.5);
  c.save(); c.beginPath(); c.arc(0, 0, 29, 0, 7); c.clip(); if (foto) { c.save(); c.scale(1, -1); c.drawImage(foto, -29, -29, 58, 58); c.restore(); } c.fillStyle = `rgba(6,16,24,${0.7 - 0.14 * brilho})`; c.fillRect(-29, -29, 58, 58); c.restore();
  c.lineWidth = 0.35; c.strokeStyle = 'rgba(160,215,190,.4)'; c.beginPath(); c.arc(0, 0, 28.9, 0, 7); c.stroke();
  c.fillStyle = '#c9cfc4'; for (const [x, y] of LEDS) { c.globalAlpha = 0.5; c.fillRect((x - 6) * PM - 0.8, (y - 6) * PM + CENTRO - 0.4, 1.6, 0.8); } c.globalAlpha = 1;
  c.globalCompositeOperation = 'lighter';
  for (const [x, y, i] of LEDS) { const v = P.matriz.luz(i); if (v < 0.001) continue; const b = Math.min(1, Math.pow(v / 0.64, 0.45)), a = (x - 6) * PM, e = (y - 6) * PM + CENTRO; c.globalAlpha = b; c.drawImage(halo, a - 4.4, e - 4.4, 8.8, 8.8); }
  c.globalAlpha = 1; c.globalCompositeOperation = 'source-over'; c.restore();
  /* neve de enfeite no pé da cúpula */
  c.fillStyle = `rgba(${150 + 90 * brilho | 0},${170 + 76 * brilho | 0},${198 + 55 * brilho | 0},1)`; c.beginPath(); c.moveTo(-40, -30); c.lineTo(-40, -14); c.quadraticCurveTo(-24, -11.5, -8, -14.2); c.quadraticCurveTo(12, -16.6, 40, -12.6); c.lineTo(40, -30); c.fill();
  /* vidro */
  const v1 = c.createRadialGradient(0, 8, 33, 0, 8, 40); v1.addColorStop(0, 'rgba(210,230,255,0)'); v1.addColorStop(1, 'rgba(210,230,255,.36)'); c.fillStyle = v1; c.fillRect(-41, -14, 82, 64); c.restore();
  c.strokeStyle = 'rgba(230,241,255,.6)'; c.lineWidth = 0.5; c.beginPath(); c.arc(0, 8, 39.7, -0.52, Math.PI + 0.52); c.stroke();
  c.strokeStyle = 'rgba(255,255,255,.5)'; c.lineCap = 'round'; c.lineWidth = 2; c.beginPath(); c.arc(0, 8, 34.6, 2.05, 2.62); c.stroke(); c.lineWidth = 1.5; c.beginPath(); c.arc(0, 8, 34.6, 1.86, 1.93); c.stroke(); c.globalAlpha = 0.4; c.lineWidth = 1; c.beginPath(); c.arc(0, 8, 35.5, -0.42, 0.1); c.stroke(); c.globalAlpha = 1;
  /* base */
  const m = c.createLinearGradient(-46, 0, 46, 0); for (const [p, k] of [[0, '#3c0a10'], [0.2, '#7c1722'], [0.42, '#a8232f'], [0.62, '#861a26'], [1, '#330910']]) m.addColorStop(p, k);
  c.fillStyle = m; c.beginPath(); c.moveTo(-CORPO[0][0], CORPO[0][1]); for (const [x, y] of CORPO) c.lineTo(-x, y); for (const [x, y] of [...CORPO].reverse()) c.lineTo(x, y); c.closePath(); c.fill();
  c.fillStyle = `rgba(255,236,214,${0.12 + 0.3 * brilho})`; c.fillRect(-38.5, -13, 77, 0.8); c.fillStyle = 'rgba(242,193,78,.85)'; c.fillRect(-45.6, -37.6, 91.2, 0.7); c.fillRect(-38.7, -16.9, 77.4, 0.6);
  c.fillStyle = '#231015'; for (const x of [-33, 33]) c.fillRect(x - 5, -43.4, 10, 3);
  c.beginPath(); c.arc(0, -26.4, 11.6, 0, 7); c.fillStyle = '#5d111b'; c.fill(); c.lineWidth = 0.6; c.strokeStyle = 'rgba(242,193,78,.8)'; c.stroke();
  c.save(); c.translate(0, -26.4); c.scale(0.7, -0.7); c.fillStyle = '#f5ecdc'; c.fill(CAVALO, 'evenodd'); c.fillStyle = '#f2c14e'; c.fill(RAIO); c.restore();
  c.restore();
}
const halo = (() => { const h = document.createElement('canvas'); h.width = h.height = 96; const c = h.getContext('2d'), r = c.createRadialGradient(48, 48, 0, 48, 48, 48); r.addColorStop(0, 'rgba(255,255,255,1)'); r.addColorStop(0.17, 'rgba(250,253,255,1)'); r.addColorStop(0.3, 'rgba(196,221,255,.5)'); r.addColorStop(0.6, 'rgba(150,190,255,.12)'); r.addColorStop(1, 'rgba(140,180,255,0)'); c.fillStyle = r; c.fillRect(0, 0, 96, 96); return h; })();

/* ---------- mão de quem segura ---------- */
function mao(dt) {
  let ax = 0, ay = 0; const s = dt / 1000;
  if (agita > 0) { agita -= dt; const f = agita / 1000 * 2 * Math.PI * 4; pos.x = 26 * Math.sin(f) * Math.min(1, agita / 200); pos.y = -9 - 9 * Math.cos(f * 1.3); ax = -2.2 * Math.sin(f); ay = 0.9 * Math.cos(f * 1.3); vel.x = vel.y = 0; if (agita <= 0) { agita = 0; } }
  else {
    const ox = arr ? Math.max(-W * 0.3, Math.min(W * 0.3, arr.x)) : 0, oy = arr ? Math.max(-H * 0.12, Math.min(0, arr.y)) : 0, w = arr ? 40 : 14, vx0 = vel.x, vy0 = vel.y;
    /* mola amortecida, em passos curtos para não oscilar em tela lenta */
    for (let k = 0; k < 4; k++) { const h = s / 4; vel.x += ((ox - pos.x) * w * w - 2 * w * vel.x) * h; vel.y += ((oy - pos.y) * w * w - 2 * w * vel.y) * h; pos.x += vel.x * h; pos.y += vel.y * h; }
    if (s > 0) { ax = (vel.x - vx0) / s * 8e-5 * 4 / K; ay = -(vel.y - vy0) / s * 8e-5 * 4 / K; }
  }
  const alvo = base * Math.PI / 180 + (arr && !agita ? Math.max(-1.25, Math.min(1.25, arr.x / (30 * K))) : 0); ang += (alvo - ang) * Math.min(1, s * (arr ? 11 : 7));
  const lim = (v) => Math.max(-3.5, Math.min(3.5, v)); gx += (lim(ax) - gx) * 0.6; gy += (lim(ay) - gy) * 0.6;
  muda({ ang, ax: Math.abs(gx) < 0.02 ? 0 : gx, ay: Math.abs(gy) < 0.02 ? 0 : gy });
}
cv.addEventListener('pointerdown', (e) => { cv.setPointerCapture(e.pointerId); arr = { x0: e.clientX - pos.x, y0: e.clientY - pos.y, x: pos.x, y: pos.y }; });
cv.addEventListener('pointermove', (e) => { if (arr) { arr.x = e.clientX - arr.x0; arr.y = e.clientY - arr.y0; } });
for (const n of ['pointerup', 'pointercancel']) cv.addEventListener(n, () => { arr = null; });
cv.addEventListener('keydown', (e) => { const d = { ArrowLeft: -10, ArrowRight: 10 }[e.key]; if (d) { inclina(Math.max(-180, Math.min(180, base + d))); e.preventDefault(); } if (e.key === ' ') { $('sac').click(); e.preventDefault(); } });
function inclina(v) { base = v; $('ang').value = v; }

/* ---------- botões ---------- */
const aperta = (ms) => { muda({ botao: true }); solta = P.ms + ms; };
$('sac').onclick = () => { agita = 1100; };
$('mus').onclick = () => { abreSom(); aperta(150); };
$('usb').onclick = () => { muda({ usb: !P.world.usb }); };
$('off').onclick = () => { if (P.stop || !P.sdb) aperta(150); else { aperta(1600); fala(P.pgood ? 'Botão segurado: o globo apaga e a carga continua, com a temperatura vigiada.' : 'Botão segurado por um segundo e meio: a placa desliga.', 4000); } };
$('ang').oninput = (e) => inclina(+e.target.value);
$('tmp').oninput = (e) => muda({ temp: +e.target.value });
$('vus').oninput = (e) => muda({ vusb: +e.target.value });
$('tem').onchange = (e) => muda({ tempo: +e.target.value });
$('def').onchange = (e) => {
  const v = e.target.value; muda({ defeito: ['sensor', 'matriz', 'ntc'].includes(v) ? v : '' });
  if (v === 'sda') { P.preso = 6; fala('A placa solta o barramento com pulsos de relógio.'); } if (v === 'trava') { P.trava(); fala('O watchdog reinicia a placa em dois segundos.'); }
  if (v === 'sensor') fala('Sem sensor, a neve cai para baixo e o LED do topo dá dois toques. O botão Música levanta a neve.', 8000); if (v === 'matriz') fala('Sem os LEDs, a placa dá um bipe a cada 5 segundos.', 7000);
  if (v === 'ntc') fala('Sem saber a temperatura, a placa não carrega a bateria.', 7000); if (v === 'sda' || v === 'trava') setTimeout(() => { e.target.value = ''; }, 2500);
};
$('cen').onclick = async () => {
  $('cen').disabled = true; parado = true; $('cent').textContent = ''; let n = 0, bons = 0; poe('cenr', 'Rodando 1 de ' + CENARIOS.length);
  await rodarCenarios(null, (x) => { n++; bons += x.ok; const l = $('cent').insertRow(); const a = l.insertCell(); a.textContent = x.ok ? '✓' : '✗'; a.className = x.ok ? 'ok' : 'ruim'; l.insertCell().textContent = x.nome; l.insertCell().textContent = x.info; poe('cenr', n < CENARIOS.length ? 'Rodando ' + (n + 1) + ' de ' + CENARIOS.length : bons + ' de ' + n + ' aprovados'); });
  parado = false; $('cen').disabled = false;
};
let parado = false;

/* ---------- medidores ---------- */
function estado() {
  const w = P.world; if (P.aberta) return 'A proteção desligou a célula'; if (!P.powered) return 'Sem energia';
  if (w.usb && !P.pgood) return w.vusb > 10 ? 'Tensão alta demais: entrada bloqueada' : 'Tensão baixa demais para carregar'; if (P.cheia) return 'Carga completa'; if (P.i.carga > 0.5) return 'Carregando com ' + num(P.i.carga, 0) + ' mA';
  if (P.pgood) return w.defeito === 'ntc' ? 'Carga parada: termistor solto' : P.ce ? (w.temp > 35 ? 'Carga parada: célula quente' : w.temp < 18 ? 'Carga parada: célula fria' : 'Medindo a célula antes de carregar') : 'No USB'; return P.stop && !P.sdb ? 'Dormindo' : w.soc < 0.05 ? 'Bateria fraca' : 'Em uso, na bateria';
}
function medidores(t) {
  const w = P.world, s = Math.max(0, w.soc), i = P.i.total, m = P.media; $('niv').style.width = s * 100 + '%'; $('niv').style.background = s < 0.12 ? 'var(--bad)' : 'var(--good)'; poe('pct', num(s * 100, 0) + ' %'); poe('est', estado());
  poe('ima', i < 0.5 ? num(i * 1000, 0) + ' µA' : num(i, 0) + ' mA'); poe('ile', num(P.i.leds, 0) + ' mA'); poe('vba', num(P.vbat, 2) + ' V');
  const h = P.i.bat < 0 ? s * CAPACIDADE / Math.max(0.004, i < 0.5 || P.ms < 8000 ? i : m) : 0; poe('aut', h <= 0 ? 'no USB' : h > 48 ? '~ ' + num(h / 24 > 60 ? h / 24 / 30 : h / 24, 0) + (h / 24 > 60 ? ' meses' : ' dias') : h >= 1 ? '~ ' + num(h, 1) + ' h' : '~ ' + num(h * 60, 0) + ' min');
  poe('angv', num(ang * 180 / Math.PI, 0) + '°'); poe('tmpv', num(w.temp, 0) + ' °C'); poe('vusv', num(w.vusb, 1) + ' V');
  $('usb').setAttribute('aria-pressed', w.usb); poe('usb', w.usb ? 'Tirar USB' : 'Ligar USB'); $('mus').setAttribute('aria-pressed', P.amp); poe('off', P.stop || !P.sdb ? 'Ligar' : 'Desligar');
  if (t - histT > 100) { histT = t; hist.push(i); if (hist.length > 300) hist.shift(); const q = $('graf'), c = q.getContext('2d'), L = q.width, A = q.height; c.clearRect(0, 0, L, A); c.strokeStyle = '#24344d'; c.lineWidth = DPR; for (const v of [0.02, 0.5, 0.98]) { c.beginPath(); c.moveTo(0, A * v); c.lineTo(L, A * v); c.stroke(); } c.beginPath(); hist.forEach((v, k) => { const x = L * (300 - hist.length + k) / 299, y = A * (0.98 - 0.96 * Math.min(1, v / 100)); k ? c.lineTo(x, y) : c.moveTo(x, y); }); c.strokeStyle = '#f2c14e'; c.lineWidth = 2 * DPR; c.lineJoin = 'round'; c.stroke(); }
}
function quadro(t) {
  const dt = Math.min(50, Math.max(1, t - ant)); ant = t;
  if (!parado) { mao(dt); if (P.world.botao && solta && P.ms >= solta) { solta = 0; muda({ botao: false }); } P.run(P.cyc + dt * MS); tocaFila(); }
  if (falaT && t > falaT) { falaT = 0; poe('cap', ''); }
  desenha(t); medidores(t); requestAnimationFrame(quadro);
}
{ const im = new Image(); im.onload = () => { foto = im; }; im.src = FOTO; }
addEventListener('resize', mede); liga(); mede(); fala('Pegue o globo e sacuda.', 9000); requestAnimationFrame((t) => { ant = t; quadro(t); });
