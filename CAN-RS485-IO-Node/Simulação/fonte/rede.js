/* A rede: três módulos e um mestre no mesmo cabo, em RS-485 (Modbus RTU) ou CAN. */
'use strict';
class Rede {
  constructor(firmware, can) {
    this.fw = firmware; this.cyc = 0; this.onBus = () => {}; this.short = false;
    this.can = can; this.taxaAlta = false;
    this.mod = [1, 2, 3].map((a) => new Modulo(firmware, a | (can ? 128 : 0), this, 'Módulo ' + a));
    this.air = []; this.quadros = []; this.cur = null; this.free = 0; this.bus = []; this.busT = 0;
    this.mestre = { on: true, want: [0, 0, 0, 0], visto: [], regra: false, ciclo: 200, vez: 0, passo: 0, fila: [], fala: [], ouve: [], pede: null, limite: 0, prox: 100 * MS, ultimo: 0, ok: 0, perdidas: 0, crcErrado: false, envio: [], canProx: 100 * MS };
    this.lat = [];
  }
  get ms() { return this.cyc / MS; }
  taxa() { return this.can ? (this.taxaAlta ? 500000 : 250000) : this.taxaAlta ? 115200 : 19200; }
  /* Avança todos os módulos juntos, em passos curtos, para as mensagens chegarem na hora certa */
  run(until) {
    while (this.cyc < until) {
      const busy = this.air.length || this.cur || this.mestre.fala.length || this.mod.some((m) => m.u2.shift >= 0 || m.fd.pend.length);
      let t = Math.min(until, this.cyc + (this.can ? 100 : busy && this.taxaAlta ? 45 : 200) * US);
      if (this.free > this.cyc && this.free < t) t = this.free;
      for (const a of this.air) if (a.fim > this.cyc && a.fim < t) t = a.fim;
      if (this.cur && this.cur.fim > this.cyc && this.cur.fim < t) t = this.cur.fim;
      for (const m of this.mod) m.run(t);
      this.cyc = t; this.passo();
    }
  }
  passo() {
    const c = this.cyc;
    for (let k = 0; k < this.air.length;) { const a = this.air[k]; if (a.fim <= c) { this.air.splice(k, 1); this.entrega(a); } else k++; }
    if (this.cur && this.cur.fim <= c) this.canFim();
    if (!this.cur && c >= this.free) this.canDisputa();
    if (this.can) this.mestreCan(); else this.mestreModbus();
    if (this.mestre.regra) this.aplicaRegra();
    for (const l of this.lat) if (!l.fim && this.mod[l.para - 1].drv.on[0] === l.on) { l.fim = c; this.latencia = { ms: (c - l.t) / MS, de: l.de, para: l.para }; }
    if (this.lat.length > 20) this.lat.shift();
    if (c >= this.busT) { this.busT = c + 10 * MS; this.bus.push({ t: this.ms / 1000, w: this.act || 0 }); this.act = 0; if (this.bus.length > 3000) this.bus.shift(); }
  }
  marca(quem) { this.act = (this.act || 0) | 1 << (quem === 'mestre' ? 0 : quem.addr()); }
  quadro(o) { this.quadros.push(o); if (this.quadros.length > 40) this.quadros.shift(); return o; }

