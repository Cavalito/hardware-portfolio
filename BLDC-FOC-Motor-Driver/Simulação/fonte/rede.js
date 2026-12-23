/* Dois acionamentos e um mestre no mesmo cabo CAN, a 500 kbit/s. */
'use strict';
const MODOS = ['nenhum', 'torque', 'velocidade', 'posição', 'seguir'];
const hex = (a) => Array.from(a, (b) => b.toString(16).toUpperCase().padStart(2, '0')).join(' ');
const num = (v, n) => v.toFixed(n).replace('.', ',');
/* Bits de um quadro CAN padrão, com CRC-15 e bits de enchimento */
function canBits(id, data) {
  const b = [0], p = (v, n) => { for (let k = n - 1; k >= 0; k--) b.push(v >> k & 1); };
  p(id, 11); p(0, 3); p(data.length, 4); for (const d of data) p(d, 8);
  let c = 0; for (const x of b) { const f = x ^ (c >> 14 & 1); c = c << 1 & 0x7fff; if (f) c ^= 0x4599; } p(c, 15);
  const o = []; let run = 0, last = -1; for (const x of b) { o.push(x); if (x === last) run++; else { run = 1; last = x; } if (run === 5) { o.push(1 - x); last = 1 - x; run = 1; } }
  return [...o, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1];
}
const BIT = 340; /* ciclos de 170 MHz por bit */

const volta = (v) => 'volta ' + (v >> 14) + ', ' + num((v & 16383) / 16384 * 360, 0) + '°';
class Rede {
  constructor(firmware) {
    this.cyc = 0; this.onBus = () => {}; this.cur = null; this.free = 0; this.quadros = []; this.curto = false; this.histT = 0; this.total = 0;
    this.mod = [1, 2].map((n) => new Modulo(firmware, n, this, 'Módulo ' + n));
    this.mestre = { on: true, envio: [], prox: 60 * MS, visto: [], tent: 0, cmd: [null, { liga: false, limpa: false, modo: 2, limite: 10, valor: 0 }, { liga: false, limpa: false, modo: 2, limite: 10, valor: 0 }] };
  }
  get ms() { return this.cyc / MS; }
  run(ate) {
    while (this.cyc < ate) {
      let t = Math.min(ate, this.cyc + 100 * US); if (this.free > this.cyc && this.free < t) t = this.free; if (this.cur && this.cur.fim > this.cyc && this.cur.fim < t) t = this.cur.fim;
      for (const m of this.mod) { m.run(t); m.acompanha(); }
      this.cyc = t;
      if (this.cur && this.cur.fim <= t) this.fim(); if (!this.cur && t >= this.free) this.disputa(); this.fala();
      if (t >= this.histT) { this.histT += 200 * US; for (const m of this.mod) m.gravaHist(); }
    }
  }
  /* Todos tentam falar juntos; vence o menor identificador */
  disputa() {
    if (this.curto) { return; }
    const L = []; for (const m of this.mod) if (m.canAtivo()) { const q = m.canProximo(); if (q) L.push({ quem: m, ...q }); }
    if (this.mestre.on && this.mestre.envio.length) L.push({ quem: null, ...this.mestre.envio[0] });
    if (!L.length) return; L.sort((a, b) => a.id - b.id); const g = L.filter((x) => x.id === L[0].id), q = g[0], bits = canBits(q.id, q.d);
    this.cur = { quem: q.quem, t: this.cyc, bits, id: q.id, d: q.d, L: g, fim: this.cyc + bits.length * BIT }; this.quadros.push(this.cur); if (this.quadros.length > 300) this.quadros.splice(0, 100); this.ocupado = (this.ocupado || 0) + bits.length * BIT;
  }
  fim() {
    const q = this.cur, M = this.mestre; this.cur = null; this.free = this.cyc + 3 * BIT; this.total++;
    const nos = this.mod.filter((m) => m.canAtivo()), ouve = nos.filter((m) => !q.L.some((x) => x.quem === m)), mestreOuve = M.on && q.quem, difere = q.L.some((x) => String(x.d) !== String(q.d));
    if (!this.curto && !difere && (ouve.length || mestreOuve)) {
      for (const x of q.L) if (!x.quem) { M.envio.shift(); M.tent = 0; } else x.quem.canEnviado(x.k);
      for (const m of ouve) m.canRecebe(q.id, q.d); if (mestreOuve) this.ouve(q.id, q.d); this.onBus(this.ms, q);
    } else { q.falhou = true; this.free += 20 * BIT; for (const x of q.L) if (!x.quem) { if (++M.tent > 20) { M.envio.shift(); M.tent = 0; } } else x.quem.canFalhou(difere); }
  }
  ouve(id, d) {
    const n = id & 63, v = this.mestre.visto[n] || (this.mestre.visto[n] = {}), i16 = (k) => sx(d[k] | d[k + 1] << 8, 16); v.t = this.ms;
    if ((id & 0x7C0) === 0x180) { v.pos = d[0] | d[1] << 8 | d[2] << 16 | d[3] << 24; v.tm = this.ms; v.rpm = i16(4); v.iq = i16(6) / 100; }
    else if ((id & 0x7C0) === 0x280) { v.estado = d[0] & 15; v.bits = d[0]; v.falhas = d[2] | d[3] << 8; v.vbus = (d[4] | d[5] << 8) / 100; v.temp = sx(d[6], 8); v.ient = sx(d[7], 8) / 10; }
  }
  fala() {
    const M = this.mestre; if (!M.on) { M.envio = []; return; } if (this.cyc < M.prox) return; M.prox += 50 * MS; if (M.envio.length > 4) return;
    for (const n of [1, 2]) { const c = M.cmd[n], lim = Math.round(c.limite * 100); M.envio.push({ id: 0x100 + n, d: [(c.liga ? 1 : 0) | (c.limpa ? 2 : 0), c.modo, lim & 255, lim >> 8, c.valor & 255, c.valor >> 8 & 255, c.valor >> 16 & 255, c.valor >> 24 & 255] }); c.limpa = false; }
  }
  texto(q) {
    const n = q.id & 63, d = q.d, i16 = (k) => sx(d[k] | d[k + 1] << 8, 16);
    if (q.id < 0x180) { const v = d[4] | d[5] << 8 | d[6] << 16 | d[7] << 24; return 'para o módulo ' + n + ': ' + (d[0] & 2 ? 'desliga e limpa a falha' : !(d[0] & 1) ? 'ponte desligada' : ['nada', 'torque com ' + num(v / 1000, 1) + ' A', 'gire a ' + num(v / 10, 0) + ' rpm', 'vá para a ' + volta(v), 'siga o módulo ' + v][d[1]]); }
    if (q.id < 0x280) return 'estou na ' + volta(d[0] | d[1] << 8 | d[2] << 16 | d[3] << 24) + ', ' + i16(4) + ' rpm, ' + num(i16(6) / 100, 1) + ' A';
    const f = d[2] | d[3] << 8; return ESTADOS[d[0] & 15] + (f ? ' (' + FALHAS.filter((x, k) => f >> k & 1).map((x) => x[0]).join(', ') + ')' : '') + ', ' + num((d[4] | d[5] << 8) / 100, 1) + ' V';
  }
}
