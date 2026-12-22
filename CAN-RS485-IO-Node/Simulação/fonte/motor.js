/* Simulador do STM32G0B1 (Cortex-M0+) e da placa do nó CAN / RS-485.
 * Executa o binário real do firmware, instrução por instrução. */
'use strict';
const HZ = 64000000, INF = Infinity, US = 64, MS = 64000, TICK = 100 * US;
const VREF_CAL = 1655;
const LACO = 0x08000214; /* começo do laço principal neste binário (conferido em montar.py) */
const FLAGS = [['FALHA', 'falha na saída memorizada'], ['TENSAO', 'entrada baixa ou sem medida'], ['TEMPO', 'sem comando do mestre no prazo'], ['CONFIG', 'endereço 0 na chave'], ['CRISTAL', 'cristal não partiu'], ['BUS-OFF', 'CAN desligado por excesso de erros'], ['WATCHDOG', 'última partida pelo watchdog']];
const CARGAS = { nada: { nome: 'sem carga', r: INF }, lampada: { nome: 'lâmpada 0,2 A', r: 120 }, valvula: { nome: 'válvula 0,5 A', r: 48 }, curto: { nome: 'CURTO', r: 0.1 } };
const hex = (a) => Array.from(a, (b) => b.toString(16).toUpperCase().padStart(2, '0')).join(' ');
const bin = (v, n) => v.toString(2).padStart(n, '0');
function crc16(a) { let c = 0xffff; for (const b of a) { c ^= b; for (let k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xa001 : c >> 1; } return c; }
const comCrc = (a) => { const c = crc16(a); return [...a, c & 255, c >> 8]; };
/* Bits de um quadro CAN padrão, com CRC-15 e bits de enchimento */
function canBits(id, data) {
  const b = [0], p = (v, n) => { for (let k = n - 1; k >= 0; k--) b.push(v >> k & 1); };
  p(id, 11); p(0, 3); p(data.length, 4); for (const d of data) p(d, 8);
  let c = 0; for (const x of b) { const f = x ^ (c >> 14 & 1); c = c << 1 & 0x7fff; if (f) c ^= 0x4599; } p(c, 15);
  const o = []; let run = 0, last = -1; for (const x of b) { o.push(x); if (x === last) run++; else { run = 1; last = x; } if (run === 5) { o.push(1 - x); last = 1 - x; run = 1; } }
  return [...o, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1]; /* CRC del, ACK, ACK del, EOF */
}

/* Um módulo: microcontrolador, placa e o que está ligado nela */
class Modulo {
  constructor(firmware, dip, rede, nome) {
    this.rede = rede; this.nome = nome;
    this.flash = new Uint8Array(131072).fill(255); this.flash.set(firmware);
    this.f16 = new Uint16Array(this.flash.buffer); this.f32 = new Uint32Array(this.flash.buffer);
    this.ram = new Uint8Array(131072); this.m16 = new Uint16Array(this.ram.buffer); this.m32 = new Uint32Array(this.ram.buffer);
    this.r = new Int32Array(16); this.loopR = new Int32Array(16); this.loopSp = 0; this.loopC = 0; this.dirty = true;
    this.cyc = 0; this.instructions = 0; this.csr = 0; this.skipped = 0;
    this.onLog = () => {}; this.onSerial = () => {};
    this.warned = new Set(); this.warnings = []; this.seed = 12345 + dip * 7919;
    /* Mundo externo, comandado pela tela */
    this.world = { vin: 24, power: true, reversed: false, dip, di: [false, false, false, false], load: ['lampada', 'lampada', 'valvula', 'nada'], cable: true, hot: false, xtal: true };
    this.board = { v: 0, v33: 0, vs: 0, i: [0, 0, 0, 0], itot: 0, buckT: INF };
    this.drv = { off: 0, uv: true, on: [0, 0, 0, 0] };
    this.diLevel = [1, 1, 1, 1];
    this.ev = { plant: TICK, hist: HZ / 100, ocp: INF, retry: INF, di: INF };
    this.diQ = [];
    this.stats = { minSp: 0x20020000, resets: 0, maxLoop: 0 };
    this.history = [];
    this.halt();
  }
  get ms() { return this.cyc / MS; }
  log(kind, text) { this.onLog(this.ms, kind, text); }
  warn(text) { if (!this.warned.has(text)) { this.warned.add(text); this.warnings.push(text); this.log('aviso', text); } }
  noise() { this.seed = (this.seed * 1103515245 + 12345) & 0x7fffffff; return ((this.seed >> 16) % 5) - 2; }

  /* ---------- processador ---------- */
  halt() { this.powered = false; this.resetPeripherals(); this.nextEv = 0; }
  reset(flags, why) {
    this.resetPeripherals();
    this.csr |= flags | 1 << 26;
    this.powered = true; this.r.fill(0);
    this.r[13] = this.f32[0]; this.pc = this.f32[1] & ~1;
    this.N = this.Z = this.C = this.V = 0;
    this.primask = 0; this.active = []; this.fed = 0; this.chk = false; this.hard = false; this.nmi = false;
    this.stats.resets++; this.nextEv = 0; this.dirty = true;
    this.log('reset', why);
  }
  resetPeripherals() {
    this.gpio = [0, 1, 2, 3].map((k) => ({ MODER: k ? -1 : 0xEBFFFFFF | 0, OTYPER: 0, PUPDR: 0, ODR: 0, AFR: [0, 0] }));
    this.rcc = { CR: 0x500, CFGR: 0, PLL: 0x1000, IOPENR: 0, APBENR1: 0, APBENR2: 0, CCIPR2: 0, hse: INF, pll: INF };
    this.k = 4; /* HSI de 16 MHz: cada ciclo vale quatro de 64 MHz */
    this.acr = 0;
    this.sys = { ctrl: 0, load: 0, t: INF, pend: false };
    this.nvic = { en: 0, ipr: new Int32Array(8), shpr3: 0 };
    this.exti = { FTSR: 0, FPR: 0, IMR: 0, CR: [0, 0, 0, 0] };
    this.wdg = { on: false, PR: 0, RLR: 0xfff, unlocked: false, busy: 0, t: INF };
    this.adc = { ISR: 0, CR: 0, CFGR1: 0, CFGR2: 0, SMPR: 0, CHSELR: 0, CCR: 0, DR: 0, t: INF, what: 0, seq: [] };
    const u = () => ({ CR1: 0, CR2: 0, CR3: 0, BRR: 0, RTOR: 0, ISR: 0xC0, RDR: 0, hold: -1, shift: -1, t: INF, rto: INF, de: false, deT: INF });
    this.u1 = u(); this.u2 = u();
    this.fd = { CCCR: 1, NBTP: 0x06000A03, RXGFC: 0, TXBC: 0, pend: [], put: 0, get: 0, n: 0, tec: 0, rec: 0, bo: false, joinT: INF, cancel: 0, ram: new Uint32Array(212) };
    this.outs = 0; this.outEn = false; this.leds = 0; this.dirty = true;
    if (this.drv) this.pinsChanged();
  }
  add(a, b, c) {
    const s = (a >>> 0) + (b >>> 0) + c, v = s | 0;
    this.N = v < 0 ? 1 : 0; this.Z = v === 0 ? 1 : 0; this.C = s > 4294967295 ? 1 : 0;
    this.V = (~(a ^ b) & (a ^ v)) < 0 ? 1 : 0;
    return v;
  }
  nz(v) { v |= 0; this.N = v < 0 ? 1 : 0; this.Z = v === 0 ? 1 : 0; return v; }
  rd(a, n) {
    a >>>= 0;
    if (a % n) return this.fault('acesso desalinhado em 0x' + a.toString(16));
    const top = a >>> 16;
    if (top === 0x2000 || top === 0x2001) {
      a &= 0x1ffff; return n === 4 ? this.m32[a >> 2] | 0 : n === 2 ? this.m16[a >> 1] : this.ram[a];
    }
    if (top === 0x0800 || top === 0x0801) { a &= 0x1ffff; return n === 4 ? this.f32[a >> 2] | 0 : n === 2 ? this.f16[a >> 1] : this.flash[a]; }
    if (a === 0x1FFF75AA) return VREF_CAL;
    if (top === 0x4000 || top === 0x4001 || top === 0x4002 || top === 0x5000 || top === 0xE000) {
      if (n !== 4) this.warn('registrador lido com largura errada em 0x' + a.toString(16));
      return this.pr(a) | 0;
    }
    return this.fault('leitura em endereço inválido 0x' + a.toString(16));
  }
  wr(a, n, v) {
    a >>>= 0;
    if (a % n) return this.fault('acesso desalinhado em 0x' + a.toString(16));
    const top = a >>> 16;
    if (top === 0x2000 || top === 0x2001) {
      a &= 0x1ffff;
      const o = n === 4 ? this.m32[a >> 2] | 0 : n === 2 ? this.m16[a >> 1] : this.ram[a], w = n === 4 ? v | 0 : n === 2 ? v & 0xffff : v & 255;
      if (o === w) return;
      if (a >= this.loopSp || a < 0x10000) this.dirty = true;
      if (n === 4) this.m32[a >> 2] = v; else if (n === 2) this.m16[a >> 1] = v; else this.ram[a] = v;
    } else if (top === 0x4000 || top === 0x4001 || top === 0x4002 || top === 0x5000 || top === 0xE000) {
      if (n !== 4) this.warn('registrador escrito com largura errada em 0x' + a.toString(16));
      if (top !== 0x5000) { this.chk = true; this.nextEv = 0; this.dirty = true; }
      this.pw(a, v | 0);
    } else this.fault('escrita em endereço inválido 0x' + a.toString(16));
  }
  fault(why) { this.warn('HardFault: ' + why); this.hard = true; this.chk = true; return 0; }
  levels() { /* pedidos de interrupção ativos agora */
    let p = 0; const a = this.u1, b = this.u2;
    if (this.exti.FPR & this.exti.IMR & 0xc) p |= 1 << 7;
    if (a.ISR & 128 && a.CR1 & 128) p |= 1 << 27;
    if ((b.ISR & 128 && b.CR1 & 128) || (b.ISR & 64 && b.CR1 & 64) || (b.ISR & 0x28 && b.CR1 & 32) || (b.ISR & 0x800 && b.CR1 & 1 << 26) || (b.ISR & 1 && b.CR1 & 256)) p |= 1 << 28;
    return p & this.nvic.en;
  }
  takeIrq() {
    this.chk = false;
    let cur = 4;
    for (const a of this.active) cur = Math.min(cur, a.prio);
    let num = 0, prio = cur;
    if (this.nmi) { this.nmi = false; num = 2; prio = -2; } else if (this.hard) { this.hard = false; num = 3; prio = -1; } else {
      const p = this.levels();
      if (this.sys.pend) { const q = this.nvic.shpr3 >>> 30; if (q < prio) { prio = q; num = 15; } }
      for (const irq of [7, 27, 28]) if (p >>> irq & 1) {
        const q = this.nvic.ipr[irq >> 2] >>> ((irq & 3) * 8 + 6) & 3;
        if (q < prio) { prio = q; num = 16 + irq; }
      }
      if (!num) return;
      if (this.primask) return;
    }
    this.dirty = true;
    if (num === 15) this.sys.pend = false;
    const r = this.r, align = r[13] & 4 ? 1 : 0;
    let sp = (r[13] - 32) & ~7;
    r[13] = sp;
    const psr = (this.N << 31 | this.Z << 30 | this.C << 29 | this.V << 28 | align << 9 | (this.active.length ? this.active[this.active.length - 1].num : 0)) | 0;
    [r[0], r[1], r[2], r[3], r[12], r[14], this.pc, psr].forEach((v, k) => this.wr(sp + 4 * k, 4, v));
    r[14] = this.active.length ? 0xFFFFFFF1 | 0 : 0xFFFFFFF9 | 0;
    this.active.push({ num, prio });
    this.pc = this.f32[num] & ~1;
    this.cyc += 15;
    if (num < 4) this.log('falha', num === 2 ? 'NMI: o cristal parou; o firmware desliga as saídas e reinicia' : 'HardFault: o firmware desliga as saídas e reinicia');
  }
  jump(v) {
    if ((v >>> 4) === 0xFFFFFFF) {
      const r = this.r, sp = r[13], g = (k) => this.rd(sp + 4 * k, 4);
      r[0] = g(0); r[1] = g(1); r[2] = g(2); r[3] = g(3); r[12] = g(4); r[14] = g(5);
      const pc = g(6), x = g(7);
      this.N = x >>> 31; this.Z = x >>> 30 & 1; this.C = x >>> 29 & 1; this.V = x >>> 28 & 1;
      r[13] = sp + 32 + (x >>> 9 & 1) * 4;
      this.active.pop(); this.chk = true; this.cyc += 13;
      return pc & ~1;
    }
    return v & ~1;
  }
  same() { for (let x = 4; x < 14; x++) if (this.loopR[x] !== this.r[x]) return false; return true; }
  cond(c) {
    let x;
    switch (c >> 1) {
      case 0: x = this.Z; break; case 1: x = this.C; break; case 2: x = this.N; break; case 3: x = this.V; break;
      case 4: x = this.C && !this.Z; break; case 5: x = this.N === this.V; break; default: x = !this.Z && this.N === this.V;
    }
    return (c & 1) ? !x : !!x;
  }
  shift(k, v, n) { /* 0 LSL, 1 LSR, 2 ASR, 3 ROR; n de 0 a 255 */
    if (n === 0) return this.nz(v);
    if (k === 0) { this.C = n <= 32 ? (v >>> (32 - n)) & 1 : 0; if (n === 32) this.C = v & 1; v = n < 32 ? v << n : 0; }
    else if (k === 1) { this.C = n <= 32 ? (v >>> (n - 1)) & 1 : 0; v = n < 32 ? v >>> n : 0; }
    else if (k === 2) { if (n > 32) n = 32; this.C = (v >> (n - 1 > 31 ? 31 : n - 1)) & 1; v = n < 32 ? v >> n : v >> 31; }
    else { n &= 31; if (n) v = (v >>> n) | (v << (32 - n)); this.C = v >>> 31; }
    return this.nz(v);
  }
  run(until) {
    const r = this.r, f16 = this.f16;
    while (this.cyc < until) {
      if (this.cyc >= this.nextEv) this.events();
      if (!this.powered) { this.cyc = Math.max(this.cyc, Math.min(this.nextEv, until)); if (this.cyc >= until) break; continue; }
      if (this.chk) { this.takeIrq(); }
      if (this.pc === LACO && this.active.length === 0) {
        /* Volta completa do laço sem mudar nada: as próximas seriam idênticas até o próximo evento. */
        if (!this.dirty && this.same()) {
          const n = this.cyc - this.loopC || this.loopN; this.loopN = n;
          for (;;) {
            /* eventos que mexem no processador param antes; os da placa só esperam a volta terminar (5 us) */
            const mole = Math.min(this.nextEv, until), q = mole < this.nextFirm ? Math.ceil((mole - this.cyc) / n) : Math.floor((this.nextFirm - this.cyc) / n);
            if (q > 0) { this.cyc += q * n; this.skipped += q * n; }
            if (this.cyc >= this.nextEv && !this.dirty && !this.chk) { this.events(); if (!this.dirty && !this.chk && this.powered && this.cyc < until) continue; }
            break;
          }
          this.loopC = this.cyc; if (this.cyc >= until && !this.dirty && !this.chk) break;
          if (!this.powered || this.chk || this.dirty) { this.dirty = true; continue; }
        } else for (let x = 4; x < 14; x++) this.loopR[x] = r[x];
        this.loopC = this.cyc; this.dirty = false; this.loopSp = r[13] & 0x1ffff;
      }
      const c0 = this.cyc;
      const pc = this.pc;
      if ((pc >>> 17) !== 0x0400) { this.fault('execução fora da flash em 0x' + (pc >>> 0).toString(16)); this.pc = 0x08000000; this.takeIrq(); continue; }
      const i = f16[(pc & 0x1ffff) >> 1], d = i & 7, m = i >> 3 & 7, o = i >> 6 & 31, P = pc + 4;
      let nx = pc + 2; this.cyc++; this.instructions++;
      switch (i >> 12) {
        case 0: case 1: {
          const k = i >> 11 & 3;
          if (k < 3) r[d] = this.shift(k, r[m], o || k === 0 ? o : 32);
          else { const b = i >> 10 & 1 ? (i >> 6 & 7) : r[i >> 6 & 7]; r[d] = i >> 9 & 1 ? this.add(r[m], ~b, 1) : this.add(r[m], b, 0); }
          break;
        }
        case 2: case 3: {
          const k = i >> 11 & 3, q = i >> 8 & 7, b = i & 255;
          if (k === 0) r[q] = this.nz(b); else if (k === 1) this.add(r[q], ~b, 1);
          else if (k === 2) r[q] = this.add(r[q], b, 0); else r[q] = this.add(r[q], ~b, 1);
          break;
        }
        case 4:
          if (i >> 11 === 9) { r[i >> 8 & 7] = this.rd((P & ~3) + (i & 255) * 4, 4); this.cyc++; }
          else if (i >> 10 === 16) {
            const a = r[d], b = r[m];
            switch (i >> 6 & 15) {
              case 0: r[d] = this.nz(a & b); break; case 1: r[d] = this.nz(a ^ b); break;
              case 2: r[d] = this.shift(0, a, b & 255); break; case 3: r[d] = this.shift(1, a, b & 255); break;
              case 4: r[d] = this.shift(2, a, b & 255); break; case 5: r[d] = this.add(a, b, this.C); break;
              case 6: r[d] = this.add(a, ~b, this.C); break; case 7: r[d] = this.shift(3, a, b & 255); break;
              case 8: this.nz(a & b); break; case 9: r[d] = this.add(0, ~b, 1); break;
              case 10: this.add(a, ~b, 1); break; case 11: this.add(a, b, 0); break;
              case 12: r[d] = this.nz(a | b); break; case 13: r[d] = this.nz(Math.imul(a, b)); break;
              case 14: r[d] = this.nz(a & ~b); break; default: r[d] = this.nz(~b);
            }
          } else {
            const k = i >> 8 & 3, D = (i >> 4 & 8) | d, M = i >> 3 & 15, b = M === 15 ? P : r[M], a = D === 15 ? P : r[D];
            if (k === 1) this.add(a, ~b, 1);
            else if (k === 3) { if (i & 128) r[14] = (pc + 2) | 1; nx = this.jump(b); this.cyc++; }
            else { const v = k === 2 ? b : (a + b) | 0; if (D === 15) { nx = v & ~1; this.cyc++; } else r[D] = D === 13 ? v & ~3 : v; }
          }
          break;
        case 5: {
          const a = (r[m] + r[i >> 6 & 7]) | 0; this.cyc++;
          switch (i >> 9 & 7) {
            case 0: this.wr(a, 4, r[d]); break; case 1: this.wr(a, 2, r[d]); break; case 2: this.wr(a, 1, r[d]); break;
            case 3: r[d] = this.rd(a, 1) << 24 >> 24; break; case 4: r[d] = this.rd(a, 4); break;
            case 5: r[d] = this.rd(a, 2); break; case 6: r[d] = this.rd(a, 1); break; default: r[d] = this.rd(a, 2) << 16 >> 16;
          }
          break;
        }
        case 6: case 7: case 8: {
          const n = i >> 12 === 6 ? 4 : i >> 12 === 7 ? 1 : 2, a = (r[m] + o * n) | 0; this.cyc++;
          if (i & 2048) r[d] = this.rd(a, n); else this.wr(a, n, r[d]);
          break;
        }
        case 9: { const a = r[13] + (i & 255) * 4; this.cyc++; if (i & 2048) r[i >> 8 & 7] = this.rd(a, 4); else this.wr(a, 4, r[i >> 8 & 7]); break; }
        case 10: r[i >> 8 & 7] = (i & 2048 ? r[13] : P & ~3) + (i & 255) * 4; break;
        case 11: {
          const h = i >> 8 & 15;
          if (h === 0) r[13] += (i & 128 ? -1 : 1) * (i & 127) * 4;
          else if (h === 2) { const v = r[m]; r[d] = [v << 16 >> 16, v << 24 >> 24, v & 0xffff, v & 255][i >> 6 & 3]; }
          else if (h === 4 || h === 5) {
            let n = h & 1; for (let x = 0; x < 8; x++) n += i >> x & 1;
            let a = r[13] - 4 * n; r[13] = a; this.cyc += n;
            for (let x = 0; x < 8; x++) if (i >> x & 1) { this.wr(a, 4, r[x]); a += 4; }
            if (h & 1) this.wr(a, 4, r[14]);
            if (r[13] < this.stats.minSp) this.stats.minSp = r[13];
          } else if (h === 12 || h === 13) {
            for (let x = 0; x < 8; x++) if (i >> x & 1) { r[x] = this.rd(r[13], 4); r[13] += 4; this.cyc++; }
            if (h & 1) { const v = this.rd(r[13], 4); r[13] += 4; nx = this.jump(v); this.cyc += 3; }
          } else if (i === 0xB672) this.primask = 1;
          else if (i === 0xB662) { this.primask = 0; this.chk = true; }
          else if (h === 10) {
            const v = r[m], k = i >> 6 & 3;
            r[d] = k === 0 ? (v << 24 | (v & 0xff00) << 8 | v >>> 8 & 0xff00 | v >>> 24)
              : k === 1 ? ((v & 0x00ff00ff) << 8 | v >>> 8 & 0x00ff00ff) : ((v & 255) << 8 | v >>> 8 & 255) << 16 >> 16;
          } else if (h === 15) { /* NOP */ }
          else this.fault('instrução desconhecida ' + i.toString(16));
          break;
        }
        case 12: {
          const q = i >> 8 & 7; let a = r[q];
          for (let x = 0; x < 8; x++) if (i >> x & 1) { if (i & 2048) r[x] = this.rd(a, 4); else this.wr(a, 4, r[x]); a += 4; this.cyc++; }
          if (!(i & 2048) || !(i >> q & 1)) r[q] = a;
          break;
        }
        case 13: {
          const c = i >> 8 & 15;
          if (c >= 14) this.fault('instrução SVC ou UDF');
          else if (this.cond(c)) { nx = P + (i << 24 >> 24) * 2; this.cyc++; }
          break;
        }
        case 14: nx = P + (i << 21 >> 21) * 2; this.cyc++; break;
        default: {
          const j = f16[((pc + 2) & 0x1ffff) >> 1];
          if ((j & 0xD000) === 0xD000) {
            const S = i >> 10 & 1, I1 = 1 ^ (j >> 13 & 1) ^ S, I2 = 1 ^ (j >> 11 & 1) ^ S;
            r[14] = (pc + 4) | 1; this.cyc += 2;
            nx = P + ((S << 24 | I1 << 23 | I2 << 22 | (i & 0x3ff) << 12 | (j & 0x7ff) << 1) << 7 >> 7);
          } else if (i === 0xF3BF) nx = pc + 4; /* DSB, DMB, ISB */
          else if (i === 0xF3EF && (j & 0xff) === 16) { r[j >> 8 & 15] = this.primask; nx = pc + 4; }
          else if ((i & 0xfff0) === 0xF380 && (j & 0xff) === 16) { this.primask = r[i & 15] & 1; this.chk = true; nx = pc + 4; }
          else this.fault('instrução de 32 bits desconhecida ' + i.toString(16) + ' ' + j.toString(16));
        }
      }
      if (this.hard) { this.takeIrq(); continue; }
      if (this.didReset) { this.didReset = false; continue; }
      if (this.k > 1) this.cyc += (this.cyc - c0) * (this.k - 1);
      this.pc = nx;
    }
  }

  /* ---------- registradores ---------- */
  clocked(name, ok) { if (!ok) this.warn(name + ' usado com o relógio desligado'); return ok; }
  out(p, k) { const g = this.gpio[p]; return (g.MODER >>> (2 * k) & 3) === 1 ? g.ODR >> k & 1 : -1; }
  pinIn(p) { /* níveis externos */
    const g = this.gpio[p], d = this.world.dip, up = (k) => g.PUPDR >>> (2 * k) & 1; let v = 0;
    const sw = (bit, k) => { if (!(d >> bit & 1) && up(k)) v |= 1 << k; }; /* fechada = 0; aberta precisa do pull-up */
    if (p === 0) sw(0, 15);
    else if (p === 1) { for (let k = 0; k < 5; k++) sw(1 + k, 3 + k); for (let k = 0; k < 4; k++) if (this.diLevel[k]) v |= 1 << (10 + k); if (!this.faultLow()) v |= 4; }
    else if (p === 3) { sw(6, 1); sw(7, 3); }
    for (let k = 0; k < 16; k++) { const m = g.MODER >>> (2 * k) & 3; if (m === 3) v &= ~(1 << k); else if (m === 1) v = v & ~(1 << k) | g.ODR & 1 << k; }
    return v;
  }
  faultLow() { return this.world.hot || this.drv.off > this.cyc; }
  faultEdge(was) {
    this.dirty = true;
    if (!was && this.faultLow() && this.powered) { if (this.exti.FTSR & 4 && (this.exti.CR[0] >> 16 & 255) === 1) { this.exti.FPR |= 4; this.chk = true; } this.log('saida', 'DRV8803 baixou o sinal FAULT'); }
  }
  pinsChanged() {
    this.dirty = true;
    const en = this.out(1, 14) === 0, m = [this.out(2, 6), this.out(2, 7), this.out(1, 0), this.out(1, 1)].map((v) => v === 1), l = [4, 5, 6].map((k) => this.out(0, k) === 1);
    this.leds = l[0] | l[1] << 1 | l[2] << 2;
    const o = en ? m[0] | m[1] << 1 | m[2] << 2 | m[3] << 3 : 0;
    if (en !== this.outEn) { this.outEn = en; this.log('saida', en ? 'DO_EN_N = 0: saídas habilitadas' : 'DO_EN_N = 1: saídas bloqueadas'); }
    if (o !== this.outs) { this.outs = o; this.loads(); }
  }
  pr(a) {
    const off = a & 0x3ff;
    if ((a >>> 16) === 0x5000) {
      const p = a >> 10 & 63; if (p > 3 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return 0;
      const g = this.gpio[p];
      switch (off) { case 0: return g.MODER; case 4: return g.OTYPER; case 12: return g.PUPDR; case 16: return this.pinIn(p); case 20: return g.ODR; case 32: return g.AFR[0]; case 36: return g.AFR[1]; default: return 0; }
    }
    if ((a >>> 16) === 0xE000) return this.coreRead(a);
    switch (a & ~0x3ff) {
      case 0x40021000: { const c = this.rcc; switch (off) {
        case 0: return c.CR | (this.cyc >= c.hse && this.world.xtal ? 1 << 17 : 0) | (this.cyc >= c.pll ? 1 << 25 : 0);
        case 8: return c.CFGR | (c.CFGR & 7) << 3; case 12: return c.PLL; case 0x34: return c.IOPENR; case 0x3C: return c.APBENR1; case 0x40: return c.APBENR2; case 0x58: return c.CCIPR2; case 0x60: return this.csr; default: return 0; } }
      case 0x40022000: return off === 0 ? this.acr : 0;
      case 0x40021800: if (off >= 0x60 && off < 0x70) return this.exti.CR[(off - 0x60) >> 2];
        return off === 4 ? this.exti.FTSR : off === 0x10 ? this.exti.FPR : off === 0x80 ? this.exti.IMR : 0;
      case 0x40003000: return off === 0xC ? (this.cyc < this.wdg.busy ? 3 : 0) : off === 4 ? this.wdg.PR : off === 8 ? this.wdg.RLR : 0;
      case 0x40012400: {
        const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return 0;
        switch (off) { case 0: return d.ISR; case 8: return d.CR; case 12: return d.CFGR1; case 0x10: return d.CFGR2; case 0x14: return d.SMPR; case 0x28: return d.CHSELR;
          case 0x40: d.ISR &= ~4; this.dirty = true; if (d.seq.length && d.t === INF) this.convert(); return d.DR; case 0x308: return d.CCR; default: return 0; }
      }
      case 0x40013800: return this.clocked('USART1', this.rcc.APBENR2 & 1 << 14) ? this.uRead(this.u1, off) : 0;
      case 0x40004400: return this.clocked('USART2', this.rcc.APBENR1 & 1 << 17) ? this.uRead(this.u2, off) : 0;
      case 0x40006400: return this.clocked('FDCAN', this.rcc.APBENR1 & 1 << 12) ? this.fdRead(off) : 0;
      case 0x4000B400: return off < 848 ? this.fd.ram[off >> 2] : 0;
      default: return 0;
    }
  }
  pw(a, v) {
    const off = a & 0x3ff;
    if ((a >>> 16) === 0x5000) {
      const p = a >> 10 & 63; if (p > 3 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return;
      const g = this.gpio[p];
      if (off === 24) { const o = (g.ODR & ~(v >>> 16) | v & 0xffff) & 0xffff; if (o === g.ODR) return; g.ODR = o; }
      else switch (off) { case 0: g.MODER = v; break; case 4: g.OTYPER = v & 0xffff; break; case 12: g.PUPDR = v; break; case 20: g.ODR = v & 0xffff; break; case 32: g.AFR[0] = v; break; case 36: g.AFR[1] = v; break; }
      this.pinsChanged(); return;
    }
    if ((a >>> 16) === 0xE000) return this.coreWrite(a, v);
    switch (a & ~0x3ff) {
      case 0x40021000: { const c = this.rcc; switch (off) {
        case 0: if (v & 1 << 16 && !(c.CR & 1 << 16)) c.hse = this.cyc + 1.5 * MS; if (!(v & 1 << 16)) c.hse = INF;
          if (v & 1 << 24 && !(c.CR & 1 << 24)) { c.pll = this.cyc + 40 * US; if ((c.PLL & 3) === 3 && this.cyc < c.hse) this.warn('PLL ligado sem o cristal pronto'); if ((c.PLL >> 8 & 127) !== 8 || (c.PLL >>> 29) !== 1) this.warn('PLL fora de 64 MHz'); } if (!(v & 1 << 24)) c.pll = INF;
          c.CR = v & ~(1 << 17 | 1 << 25); return;
        case 8: c.CFGR = v & 7; if ((v & 7) === 2) { if (this.cyc < c.pll) this.warn('troca para o PLL antes da hora'); if ((this.acr & 7) < 2) this.warn('64 MHz com espera insuficiente na flash'); this.k = 1; } return;
        case 12: c.PLL = v; return; case 0x34: c.IOPENR = v; return; case 0x3C: c.APBENR1 = v; return; case 0x40: c.APBENR2 = v; return; case 0x58: c.CCIPR2 = v; return;
        case 0x60: if (v & 1 << 23) this.csr = 0; } return; }
      case 0x40022000: if (off === 0) this.acr = v; return;
      case 0x40021800:
        if (off >= 0x60 && off < 0x70) this.exti.CR[(off - 0x60) >> 2] = v;
        else if (off === 4) this.exti.FTSR = v; else if (off === 0x10) this.exti.FPR &= ~v; else if (off === 0x80) this.exti.IMR = v;
        return;
      case 0x40003000: { const w = this.wdg;
        if (off === 0) { if (v === 0xCCCC) w.on = true; if (v === 0x5555) w.unlocked = true; if (v === 0xAAAA) { w.unlocked = false; if (this.fed) this.stats.maxLoop = Math.max(this.stats.maxLoop, this.cyc - this.fed); this.fed = this.cyc; if (w.on) w.t = this.cyc + (w.RLR + 1) * (4 << w.PR) * HZ / 32000; } }
        else if (w.unlocked) { if (off === 4) w.PR = v & 7; if (off === 8) w.RLR = v & 0xfff; w.busy = this.cyc + 160 * US; }
        return; }
      case 0x40012400: { const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return;
        switch (off) {
          case 0: d.ISR &= ~v; break; case 12: d.CFGR1 = v; break; case 0x10: d.CFGR2 = v; break; case 0x14: d.SMPR = v; break; case 0x308: d.CCR = v; break;
          case 0x28: d.CHSELR = v; d.what = 1; d.t = this.cyc + 32; break;
          case 8:
            if (v & 1 << 31) { if (!(v & 1 << 28)) this.warn('ADC calibrado sem regulador'); d.CR = v; d.what = 2; d.t = this.cyc + 164 * 4; }
            else if (v & 4) { if (!(d.ISR & 1)) this.warn('ADC iniciado antes de ficar pronto'); d.CR = v; d.seq = []; for (let k = 0; k < 19; k++) if (d.CHSELR >> k & 1) d.seq.push(k); this.convert(); }
            else { if (v & 1 && !(d.CR & 1)) { d.what = 4; d.t = this.cyc + 128; } d.CR = v; }
        } return; }
      case 0x40013800: if (this.clocked('USART1', this.rcc.APBENR2 & 1 << 14)) this.uWrite(this.u1, off, v); return;
      case 0x40004400: if (this.clocked('USART2', this.rcc.APBENR1 & 1 << 17)) this.uWrite(this.u2, off, v); return;
      case 0x40006400: if (this.clocked('FDCAN', this.rcc.APBENR1 & 1 << 12)) this.fdWrite(off, v); return;
      case 0x4000B400: if (off < 848) this.fd.ram[off >> 2] = v; return;
    }
  }
  coreRead(a) {
    const n = this.nvic;
    if (a === 0xE000E010) return this.sys.ctrl; if (a === 0xE000E014) return this.sys.load; if (a === 0xE000E100) return n.en;
    if (a >= 0xE000E400 && a < 0xE000E420) return n.ipr[(a - 0xE000E400) >> 2]; if (a === 0xE000ED20) return n.shpr3;
    return 0;
  }
  coreWrite(a, v) {
    const n = this.nvic, s = this.sys;
    if (a === 0xE000E010) { s.ctrl = v; s.t = v & 1 ? this.cyc + s.load + 1 : INF; }
    else if (a === 0xE000E014) s.load = v & 0xffffff;
    else if (a === 0xE000E100) n.en |= v; else if (a === 0xE000E180) n.en &= ~v;
    else if (a >= 0xE000E400 && a < 0xE000E420) n.ipr[(a - 0xE000E400) >> 2] = v; else if (a === 0xE000ED20) n.shpr3 = v;
    else if (a === 0xE000ED0C && (v >>> 16) === 0x05FA && v & 4) { this.reset(1 << 28, 'Reset pedido pelo próprio firmware'); this.didReset = true; }
  }

  /* ---------- ADC ---------- */
  convert() { const d = this.adc, s = [1.5, 3.5, 7.5, 12.5, 19.5, 39.5, 79.5, 160.5][d.SMPR & 7]; d.what = 3; d.t = this.cyc + (s + 12.5) * [1, 2, 4, 1][d.CFGR2 >>> 30]; this.nextEv = 0; }
  sample(ch) {
    let mv = 0;
    if (ch === 13) { if (!(this.adc.CCR & 1 << 22)) this.warn('referência interna desligada'); mv = VREF_CAL * 3000 / 4095; }
    else if (ch === 0) { if ((this.gpio[0].MODER & 3) !== 3) this.warn('PA0 fora do modo analógico'); mv = this.board.vs * 1000; }
    return Math.max(0, Math.min(4095, Math.round(mv / (this.board.v33 * 1000) * 4095) + this.noise()));
  }

  /* ---------- seriais ---------- */
  uBits(u) { return u.CR1 & 1 << 12 ? 11 : 10; }
  uRead(u, off) {
    switch (off) { case 0: return u.CR1; case 4: return u.CR2; case 8: return u.CR3; case 12: return u.BRR; case 20: return u.RTOR; case 28: return u.ISR; case 36: u.ISR &= ~32; this.dirty = this.chk = true; return u.RDR; default: return 0; }
  }
  uWrite(u, off, v) {
    if (off === 0) { u.CR1 = v; if (!(v & 1)) { u.ISR = 0xC0; u.rto = INF; } } else if (off === 4) u.CR2 = v; else if (off === 8) u.CR3 = v; else if (off === 12) u.BRR = v; else if (off === 20) u.RTOR = v;
    else if (off === 32) u.ISR &= ~(v & 0x84f);
    else if (off === 40) { u.ISR &= ~0xC0; if (u.shift < 0) this.uStart(u, v & 255); else u.hold = v & 255; }
  }
  uStart(u, b) {
    const guard = u === this.u2 && u.CR3 & 1 << 14 && !u.de ? (u.CR1 >> 21 & 31) / 16 : 0;
    u.shift = b; u.hold = -1; u.ISR |= 0x80; u.ISR &= ~0x40; u.t = this.cyc + (this.uBits(u) + guard) * u.BRR;
    if (u === this.u2) { u.de = true; u.deT = INF; this.rede.byte(this, b, this.cyc + guard * u.BRR, u.BRR); }
  }
  uDone(u) {
    const b = u.shift; u.shift = -1;
    if (u === this.u1) this.onSerial(String.fromCharCode(b));
    if (u.hold >= 0) this.uStart(u, u.hold); else { u.ISR |= 0x40; u.t = INF; if (u === this.u2) u.deT = this.cyc + (u.CR1 >> 16 & 31) / 16 * u.BRR; }
    this.chk = true;
  }
  /* byte que chega pelo RS-485; ok = falso se a velocidade não bate ou se houve colisão */
  recebe(b, ok) {
    const u = this.u2; if (!this.powered || (u.CR1 & 5) !== 5 || u.de) return;
    this.dirty = this.chk = true; this.nextEv = 0;
    if (!ok) { u.ISR |= 2; b ^= 0xa5; }
    if (u.ISR & 32) u.ISR |= 8; else { u.RDR = b; u.ISR |= 32; }
    if (u.CR2 & 1 << 23) u.rto = this.cyc + (u.RTOR & 0xffffff) * u.BRR;
  }

  /* ---------- CAN ---------- */
  bitTime() { const n = this.fd.NBTP; return ((n >> 16 & 511) + 1) * ((n >> 8 & 255) + (n & 127) + 3); }
  fdRead(off) {
    const f = this.fd;
    switch (off) {
      case 0x18: return f.CCCR; case 0x1C: return f.NBTP; case 0x40: return Math.min(255, f.tec) | f.rec << 8;
      case 0x44: return (f.bo ? 128 : 0) | (f.tec >= 96 || f.rec >= 96 ? 64 : 0) | (f.tec >= 128 || f.rec >= 128 ? 32 : 0);
      case 0x80: return f.RXGFC; case 0x90: return f.n | f.get << 8 | (f.get + f.n) % 3 << 16 | (f.n === 3 ? 1 << 24 : 0);
      case 0xC0: return f.TXBC; case 0xC4: return 3 - f.pend.length | f.put << 16 | (f.pend.length === 3 ? 1 << 21 : 0);
      case 0xC8: return f.pend.reduce((m, k) => m | 1 << k, 0); default: return 0;
    }
  }
  fdWrite(off, v) {
    const f = this.fd, cfg = (f.CCCR & 3) === 3;
    switch (off) {
      case 0x18: { const was = f.CCCR & 1; f.CCCR = v & 0xffff & (v & 1 ? -1 : ~2);
        if (was && !(v & 1)) f.joinT = this.cyc + (f.bo ? 129 * 11 : 11) * this.bitTime(); if (v & 1) f.joinT = INF; break; }
      case 0x1C: if (cfg) f.NBTP = v; else this.warn('NBTP escrito fora da configuração'); break;
      case 0x80: if (cfg) f.RXGFC = v; else this.warn('RXGFC escrito fora da configuração'); break;
      case 0xC0: if (cfg) f.TXBC = v; break;
      case 0x94: if (f.n && (v & 3) === f.get) { f.get = (f.get + 1) % 3; f.n--; } break;
      case 0xCC: for (let k = 0; k < 3; k++) if (v >> k & 1 && !f.pend.includes(k)) { f.pend.push(k); f.put = (k + 1) % 3; } break;
      case 0xD0: f.cancel |= v & 7; if (!this.rede.enviando(this)) this.cancel(); break;
    }
  }
  cancel() { const f = this.fd; if (!f.cancel) return; const n = f.pend.length; f.pend = f.pend.filter((k) => !(f.cancel >> k & 1)); f.cancel = 0; if (n !== f.pend.length) this.log('bus', 'CAN: quadro antigo descartado, ninguém confirmou'); }
  canAtivo() { const f = this.fd; return this.powered && this.world.cable && !(f.CCCR & 1) && f.joinT === INF && (this.gpio[2].ODR >> 13 & 1) === 0; }
  canTaxa() { return Math.round(HZ / this.bitTime()); }
  canProximo() { /* quadro mais antigo na fila de envio */
    const f = this.fd; if (!f.pend.length) return null;
    const k = f.pend[0], e = 158 + 18 * k, n = Math.min(8, f.ram[e + 1] >> 16 & 15), d = [];
    for (let x = 0; x < n; x++) d.push(f.ram[e + 2 + (x >> 2)] >>> (8 * (x & 3)) & 255);
    return { k, id: f.ram[e] >> 18 & 0x7ff, d };
  }
  canEnviado(k) { const f = this.fd; f.pend = f.pend.filter((x) => x !== k); if (f.tec) f.tec--; this.dirty = true; this.cancel(); }
  canFalhou(bit) { /* sem confirmação o contador para em 128; erro de bit segue até 256 */
    const f = this.fd; this.dirty = true; if (f.tec < 128 || bit) f.tec += 8;
    if (f.tec >= 256) { f.bo = true; f.CCCR |= 1; f.pend = []; f.put = 0; this.log('bus', 'CAN: 32 erros seguidos, o módulo saiu da rede (bus-off)'); }
    this.cancel();
  }
  canRecebe(id, d) {
    const f = this.fd, e = f.ram[0]; if (f.rec) f.rec--; this.dirty = true;
    if ((f.RXGFC >> 16 & 31) === 0 || (e >>> 30) !== 1 || (e >>> 27 & 7) !== 1 || ((e >> 16 & 0x7ff) !== id && (e & 0x7ff) !== id)) return;
    if (f.n === 3) { this.log('bus', 'CAN: fila de recepção cheia, quadro perdido'); return; }
    const p = 44 + 18 * ((f.get + f.n) % 3); f.ram[p] = id << 18; f.ram[p + 1] = d.length << 16; f.ram[p + 2] = f.ram[p + 3] = 0;
    d.forEach((b, x) => { f.ram[p + 2 + (x >> 2)] |= b << (8 * (x & 3)); }); f.n++;
  }
  isCan() { return !!(this.world.dip & 128); }
  addr() { return this.world.dip & 63; }

  /* ---------- tempo ---------- */
  events() {
    const E = this.ev;
    for (let guard = 0; guard < 60; guard++) {
      const c = this.cyc; let did = false;
      if (this.powered) {
        const s = this.sys, d = this.adc, w = this.wdg, a = this.u1, b = this.u2, f = this.fd;
        if (s.t <= c) { s.t += s.load + 1; if (s.ctrl & 2) { s.pend = true; this.chk = true; } did = true; }
        if (d.t <= c) { d.t = INF; did = this.dirty = true;
          if (d.what === 1) d.ISR |= 1 << 13; else if (d.what === 2) d.CR &= 0x7fffffff; else if (d.what === 4) d.ISR |= 1;
          else { d.DR = this.sample(d.seq.shift()); d.ISR |= 4; if (!d.seq.length) { d.CR &= ~4; d.ISR |= 8; } else if (!(d.CFGR1 & 1 << 14)) { this.warn('ADC sem WAIT perde amostras'); this.convert(); } } }
        for (const u of [a, b]) { if (u.t <= c) { this.uDone(u); did = this.dirty = true; } if (u.deT <= c) { u.deT = INF; u.de = false; did = true; } }
        if (b.rto <= c) { b.rto = INF; b.ISR |= 0x800; did = this.chk = this.dirty = true; }
        if (f.joinT <= c) { f.joinT = INF; if (f.bo) { f.bo = false; f.tec = f.rec = 0; this.log('bus', 'CAN: o nó voltou ao barramento'); } did = this.dirty = true; }
        if (w.t <= c) { this.csr |= 1 << 29; this.reset(1 << 29, 'Reset pelo watchdog'); did = true; }
      }
      if (E.ocp <= c) { E.ocp = INF; did = true; this.overcurrent(); }
      if (E.retry <= c) { E.retry = INF; did = this.dirty = true; this.loads(); }
      if (E.di <= c) { did = this.dirty = true; while (this.diQ.length && this.diQ[0][0] <= c) { const q = this.diQ.shift(); this.diLevel[q[1]] = q[2]; } E.di = this.diQ.length ? this.diQ[0][0] : INF; }
      if (E.plant <= c) { E.plant += TICK; this.plant(); did = true; }
      if (E.hist <= c) { E.hist += HZ / 100; this.record(); did = true; }
      if (!did) break;
    }
    let n = Math.min(E.ocp, E.retry, E.di);
    if (this.powered) n = Math.min(n, this.sys.t, this.adc.t, this.u1.t, this.u2.t, this.u2.deT, this.u2.rto, this.fd.joinT, this.wdg.t);
    this.nextFirm = n; this.nextEv = Math.min(n, E.plant, E.hist);
  }

  /* ---------- placa: alimentação, entradas e saídas ---------- */
  loads() { /* corrente em cada saída; a proteção do DRV8803 atua após 3,5 us acima de 3 A */
    const b = this.board, d = this.drv, ok = b.v > 7.5 && !this.world.hot && this.cyc >= d.off; let over = false; b.itot = 0;
    for (let k = 0; k < 4; k++) { const on = ok && this.outs >> k & 1; d.on[k] = on ? 1 : 0; const i = on ? b.v / (CARGAS[this.world.load[k]].r + 0.5) : 0; b.i[k] = Math.min(i, 3); b.itot += b.i[k]; if (i > 3) over = true; }
    if (over && this.ev.ocp === INF) { this.ev.ocp = this.cyc + 3.5 * US; this.nextEv = 0; } if (!over) this.ev.ocp = INF;
  }
  overcurrent() { const was = this.faultLow(); this.drv.off = this.cyc + 1200 * US; this.ev.retry = this.drv.off; this.log('saida', 'DRV8803: curto na saída, desligou em 3,5 µs'); this.loads(); this.faultEdge(was); }
  plant() {
    const b = this.board, w = this.world, dt = TICK / HZ, C = 51e-6;
    /* Q1 bloqueia a entrada invertida; F1 e cabo somam 0,3 ohm; o buck consome 0,43 W */
    const vs = w.power && !w.reversed ? w.vin : 0, g = vs > 0.5 ? 1 / 0.3 : 0, ib = b.v > 3 ? (this.powered ? 0.43 : 0.02) / b.v : b.v / 1e4;
    b.v = Math.max(0, (C / dt * b.v + g * vs - ib - b.itot) / (C / dt + g)); b.iin = g * (vs - b.v);
    b.vs += (Math.min(b.v / 19, 3.6) - b.vs) * dt / 0.95e-3;
    if (this.outs || b.itot) this.loads();
    if (!this.powered) {
      b.v33 = Math.max(0, b.v33 - dt * 400);
      if (b.v > 3.8) { if (b.buckT === INF) b.buckT = this.cyc + 4 * MS; if (this.cyc >= b.buckT) { b.buckT = INF; b.v33 = 3.3; this.csr = 0; for (let k = 0; k < this.ram.length; k += 4) { this.seed = (this.seed * 1103515245 + 12345) & 0x7fffffff; this.m32[k >> 2] = this.seed; } this.reset(1 << 27, 'Placa energizada: o microcontrolador parte'); } } else b.buckT = INF;
    } else if (b.v < 3.6) { b.v33 = Math.max(0, b.v - 0.3); if (b.v33 < 2) { this.log('reset', 'Faltou energia: a placa apagou'); this.halt(); } }
    else b.v33 = 3.3;
  }
  record() {
    const s = this.node(); let di = 0, on = 0; for (let k = 0; k < 4; k++) { if (this.world.di[k]) di |= 1 << k; if (this.drv.on[k]) on |= 1 << k; }
    this.history.push({ t: this.ms / 1000, vin: this.board.v, i: this.board.itot, di, on, fw: this.powered ? s.inputs : 0, err: this.powered && s.flags & 0xbf ? 1 : 0 });
    if (this.history.length > 3000) this.history.shift();
    if (this.powered && this.ms > 30 && s.flags !== this.lastFlags) { const was = this.lastFlags || 0; for (let k = 0; k < 7; k++) if ((s.flags ^ was) >> k & 1) this.log(s.flags >> k & 1 ? 'falha' : 'estado', (s.flags >> k & 1 ? 'Aviso ligado: ' : 'Aviso desligado: ') + FLAGS[k][1]); this.lastFlags = s.flags; }
    if (!this.powered) this.lastFlags = 0;
  }
  /* estado interno do firmware (variável node), só para mostrar e conferir */
  node() {
    const a = 0x11c, m = this.ram, fixed = m[a + 30];
    return { inputs: m[a], command: m[a + 5], outputs: m[a + 6], enabled: !!m[a + 7], latched: !!m[a + 8], faults: this.m16[(a + 10) >> 1], vin: this.m32[(a + 16) >> 2], vinOk: !!m[a + 21], alive: !!m[a + 22], timeout: this.m16[(a + 28) >> 1], up: this.m32[(a + 32) >> 2],
      flags: fixed | (m[a + 8] ? 1 : 0) | (m[a + 21] ? 0 : 2) | (m[a + 22] ? 0 : 4) };
  }

  /* ---------- comandos da tela ---------- */
  setInput(k, on) { if (this.world.di[k] === on) return; this.world.di[k] = on; this.diQ.push([this.cyc + (on ? 60 : 450) * US, k, on ? 0 : 1]); this.diQ.sort((a, b) => a[0] - b[0]); this.ev.di = this.diQ[0][0]; this.nextEv = 0; }
  pulse(k, ms) { const on = this.world.di[k]; const c = this.cyc; this.diQ.push([c + 60 * US, k, on ? 1 : 0], [c + (ms + 0.4) * MS, k, on ? 0 : 1]); this.diQ.sort((a, b) => a[0] - b[0]); this.ev.di = this.diQ[0][0]; this.nextEv = 0; }
  setLoad(k, kind) { this.world.load[k] = kind; this.loads(); }
  setHot(on) { const was = this.faultLow(); this.world.hot = on; this.loads(); this.faultEdge(was); this.nextEv = 0; }
  setXtal(on) { this.world.xtal = on; const c = this.rcc; if (!on && this.powered && c.CR & 1 << 19) { c.CR &= ~(1 << 19); this.nmi = this.chk = true; this.dirty = true; } }
  pressReset() { if (this.powered) this.reset(0, 'Botão RESET'); }
  power(on) { this.world.power = on; this.log('reset', on ? '24 V ligados' : '24 V desligados'); }
}