  /* ---------- RS-485: um byte por vez no par de fios ---------- */
  byte(quem, b, t, brr) {
    const a = { quem, b, t, brr, fim: t + 11 * brr, ruim: false };
    if (quem !== 'mestre' && !quem.world.cable) return;
    for (const o of this.air) if (o.quem !== quem && o.fim > t) o.ruim = a.ruim = true;
    this.air.push(a); this.marca(quem);
    let q = this.quadros[this.quadros.length - 1];
    if (!q || q.tipo !== 485 || q.quem !== quem || t - q.fim > 2 * MS) q = this.quadro({ tipo: 485, quem, t, bt: brr, bits: [], bytes: [], texto: quem === 'mestre' ? this.mestre.texto : 'resposta' });
    let p = 0; q.bits.push(0); for (let k = 0; k < 8; k++) { q.bits.push(b >> k & 1); p ^= b >> k & 1; } q.bits.push(p, 1); q.bytes.push(b); q.fim = a.fim;
  }
  entrega(a) {
    if (this.short) return;
    const hz = HZ / a.brr;
    for (const m of this.mod) if (m !== a.quem && m.world.cable) m.recebe(a.b, !a.ruim && m.u2.BRR && Math.abs(HZ / m.u2.BRR / hz - 1) < 0.03);
    if (a.quem !== 'mestre' && this.mestre.on) { this.mestre.ouve.push(a.ruim || Math.abs(hz / this.taxa() - 1) > 0.03 ? a.b ^ 0x5a : a.b); this.mestre.ultimo = this.cyc; }
  }
  fala(bytes, texto) { const m = this.mestre, brr = HZ / this.taxa(); m.ouve = []; m.texto = texto; m.pede = { bytes, fim: this.cyc + bytes.length * 11 * brr }; m.fala = bytes.map((b, k) => [this.cyc + k * 11 * brr, b, brr]); m.limite = m.pede.fim + 60 * MS; this.onBus(this.ms, 'mestre', hex(bytes), texto); }
  mestreModbus() {
    const m = this.mestre, c = this.cyc;
    while (m.fala.length && m.fala[0][0] <= c) { const [t, b, brr] = m.fala.shift(); this.byte('mestre', b, t, brr); }
    if (m.fala.length) return;
    if (m.pede) {
      if (m.ouve.length && c - m.ultimo > Math.max(2 * MS, 40 * HZ / this.taxa())) { this.resposta(m.ouve, m.pede); m.pede = null; m.prox = Math.max(m.prox, c + 2 * MS); }
      else if (c > m.limite) { m.perdidas++; const v = m.visto[m.vez] || (m.visto[m.vez] = {}); v.mudo = true; this.onBus(this.ms, 'mestre', '', 'módulo ' + m.vez + ' não respondeu em 60 ms'); m.pede = null; m.passo = 0; }
      return;
    }
    if (!m.on || c < m.prox) return;
    if (m.passo === 0) { m.vez = m.vez % 3 + 1; if (m.vez === 1) { m.prox = Math.max(c, (m.inicio || 0) + m.ciclo * MS); if (m.prox > c) { m.vez = 3; return; } m.inicio = c; }
      m.passo = 1; const f = comCrc([m.vez, 15, 0, 0, 0, 4, 1, m.want[m.vez]]); let t = 'para o módulo ' + m.vez + ': saídas em ' + bin(m.want[m.vez], 4); if (m.crcErrado) { f[f.length - 1] ^= 255; t += ' (com erro, de propósito)'; } this.fala(f, t); }
    else { m.passo = 0; this.fala(comCrc([m.vez, 4, 0, 0, 0, 8]), 'módulo ' + m.vez + ', como você está?'); }
  }
  resposta(b, pede) {
    const m = this.mestre, id = pede.bytes[0], v = m.visto[id] || (m.visto[id] = {}), quem = 'módulo ' + id;
    if (b.length < 5 || crc16(b.slice(0, -2)) !== (b[b.length - 2] | b[b.length - 1] << 8)) { m.perdidas++; v.mudo = true; this.onBus(this.ms, quem, hex(b), 'resposta embaralhada'); return; }
    m.ok++; v.mudo = false; v.t = this.ms; let t;
    if (b[1] & 128) { t = 'recuso: ' + ({ 1: 'função desconhecida', 2: 'endereço inválido', 3: 'valor inválido', 4: 'saídas bloqueadas' }[b[2]] || b[2]); }
    else if (b[1] === 4) { const r = []; for (let k = 3; k < b.length - 2; k += 2) r.push(b[k] << 8 | b[k + 1]); Object.assign(v, { vin: r[0] / 100, di: r[1], do: r[2], flags: r[3], faults: r[4], up: r[5] * 65536 + r[6] }); t = this.resumo(v); }
    else t = 'recebi, saídas ajustadas';
    const q = this.quadros[this.quadros.length - 1]; if (q && q.quem !== 'mestre') q.texto = t;
    this.onBus(this.ms, quem, hex(b), t);
  }
  resumo(v) { return v.vin.toFixed(1).replace('.', ',') + ' V, entradas ' + bin(v.di, 4) + ', saídas ' + bin(v.do, 4) + (v.flags ? ', avisos ' + bin(v.flags, 7) : ''); }

