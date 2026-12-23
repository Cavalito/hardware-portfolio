/* Duas placas e um mestre Modbus RTU no mesmo par RS-485. */
'use strict';
const BAUDS = [9600, 19200, 38400, 115200];
const hex = (a) => Array.from(a, (b) => b.toString(16).toUpperCase().padStart(2, '0')).join(' ');
const num = (v, n) => v.toFixed(n).replace('.', ',').replace('-', '−');
function crc16(a) { let c = 0xffff; for (const b of a) { c ^= b; for (let k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xa001 : c >> 1; } return c; }
const comCrc = (a) => { const c = crc16(a); return [...a, c & 255, c >> 8]; };
const F32 = new DataView(new ArrayBuffer(4));
const f32regs = (v) => { F32.setFloat32(0, v); return [F32.getUint8(0), F32.getUint8(1), F32.getUint8(2), F32.getUint8(3)]; };
const PADRAO = { end: 1, baud: 1, rtd: 1, tc: 1, lacos: 3, media: 1 };
/* A mesma página que o firmware grava na flash */
function pagina(cfg, seq) {
  const c = { ...PADRAO, ...cfg }, d = new DataView(new ArrayBuffer(56)); d.setUint32(0, 0x44415131, true); d.setUint32(4, seq || 1, true);
  [c.end, c.baud, c.rtd, c.tc, c.lacos, c.media, 0, 0].forEach((v, k) => d.setUint8(8 + k, v)); for (let k = 0; k < 4; k++) d.setFloat32(16 + 8 * k, 1, true);
  const u = new Uint8Array(d.buffer); d.setUint32(52, crc16(u.subarray(0, 52)), true); return u;
}

class Rede {
  constructor(firmware) {
    this.cyc = 0; this.bytes = []; this.quadros = []; this.onBus = () => {}; this.curto = false; this.ruido = 0; this.linhaAte = 0; this.histT = 0;
    this.mod = [1, 2].map((n) => { const m = new Modulo(firmware, n, this, 'Placa ' + n); m.flash.set(pagina({ end: n }), 60 * 1024); return m; });
    Object.assign(this.mod[0].world, { rtd: { tipo: 1, t: 80 }, tc: { tipo: 1, t: 450 }, i: [12, 7.2] }); Object.assign(this.mod[1].world, { rtd: { tipo: 1, t: 22 }, tc: { tipo: 1, t: 180 }, i: [16.4, 4] });
    this.hist = [[], []];
    this.mestre = { on: true, baud: 1, fila: [], atual: null, rx: [], rxT: INF, prox: 100 * MS, vez: 0, enderecos: [1, 2], visto: {}, seed: 77, perdas: 0, ok: 0 };
  }
  get ms() { return this.cyc / MS; }
  run(ate) {
    while (this.cyc < ate) {
      let t = Math.min(ate, this.cyc + (this.mestre.baud === 3 || this.mod.some((m) => m.u.BRR < 200 && m.u.BRR) ? 80 : 250) * US); for (const b of this.bytes) if (b.fim < t) t = Math.max(b.fim, this.cyc + 1);
      for (const m of this.mod) m.run(t); this.cyc = t; this.entrega(); this.fala();
      if (t >= this.histT) { this.histT += 250 * MS; this.mod.forEach((m, k) => { const v = this.mestre.visto[k + 1], h = this.hist[k]; h.push({ t: this.ms / 1000, v: v && v.vivo ? v.val.slice(0, 4) : [NaN, NaN, NaN, NaN], real: [m.world.rtd.t, m.world.tc.t, m.laco(0), m.laco(1)] }); if (h.length > 480) h.shift(); }); }
    }
  }
  byte(quem, b, t0, dur) { this.bytes.push({ quem, b, t0, fim: t0 + dur, dur, ruim: false }); for (const x of this.bytes) for (const y of this.bytes) if (x !== y && x.quem !== y.quem && x.t0 < y.fim && y.t0 < x.fim) x.ruim = y.ruim = true;
    let q = this.quadros[this.quadros.length - 1]; if (!q || q.quem !== quem || t0 - q.fim > dur * 2) { q = { quem, t: t0, d: [], fim: 0 }; this.quadros.push(q); if (this.quadros.length > 200) this.quadros.splice(0, 80); } q.d.push(b); q.fim = t0 + dur; }
  entrega() {
    const f = this.bytes.filter((b) => b.fim <= this.cyc); if (!f.length) return; this.bytes = this.bytes.filter((b) => b.fim > this.cyc);
    for (const x of f) {
      if (this.curto || (x.quem && !x.quem.world.cabo)) continue; let ok = !x.ruim; let b = x.b; if (this.ruido && this.sorte() < this.ruido) b ^= 1 << (this.sorte() * 8 | 0);
      const bate = (dur) => ok && Math.abs(dur / x.dur - 1) < 0.03;
      for (const m of this.mod) if (m !== x.quem && m.world.cabo) m.recebe(b, bate(m.u.BRR * 11));
      const M = this.mestre; if (x.quem && M.on) { M.rx.push(bate(HZ * 11 / BAUDS[M.baud]) ? b : 256); M.rxT = this.cyc + 4 * x.dur; }
    }
  }
  sorte() { const M = this.mestre; M.seed = (Math.imul(M.seed, 1103515245) + 12345) & 0x7fffffff; return M.seed / 0x80000000; }

  /* ---------- mestre ---------- */
  pede(end, pdu, cb) { this.mestre.fila.push({ end, pdu, cb: cb || (() => {}) }); }
  escreve(end, reg, vals, cb) { const d = []; for (const v of vals) d.push(v >> 8 & 255, v & 255); this.pede(end, vals.length === 1 ? [6, 0, reg, ...d] : [16, 0, reg, 0, vals.length, d.length, ...d], cb); }
  calibra(end, canal, ref, comando, cb) { const f = f32regs(ref); this.pede(end, [16, 0, 6, 0, 4, 8, 0, canal, ...f, 0, comando], cb); }
  fala() {
    const M = this.mestre, a = M.atual;
    if (a) {
      if (this.cyc >= M.rxT) { const r = M.rx; M.rx = []; M.rxT = INF; const bom = r.length > 4 && !r.includes(256) && crc16(r) === 0 && r[0] === a.end && (r[1] & 127) === a.pdu[0]; if (bom) this.recebeu(a, r); else this.falhou(a, 'resposta com erro'); }
      else if (this.cyc >= a.limite) this.falhou(a, 'sem resposta'); return;
    }
    if (!M.on) { M.fila = []; return; }
    if (!M.fila.length && this.cyc >= M.prox) { M.prox = this.cyc + 200 * MS; const e = M.enderecos[M.vez++ % M.enderecos.length]; if (e) this.pede(e, [4, 0, 0, 0, 30]); }
    if (!M.fila.length || this.cyc < this.linhaAte) return;
    const q = M.fila.shift(), d = comCrc([q.end, ...q.pdu]), dur = HZ * 11 / BAUDS[M.baud]; M.rx = []; M.rxT = INF; d.forEach((b, k) => this.byte(null, b, this.cyc + k * dur, dur));
    q.t0 = this.cyc; q.limite = this.cyc + d.length * dur + 200 * MS; M.atual = q;
  }
  recebeu(a, r) {
    const M = this.mestre; M.atual = null; M.ok++; this.linhaAte = this.cyc + 5 * MS; const v = M.visto[a.end] || (M.visto[a.end] = { perdidas: 0 }); v.vivo = true; v.perdidas = 0; v.t = this.ms;
    if (a.pdu[0] === 4 && r[1] === 4) Object.assign(v, this.le(r.slice(3, -2))); this.onBus(this.ms, a, r); a.cb({ ok: !(r[1] & 128), ex: r[1] & 128 ? r[2] : 0, r, ms: (this.cyc - a.t0) / MS });
  }
  falhou(a, porque) { const M = this.mestre; M.atual = null; M.perdas++; this.linhaAte = this.cyc + 5 * MS; const v = M.visto[a.end] || (M.visto[a.end] = { perdidas: 0 }); v.perdidas++; if (v.perdidas >= 3) v.vivo = false; this.onBus(this.ms, a, null, porque); a.cb({ ok: false, porque }); }
  le(d) {
    const u = (k) => d[2 * k] << 8 | d[2 * k + 1], s = (k) => u(k) << 16 >> 16, f = (k) => { for (let x = 0; x < 4; x++) F32.setUint8(x, d[2 * k + x]); return F32.getFloat32(0); };
    return { flags: u(0), est: [1, 2, 3, 4, 5].map(u), val: [6, 8, 10, 12, 14].map(f), ohm: f(16), mv: f(18), vin: u(20) / 100, avdd: u(21) / 1000, dvdd: u(22) / 1000, temp: s(23) / 10, varr: u(24), erros: u(25), up: u(26) * 65536 + u(27), res: u(28), ver: u(29) };
  }
  texto(a, r, porque) {
    const p = a.pdu, nomes = ['endereço', 'taxa', 'RTD', 'termopar', 'laços', 'média', 'canal', 'referência', '', 'comando'], cmd = ['', 'primeiro ponto de calibração', 'segundo ponto de calibração', 'apagar a calibração', 'gravar na flash', 'reiniciar'];
    const ped = p[0] === 4 ? 'medidas?' : p[0] === 6 ? (p[2] === 9 ? cmd[p[4]] : nomes[p[2]] + ' = ' + (p[3] << 8 | p[4])) : p[2] === 6 ? cmd[p[13]] : 'configuração';
    let q = porque; if (r) { const v = this.mestre.visto[a.end]; q = r[1] & 128 ? 'recusado, exceção ' + r[2] : r[1] === 4 ? v.est.slice(0, 4).map((e, k) => (e === 2 || (k > 1 && !isNaN(v.val[k])) ? num(v.val[k], 2) + (k < 2 ? ' °C' : ' mA') : ESTADO[e])).join(' | ') : 'feito'; }
    return [ped, q];
  }
}