  /* ---------- CAN: todos disputam, vence o menor identificador ---------- */
  enviando(m) { return !!this.cur && this.cur.L.some((x) => x.quem === m); }
  canDisputa() {
    const L = [];
    for (const m of this.mod) if (m.canAtivo()) { const q = m.canProximo(); if (q) L.push({ quem: m, taxa: m.canTaxa(), ...q }); }
    if (this.can && this.mestre.on && this.mestre.envio.length) L.push({ quem: 'mestre', taxa: this.taxa(), ...this.mestre.envio[0] });
    if (!L.length) return;
    L.sort((a, b) => a.id - b.id); const g = L.filter((x) => x.id === L[0].id), q = g[0], bits = canBits(q.id, q.d), bt = HZ / q.taxa;
    this.cur = this.quadro({ tipo: 'can', quem: q.quem, t: this.cyc, bt, bits, id: q.id, d: q.d, taxa: q.taxa, L: g, fim: this.cyc + bits.length * bt, espera: L.length - g.length, texto: this.canTexto(q.id, q.d) }); this.marca(q.quem);
  }
  canTexto(id, d) { const n = id & 0x7f; return id < 0x180 ? 'para o módulo ' + n + ': saídas em ' + bin(d[0], 4) : id < 0x700 ? this.resumo({ vin: (d[4] | d[5] << 8) / 100, di: d[0], do: d[1], flags: d[2] }) : 'estou vivo há ' + (d[4] | d[5] << 8 | d[6] << 16) + ' s'; }
  canFim() {
    const q = this.cur, M = this.mestre; this.cur = null; this.free = this.cyc + 3 * q.bt;
    const nos = this.mod.filter((m) => m.canAtivo()), ouve = nos.filter((m) => !q.L.some((x) => x.quem === m)), igual = ouve.filter((m) => m.canTaxa() === q.taxa), outros = ouve.filter((m) => m.canTaxa() !== q.taxa);
    const mOuve = this.can && M.on && q.quem !== 'mestre', mIgual = mOuve && this.taxa() === q.taxa;
    /* quem está em outra velocidade não entende nada e estraga o quadro enquanto puder acusar erro */
    const estraga = outros.some((m) => m.fd.rec < 128 && m.fd.tec < 128) || (mOuve && !mIgual && !igual.length);
    const difere = q.L.some((x) => String(x.d) !== String(q.d)), ruim = this.short || estraga || difere;
    for (const m of outros) { m.fd.rec = Math.min(135, m.fd.rec + 1); }
    if (!ruim && (igual.length || mIgual)) {
      for (const x of q.L) if (x.quem === 'mestre') M.envio.shift(); else x.quem.canEnviado(x.k);
      for (const m of igual) m.canRecebe(q.id, q.d);
      if (mIgual) this.mestreOuve(q.id, q.d);
      this.onBus(this.ms, q.quem === 'mestre' ? 'mestre' : 'módulo ' + q.quem.addr(), q.id.toString(16).toUpperCase() + '  ' + hex(q.d), q.texto);
    } else {
      this.free += 20 * q.bt; q.falhou = true; M.perdidas++;
      for (const x of q.L) if (x.quem === 'mestre') { if (++M.tent > 20) { M.envio.shift(); M.tent = 0; this.onBus(this.ms, 'mestre', q.id.toString(16).toUpperCase() + '  ' + hex(q.d), 'ninguém confirmou'); } } else x.quem.canFalhou(ruim);
    }
  }
  mestreOuve(id, d) {
    const M = this.mestre, n = id & 0x7f, v = M.visto[n] || (M.visto[n] = { vin: 0, di: 0, do: 0, flags: 0, faults: 0, up: 0 }); M.ok++; v.t = this.ms; v.mudo = false;
    if (id < 0x700) { v.di = d[0]; v.do = d[1]; v.flags = d[2]; v.faults = d[3]; v.vin = (d[4] | d[5] << 8) / 100; } else v.up = d[4] | d[5] << 8 | d[6] << 16;
  }
  mestreCan() {
    const M = this.mestre; if (!M.on) { M.envio = []; return; } if (M.tent == null) M.tent = 0;
    for (let n = 1; n <= 3; n++) { const v = M.visto[n]; if (v && this.ms - v.t > 1500) v.mudo = true; }
    M.enviado = M.enviado || [];
    if (this.cyc < 100 * MS) return; const due = this.cyc >= M.canProx; if (due) M.canProx = this.cyc + 500 * MS;
    for (let n = 1; n <= 3; n++) if ((due || M.want[n] !== M.enviado[n]) && M.envio.length < 12) { M.envio = M.envio.filter((e) => e.id !== 0x100 + n || e === (this.cur && this.cur.quem === 'mestre' ? M.envio[0] : null)); M.envio.push({ id: 0x100 + n, d: [M.want[n], 15] }); M.enviado[n] = M.want[n]; }
  }
  /* regra que roda no mestre: a entrada 1 de cada módulo liga a saída 1 do seguinte */
  aplicaRegra() { const M = this.mestre; for (let n = 1; n <= 3; n++) { const v = M.visto[n], p = n % 3 + 1; if (v && v.di != null) M.want[p] = v.mudo ? M.want[p] & ~1 : M.want[p] & ~1 | v.di & 1; } }
  entrada(n, k, on) { const m = this.mod[n - 1]; m.setInput(k, on); if (this.mestre.regra && k === 0) this.lat.push({ t: this.cyc, de: n, para: n % 3 + 1, on: on ? 1 : 0 }); }
}
if (typeof module !== 'undefined') module.exports = { Modulo, Rede };
