/* Simulador do STM32G031 (Cortex-M0+) e da placa da fonte USB-C PD.
 * Executa o binário real do firmware, instrução por instrução. */
'use strict';
const HZ = 16000000, INF = Infinity, TICK = 160, DT = TICK / HZ; /* placa: passos de 10 us */
const VREF_CAL = 1655;

const LEVEL_MV = [5000, 9000, 12000, 15000, 20000];
const STATES = ['NEGOCIANDO', 'PRONTA', 'ARMANDO', 'LIGANDO', 'LIGADA', 'FALHA'];
const FAULTS = ['NENHUMA', 'SOBRECORRENTE', 'SUBTENSAO', 'SOBRETENSAO', 'VBUS FORA', 'SEM NEGOCIACAO', 'SEM MEDICAO', 'RETORNO DE CARGA'];

/* Corrente máxima por tensão (A); cc = tensão no pino CC pelo anúncio de corrente. */
const CHARGERS = {
  pd65: { name: 'PD 65 W (sem 12 V)', amps: { 5000: 3, 9000: 3, 15000: 3, 20000: 3.25 }, cc: 1680, pd: true },
  pd100: { name: 'PD 100 W (com 12 V)', amps: { 5000: 3, 9000: 3, 12000: 3, 15000: 3, 20000: 5 }, cc: 1680, pd: true },
  pd30: { name: 'PD 30 W', amps: { 5000: 3, 9000: 3, 12000: 2.5, 15000: 2, 20000: 1.5 }, cc: 1680, pd: true },
  usb3: { name: 'USB-C 5 V 3 A, sem PD', amps: { 5000: 3 }, cc: 1680, pd: false },
  usb15: { name: 'USB-C 5 V 1,5 A, sem PD', amps: { 5000: 1.5 }, cc: 920, pd: false },
  usba: { name: 'USB comum 5 V 0,5 A', amps: { 5000: 1 }, cc: 410, pd: false },
};

class Simulator {
  constructor(bin) {
    this.flash = new Uint8Array(65536).fill(255);
    this.flash.set(bin);
    this.f16 = new Uint16Array(this.flash.buffer);
    this.f32 = new Uint32Array(this.flash.buffer);
    this.ram = new Uint8Array(8192);
    this.m16 = new Uint16Array(this.ram.buffer);
    this.m32 = new Uint32Array(this.ram.buffer);
    this.r = new Int32Array(16);
    this.cyc = 0;
    this.instructions = 0;
    this.csr = 0;
    this.onLog = () => {};
    this.onSerial = () => {};
    this.warned = new Set();
    this.warnings = [];
    this.seed = 12345;
    /* Mundo externo, comandado pela tela */
    this.world = { charger: 'pd65', plugged: true, loadA: 0, short: false, cap: false, ext: false,
      inaMute: false, oledMute: false, button: false };
    this.board = { vbus: 0, vout: 0, iout: 0, isrc: 0, gate: 0, vset: 0, vtarget: 0, vcap: 0, v33: 0, sinkT: 0, req: -1, reqT: 0, nego: 0,
      pg: false, powered: false, buckT: INF, ccDip: 0, over: 0, offUntil: 0, plugT: 0 };
    this.enc = { queue: 0, phase: 0, t: INF, cnt: 0, sw: true, bounce: [] };
    this.fast = { n: 3000, v: new Float32Array(3000), o: new Float32Array(3000), i: new Float32Array(3000), g: new Uint8Array(3000), p: 0 };
    this.capture = null; this.capArm = null;
    this.stats = { minSp: 0x20002000, resets: 0, maxLoop: 0, awake: 0 };
    this.tPlant = TICK; this.tHist = HZ / 100;
    this.history = []; this.sumV = 0; this.sumI = 0; this.peakI = 0; this.sumN = 0;
    this.lastState = -1;
    this.ledS = 0; this.ledO = 0; this.outEn = false;
    this.oled = this.newOled();
    this.ina = this.newIna();
    this.halt();
  }
  get ms() { return this.cyc / (HZ / 1000); }
  log(kind, text) { this.onLog(this.ms, kind, text); }
  warn(text) { if (!this.warned.has(text)) { this.warned.add(text); this.warnings.push(text); this.log('aviso', text); } }
  noise() { this.seed = (this.seed * 1103515245 + 12345) & 0x7fffffff; return ((this.seed >> 16) % 5) - 2; }

  /* ---------- processador ---------- */
  halt() { /* sem alimentação */
    this.powered = false;
    this.resetPeripherals();
    this.nextEv = 0;
  }
  reset(flags, why) {
    this.resetPeripherals();
    this.csr |= flags | 1 << 26;
    this.powered = true;
    this.r.fill(0);
    this.r[13] = this.f32[0]; this.pc = this.f32[1] & ~1;
    this.N = this.Z = this.C = this.V = 0;
    this.primask = 0; this.active = []; this.fed = 0; this.sleep = false; this.chk = false;
    this.stats.resets++;
    this.nextEv = 0;
    this.log('reset', why);
  }
  resetPeripherals() {
    const old = this.gpio;
    this.gpio = [0, 1, 2].map((k) => ({ MODER: k ? -1 : 0xEBFFFFFF | 0, OTYPER: 0, PUPDR: 0, ODR: 0, AFR: [0, 0], OSP: 0 }));
    this.rcc = { IOPENR: 0, APBENR1: 0, APBENR2: 0, CCIPR: 0, RST1: 0, RST2: 0 };
    this.sys = { ctrl: 0, load: 0, t: INF, pend: false, start: 0 };
    this.nvic = { en: 0, ipr: new Int32Array(8), shpr3: 0 };
    this.exti = { FTSR: 0, FPR: 0, IMR: 0, CR: [0, 0, 0, 0] };
    this.tim = { CCMR1: 0, SMCR: 0, ARR: 0xffff, CR1: 0 };
    this.enc.cnt = 0;
    this.wdg = { on: false, PR: 0, RLR: 0xfff, unlocked: false, busy: 0, t: INF };
    this.adc = { ISR: 0, CR: 0, CFGR2: 0, SMPR: 0, CHSELR: 0, CCR: 0, DR: 0, t: INF, what: 0 };
    this.uart = { CR1: 0, BRR: 0, TXE: 1, TC: 1, RXNE: 0, RDR: 0, hold: -1, shift: -1, t: INF, rxq: (this.uart && this.uart.rxq) || [], rxT: INF, ORE: 0 };
    this.i2cReset();
    if (old) this.pinsChanged();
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
    if (top === 0x2000 && (a & 0xffff) < 8192) {
      a &= 0x1fff; return n === 4 ? this.m32[a >> 2] | 0 : n === 2 ? this.m16[a >> 1] : this.ram[a];
    }
    if (top === 0x0800) { a &= 0xffff; return n === 4 ? this.f32[a >> 2] | 0 : n === 2 ? this.f16[a >> 1] : this.flash[a]; }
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
    if (top === 0x2000 && (a & 0xffff) < 8192) {
      a &= 0x1fff; if (n === 4) this.m32[a >> 2] = v; else if (n === 2) this.m16[a >> 1] = v; else this.ram[a] = v;
    } else if (top === 0x4000 || top === 0x4001 || top === 0x4002 || top === 0x5000 || top === 0xE000) {
      if (n !== 4) this.warn('registrador escrito com largura errada em 0x' + a.toString(16));
      this.chk = true; this.nextEv = 0; this.pw(a, v | 0);
    } else this.fault('escrita em endereço inválido 0x' + a.toString(16));
  }
  fault(why) { this.warn('HardFault: ' + why); this.hard = true; this.chk = true; return 0; }
  levels() { /* pedidos de interrupção ativos agora */
    let p = 0;
    if (this.exti.FPR & this.exti.IMR & 0xfff0) p |= 1 << 7;
    const u = this.uart;
    if ((u.TXE && u.CR1 & 128) || ((u.RXNE || u.ORE) && u.CR1 & 32)) p |= 1 << 28;
    return p & this.nvic.en;
  }
  takeIrq() {
    this.chk = false;
    let cur = 4;
    for (const a of this.active) cur = Math.min(cur, a.prio);
    let num = 0, prio = cur;
    if (this.hard) { this.hard = false; num = 3; prio = -1; } else {
      const p = this.levels();
      if (this.sys.pend) { const q = this.nvic.shpr3 >>> 30; if (q < prio) { prio = q; num = 15; } }
      for (const irq of [7, 28]) if (p >>> irq & 1) {
        const q = this.nvic.ipr[irq >> 2] >>> ((irq & 3) * 8 + 6) & 3;
        if (q < prio) { prio = q; num = 16 + irq; }
      }
      if (!num) return;
      this.sleep = false; /* WFI acorda mesmo com PRIMASK */
      if (this.primask) { this.chk = false; return; }
    }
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
    if (num === 3) this.log('falha', 'HardFault: o firmware entra em pânico e reinicia');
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
      if (this.sleep) { this.cyc = Math.max(this.cyc, Math.min(this.nextEv, until)); continue; }
      const pc = this.pc;
      if ((pc >>> 16) !== 0x0800) { this.fault('execução fora da flash em 0x' + (pc >>> 0).toString(16)); this.pc = 0x08000000; continue; }
      const i = f16[(pc & 0xffff) >> 1], d = i & 7, m = i >> 3 & 7, o = i >> 6 & 31, P = pc + 4;
      let nx = pc + 2; this.cyc++; this.instructions++; this.stats.awake++;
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
          } else if (i === 0xBF30) { this.sleep = true; this.chk = true; }
          else if (h === 15) { /* NOP */ }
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
          const j = f16[((pc + 2) & 0xffff) >> 1];
          if ((j & 0xD000) === 0xD000) {
            const S = i >> 10 & 1, I1 = 1 ^ (j >> 13 & 1) ^ S, I2 = 1 ^ (j >> 11 & 1) ^ S;
            r[14] = (pc + 4) | 1; this.cyc += 2;
            nx = P + ((S << 24 | I1 << 23 | I2 << 22 | (i & 0x3ff) << 12 | (j & 0x7ff) << 1) << 7 >> 7);
          } else if (i === 0xF3BF) nx = pc + 4; /* DSB, DMB, ISB */
          else this.fault('instrução de 32 bits desconhecida ' + i.toString(16) + ' ' + j.toString(16));
        }
      }
      if (this.hard) { this.takeIrq(); continue; }
      if (this.didReset) { this.didReset = false; continue; }
      this.pc = nx;
    }
  }

  /* ---------- registradores ---------- */
  clocked(name, ok) { if (!ok) this.warn(name + ' usado com o relógio desligado'); return ok; }
  pinIn(p) { /* níveis externos */
    const g = this.gpio[p], b = this.board; let v = 0;
    if (p === 0) { v = 1 << 3; if (!b.pg) v |= 1 << 15; const e = [[1, 1], [0, 1], [0, 0], [1, 0]][this.enc.phase]; v |= e[0] << 6 | e[1] << 7; }
    else if (p === 1) { v = (this.enc.sw ? 2 : 0) | 1 << 6 | 1 << 7; if (!(g.MODER >>> 6 & 3)) v |= 8; }
    else if (!this.ina.alert) v = 1 << 6;
    for (let k = 0; k < 16; k++) { const m = g.MODER >>> (2 * k) & 3; if (m === 3) v &= ~(1 << k); else if (m === 1) v = v & ~(1 << k) | g.ODR & 1 << k; }
    return v;
  }
  pinsChanged() {
    const a = this.gpio[0], out = (a.MODER >>> 16 & 3) === 1 && !!(a.ODR & 256);
    this.ledS = (a.MODER >>> 22 & 3) === 1 && a.ODR & 1 << 11 ? 1 : 0;
    this.ledO = (a.MODER >>> 24 & 3) === 1 && a.ODR & 1 << 12 ? 1 : 0;
    if (out !== this.outEn) {
      this.outEn = out;
      this.log('saida', out ? 'OUT_EN = 1: saída ligada' : 'OUT_EN = 0: saída desligada');
      this.trigger(out ? 'A saída ligou' : 'A saída desligou');
    }
  }
  trigger(why) { if (!this.capArm) this.capArm = { left: 600, why, t: this.ms, off: 0 }; }
  pr(a) {
    this.cyc += (a >>> 16) === 0x5000 ? -1 : 0;
    const off = a & 0x3ff;
    if ((a >>> 16) === 0x5000) {
      const p = a >> 10 & 63; if (p > 2 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return 0;
      const g = this.gpio[p];
      switch (off) { case 0: return g.MODER; case 4: return g.OTYPER; case 12: return g.PUPDR; case 16: return this.pinIn(p); case 20: return g.ODR; case 32: return g.AFR[0]; case 36: return g.AFR[1]; default: return 0; }
    }
    if ((a >>> 16) === 0xE000) return this.coreRead(a);
    switch (a & ~0x3ff) {
      case 0x40021000: switch (off) {
        case 0x34: return this.rcc.IOPENR; case 0x3C: return this.rcc.APBENR1; case 0x40: return this.rcc.APBENR2; case 0x54: return this.rcc.CCIPR;
        case 0x2C: return this.rcc.RST1; case 0x30: return this.rcc.RST2; case 0x60: return this.csr; default: return 0; }
      case 0x40021800: if (off >= 0x60 && off < 0x70) return this.exti.CR[(off - 0x60) >> 2];
        return off === 4 ? this.exti.FTSR : off === 0x10 ? this.exti.FPR : off === 0x80 ? this.exti.IMR : 0;
      case 0x40000400: this.clocked('TIM3', this.rcc.APBENR1 & 2); return off === 0x24 ? this.enc.cnt & 0xffff : 0;
      case 0x40003000: return off === 0xC ? (this.cyc < this.wdg.busy ? 3 : 0) : off === 4 ? this.wdg.PR : off === 8 ? this.wdg.RLR : 0;
      case 0x40012400: {
        const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return 0;
        switch (off) { case 0: return d.ISR; case 8: return d.CR; case 0x10: return d.CFGR2; case 0x14: return d.SMPR; case 0x28: return d.CHSELR; case 0x40: d.ISR &= ~4; return d.DR; case 0x308: return d.CCR; default: return 0; }
      }
      case 0x40004400: {
        const u = this.uart; if (!this.clocked('USART2', this.rcc.APBENR1 & 1 << 17)) return 0;
        switch (off) { case 0: return u.CR1; case 0xC: return u.BRR; case 0x1C: return u.ORE << 3 | u.RXNE << 5 | u.TC << 6 | u.TXE << 7; case 0x24: u.RXNE = 0; this.chk = true; return u.RDR; default: return 0; }
      }
      case 0x40005400: if (!this.clocked('I2C1', this.rcc.APBENR1 & 1 << 21)) return 0; return this.i2cRead(off);
      default: return 0;
    }
  }
  pw(a, v) {
    const off = a & 0x3ff;
    if ((a >>> 16) === 0x5000) {
      const p = a >> 10 & 63; if (p > 2 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return;
      const g = this.gpio[p];
      switch (off) {
        case 0: g.MODER = v; break; case 4: g.OTYPER = v & 0xffff; break; case 12: g.PUPDR = v; break;
        case 20: g.ODR = v & 0xffff; break; case 24: g.ODR = (g.ODR & ~(v >>> 16) | v & 0xffff) & 0xffff; break;
        case 32: g.AFR[0] = v; break; case 36: g.AFR[1] = v; break;
      }
      if (p === 1 && (g.MODER >>> 6 & 3) === 1 && !(g.OTYPER & 8)) this.warn('CFG1 em push-pull: proibido pelo projeto');
      this.pinsChanged(); return;
    }
    if ((a >>> 16) === 0xE000) return this.coreWrite(a, v);
    switch (a & ~0x3ff) {
      case 0x40021000: switch (off) {
        case 0x34: this.rcc.IOPENR = v; break; case 0x3C: this.rcc.APBENR1 = v; break; case 0x40: this.rcc.APBENR2 = v; break; case 0x54: this.rcc.CCIPR = v; break;
        case 0x2C: this.rcc.RST1 = v; if (v & 1 << 21) this.i2cReset(); break;
        case 0x30: this.rcc.RST2 = v; if (v & 1 << 20) this.adc = { ISR: 0, CR: 0, CFGR2: 0, SMPR: 0, CHSELR: 0, CCR: 0, DR: 0, t: INF, what: 0 }; break;
        case 0x60: if (v & 1 << 23) this.csr = 0; break; } return;
      case 0x40021800:
        if (off >= 0x60 && off < 0x70) this.exti.CR[(off - 0x60) >> 2] = v;
        else if (off === 4) this.exti.FTSR = v; else if (off === 0x10) this.exti.FPR &= ~v; else if (off === 0x80) this.exti.IMR = v;
        return;
      case 0x40000400: if (!this.clocked('TIM3', this.rcc.APBENR1 & 2)) return;
        if (off === 0) this.tim.CR1 = v; else if (off === 8) this.tim.SMCR = v; else if (off === 0x18) this.tim.CCMR1 = v; else if (off === 0x2C) this.tim.ARR = v; return;
      case 0x40003000: { const w = this.wdg;
        if (off === 0) { if (v === 0xCCCC) w.on = true; if (v === 0x5555) w.unlocked = true; if (v === 0xAAAA) { w.unlocked = false; if (this.fed) this.stats.maxLoop = Math.max(this.stats.maxLoop, this.cyc - this.fed); this.fed = this.cyc; if (w.on) w.t = this.cyc + (w.RLR + 1) * (4 << w.PR) * HZ / 32000; } }
        else if (w.unlocked) { if (off === 4) w.PR = v & 7; if (off === 8) w.RLR = v & 0xfff; w.busy = this.cyc + 5 * 128 * HZ / 32000 / 25; }
        return; }
      case 0x40012400: { const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return;
        switch (off) {
          case 0: d.ISR &= ~v; break; case 0x10: d.CFGR2 = v; break; case 0x14: d.SMPR = v; break; case 0x308: d.CCR = v; break;
          case 0x28: d.CHSELR = v; d.what = 1; d.t = this.cyc + 8; break;
          case 8:
            if (v & 1 << 31) { if (!(v & 1 << 28)) this.warn('ADC calibrado sem regulador'); d.CR = v; d.what = 2; d.t = this.cyc + 164; }
            else if (v & 4) { if (!(d.ISR & 1)) this.warn('ADC iniciado antes de ficar pronto'); d.CR = v; const s = [1.5, 3.5, 7.5, 12.5, 19.5, 39.5, 79.5, 160.5][d.SMPR & 7], k = [1, 2, 4, 1][d.CFGR2 >>> 30]; d.what = 3; d.t = this.cyc + (s + 12.5) * k; }
            else { if (v & 1 && !(d.CR & 1)) { d.what = 4; d.t = this.cyc + 32; } d.CR = v; }
        } return; }
      case 0x40004400: { const u = this.uart; if (!this.clocked('USART2', this.rcc.APBENR1 & 1 << 17)) return;
        if (off === 0) u.CR1 = v; else if (off === 0xC) u.BRR = v; else if (off === 0x20) { if (v & 8) u.ORE = 0; }
        else if (off === 0x28) { if (u.shift < 0) { u.shift = v & 255; u.TC = 0; u.t = this.cyc + 10 * u.BRR; } else { u.hold = v & 255; u.TXE = 0; } }
        return; }
      case 0x40005400: if (this.clocked('I2C1', this.rcc.APBENR1 & 1 << 21)) this.i2cWrite(off, v); return;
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

  /* ---------- I2C e os dois dispositivos ---------- */
  i2cReset() { this.i2c = { CR1: 0, TIM: 0, ISR: 1, st: '', t: INF, left: 0, dir: 0, auto: 0, full: false, tx: 0, sh: 0, rx: 0, dev: null }; }
  i2cRead(off) {
    const c = this.i2c;
    if (off === 0x18) return c.ISR; if (off === 0) return c.CR1; if (off === 0x10) return c.TIM;
    if (off === 0x24) { c.ISR &= ~4; const v = c.rx; if (c.st === 'cheio') this.i2cByteIn(); this.nextEv = 0; return v; }
    return 0;
  }
  i2cWrite(off, v) {
    const c = this.i2c;
    if (off === 0) { c.CR1 = v; if (!(v & 1)) { const t = c.TIM; this.i2cReset(); this.i2c.TIM = t; } }
    else if (off === 0x10) c.TIM = v;
    else if (off === 0x18) { if (v & 1) { c.ISR |= 1; c.full = false; } }
    else if (off === 0x1C) c.ISR &= ~(v & 0x3f30);
    else if (off === 0x28) { c.tx = v & 255; c.full = true; c.ISR &= ~3; if (c.st === 'espera') this.i2cLoad(); }
    else if (off === 4 && v & 1 << 13) {
      const g = this.gpio[1];
      if (!(c.CR1 & 1) || (g.MODER >>> 12 & 15) !== 10 || (g.AFR[0] >>> 24) !== 0x66 || !(c.TIM)) this.warn('I2C iniciado sem estar configurado');
      c.dir = v >> 10 & 1; c.left = v >> 16 & 255; c.auto = v >> 25 & 1; c.addr = v >> 1 & 127;
      /* TIMINGR: período = (SCLL + SCLH + 2) x PRESC mais a sincronização */
      const pre = (c.TIM >>> 28) + 1; c.bit = ((c.TIM & 255) + (c.TIM >> 8 & 255) + 2) * pre + 4;
      c.ISR = c.ISR & ~0x40 | 0x8000; c.st = 'endereco'; c.t = this.cyc + 10 * c.bit;
    }
  }
  i2cLoad() { const c = this.i2c; c.sh = c.tx; c.full = false; c.ISR |= 1; if (c.left > 1) c.ISR |= 2; c.st = 'tx'; c.t = this.cyc + 9 * c.bit; }
  i2cEnd() { const c = this.i2c; if (c.auto) { c.st = 'parada'; c.t = this.cyc + 1.5 * c.bit; } else { c.ISR |= 0x40; c.st = 'segura'; c.t = INF; } }
  i2cNack() { const c = this.i2c; c.ISR |= 0x10; c.ISR &= ~2; c.st = 'parada'; c.t = this.cyc + 1.5 * c.bit; }
  i2cByteIn() { const c = this.i2c; c.rx = c.dev.read(); c.ISR |= 4; if (--c.left > 0) { c.st = 'rx'; c.t = this.cyc + 9 * c.bit; } else this.i2cEnd(); }
  i2cEvent() {
    const c = this.i2c; c.t = INF;
    if (c.st === 'endereco') {
      const d = c.addr === 0x40 && !this.world.inaMute ? this.ina : c.addr === 0x3C && !this.world.oledMute ? this.oled : null;
      if (!d) return this.i2cNack();
      c.dev = d; d.start(c.dir);
      if (c.dir) { c.st = 'rx'; c.t = this.cyc + 9 * c.bit; } else { c.st = 'espera'; if (c.left) c.ISR |= 2; }
    } else if (c.st === 'tx') {
      if ((c.dev === this.ina && this.world.inaMute) || (c.dev === this.oled && this.world.oledMute)) return this.i2cNack();
      c.dev.write(c.sh);
      if (--c.left === 0) this.i2cEnd(); else { c.st = 'espera'; if (c.full) this.i2cLoad(); }
    } else if (c.st === 'rx') { if (c.ISR & 4) c.st = 'cheio'; else this.i2cByteIn(); }
    else if (c.st === 'parada') { c.ISR = c.ISR & ~0x8000 | 0x20; c.st = ''; }
  }
  newIna() {
    const s = this;
    return {
      ptr: 0, n: 0, buf: 0, cfg: 0x4127, shunt: 0, bus: 0, mask: 0, limit: 0, alert: false, t: INF, sv: 0, si: 0, sn: 0,
      period() { const ct = [140, 204, 332, 588, 1100, 2116, 4156, 8244], av = [1, 4, 16, 64, 128, 256, 512, 1024];
        return (ct[this.cfg >> 6 & 7] + ct[this.cfg >> 3 & 7]) * av[this.cfg >> 9 & 7] * HZ / 1e6; },
      restart() { this.sv = this.si = this.sn = 0; this.t = s.cyc + this.period(); s.nextEv = 0; },
      start(dir) { this.n = 0; if (dir) { this.buf = this.get(this.ptr); } },
      get(p) {
        switch (p) { case 0: return this.cfg; case 1: return this.shunt & 0xffff; case 2: return this.bus; case 7: return this.limit; case 0xFE: return 0x5449; case 0xFF: return 0x2260;
          case 6: { const v = this.mask; this.mask &= ~0x18; if (this.alert) { this.alert = false; s.log('ina', 'INA226: trava do alerta solta pela leitura'); } return v; }
          default: return 0; } },
      read() { const v = this.n++ ? this.buf & 255 : this.buf >> 8; return v; },
      write(b) {
        if (this.n === 0) this.ptr = b; else if (this.n === 1) this.buf = b;
        else if (this.n === 2) { const v = this.buf << 8 | b; if (this.ptr === 0) { this.cfg = v; this.restart(); } if (this.ptr === 7) this.limit = v; if (this.ptr === 6) this.mask = this.mask & 0x1c | v & 0xfc03; }
        this.n++; },
      convert() {
        const n = this.sn || 1;
        this.shunt = Math.max(-32768, Math.min(32767, Math.round(this.si / n * 4000)));
        this.bus = Math.max(0, Math.min(32767, Math.round(this.sv / n * 800)));
        this.mask |= 8; this.restart();
        const hit = this.mask & 0x8000 && this.shunt > (this.limit << 16 >> 16);
        if (hit && !this.alert) {
          this.alert = true; this.mask |= 16;
          s.log('ina', 'INA226: ALERT em 0, corrente medida ' + (this.shunt / 4000).toFixed(2) + ' A');
          s.trigger('Corte rápido pelo INA226');
          if ((s.exti.CR[1] >> 16 & 255) === 2 && s.exti.FTSR & 64) { s.exti.FPR |= 64; s.chk = true; }
        } else if (!hit && this.alert && !(this.mask & 1)) this.alert = false;
      },
    };
  }
  newOled() {
    return { ram: new Uint8Array(1024), on: false, pump: false, remap: false, scan: false, inv: false, c0: 0, c1: 127, p0: 0, p1: 7, c: 0, p: 0, n: 0, data: false, cmd: 0, args: [], frames: 0,
      start() { this.n = 0; this.args = []; this.cmd = 0; },
      read() { return 0; },
      write(b) {
        if (this.n++ === 0) { this.data = b === 0x40; return; }
        if (this.data) {
          this.ram[this.p * 128 + this.c] = b;
          if (++this.c > this.c1) { this.c = this.c0; if (++this.p > this.p1) this.p = this.p0; }
          return;
        }
        if (!this.cmd) {
          this.need = { 0x20: 1, 0x21: 2, 0x22: 2, 0x81: 1, 0x8D: 1, 0xA8: 1, 0xD3: 1, 0xD5: 1, 0xD9: 1, 0xDA: 1, 0xDB: 1 }[b] || 0;
          if (this.need) { this.cmd = b; this.args = []; return; }
          if (b === 0xAE) this.on = false; if (b === 0xAF) this.on = true; if ((b & 0xFE) === 0xA0) this.remap = !!(b & 1);
          if (b === 0xC0) this.scan = false; if (b === 0xC8) this.scan = true; if ((b & 0xFE) === 0xA6) this.inv = !!(b & 1);
          return;
        }
        this.args.push(b); if (this.args.length < this.need) return;
        const a = this.args;
        if (this.cmd === 0x21) { this.c0 = this.c = a[0]; this.c1 = a[1]; }
        if (this.cmd === 0x22) { this.p0 = this.p = a[0]; this.p1 = a[1]; if (a[0] === 7) this.frames++; }
        if (this.cmd === 0x8D) this.pump = !!(a[0] & 4);
        this.cmd = 0;
      } };
  }

  /* ---------- tempo ---------- */
  events() {
    const c = this.cyc;
    for (let guard = 0; guard < 50; guard++) {
      let did = false;
      if (this.powered) {
        const s = this.sys, d = this.adc, u = this.uart, w = this.wdg;
        if (s.t <= c) { s.t += s.load + 1; if (s.ctrl & 2) { s.pend = true; this.chk = true; } did = true; }
        if (this.i2c.t <= c) { this.i2cEvent(); did = true; }
        if (d.t <= c) { d.t = INF; did = true;
          if (d.what === 1) d.ISR |= 1 << 13; else if (d.what === 2) { d.CR &= 0x7fffffff; } else if (d.what === 4) d.ISR |= 1;
          else { d.CR &= ~4; d.DR = this.sample(d.CHSELR); d.ISR |= 12; } }
        if (u.t <= c) { did = true; this.onSerial(String.fromCharCode(u.shift)); if (u.hold >= 0) { u.shift = u.hold; u.hold = -1; u.TXE = 1; u.t = c + 10 * u.BRR; } else { u.shift = -1; u.TC = 1; u.t = INF; } this.chk = true; }
        if (u.rxq.length && u.rxT === INF && u.CR1 & 4) u.rxT = c + 10 * u.BRR;
        if (u.rxT <= c) { did = true; u.rxT = INF; const b = u.rxq.shift(); if (u.RXNE) u.ORE = 1; else { u.RDR = b; u.RXNE = 1; } this.chk = true; }
        if (w.t <= c) { this.csr |= 1 << 29; this.reset(1 << 29, 'Reset pelo watchdog'); did = true; }
        if (this.ina.t <= c) { if (this.board.v33 > 2.6) this.ina.convert(); else this.ina.restart(); did = true; }
      }
      if (this.enc.t <= c) { this.encStep(); did = true; }
      if (this.enc.bounce.length && this.enc.bounce[0][0] <= c) { this.enc.sw = this.enc.bounce.shift()[1]; did = true; }
      if (this.tPlant <= c) { this.tPlant += TICK; this.plant(); did = true; }
      if (this.tHist <= c) { this.tHist += HZ / 100; this.record(); did = true; }
      if (!did) break;
    }
    let n = Math.min(this.tPlant, this.tHist, this.enc.t, this.enc.bounce.length ? this.enc.bounce[0][0] : INF);
    if (this.powered) n = Math.min(n, this.sys.t, this.i2c.t, this.adc.t, this.uart.t, this.uart.rxT, this.wdg.t, this.ina.t);
    this.nextEv = n;
  }
  sample(ch) {
    const b = this.board, g = this.gpio, an = (p, k) => (g[p].MODER >>> (2 * k) & 3) === 3;
    let mv = 0;
    if (ch === 1 << 13) { if (!(this.adc.CCR & 1 << 22)) this.warn('referência interna desligada'); mv = VREF_CAL * 3000 / 4095; }
    else if (ch === 1) { if (!an(0, 0)) this.warn('PA0 fora do modo analógico'); mv = b.vbus * 1000 / 11; }
    else if (ch === 1 << 4) mv = this.world.plugged ? (b.ccDip > this.ms ? 920 : CHARGERS[this.world.charger].cc) : 0;
    else if (ch === 1 << 8) mv = 0;
    return Math.max(0, Math.min(4095, Math.round(mv / (b.v33 * 1000) * 4095) + this.noise()));
  }
  encStep() { const e = this.enc, dir = Math.sign(e.queue); if (!dir) { e.t = INF; return; }
    e.phase = (e.phase + dir + 4) % 4; if (this.powered && this.tim.CR1 & 1 && (this.tim.SMCR & 7) === 3) e.cnt = (e.cnt + dir) & 0xffff;
    e.queue -= dir; e.t = e.queue ? this.cyc + 2 * HZ / 1000 : INF; }

  /* ---------- placa: carregador, chave, carga ---------- */
  plant() {
    const b = this.board, w = this.world, now = this.ms, ch = CHARGERS[w.charger];
    /* CH224K lendo CFG1, CFG2 e CFG3 */
    const g = this.gpio[1], drv = (k) => (g.MODER >>> (2 * k) & 3) === 1, hi = (k) => !!(g.ODR & 1 << k);
    const cfg1 = !(drv(3) && !hi(3)), cfg2 = drv(4) && hi(4), cfg3 = drv(5) && hi(5);
    const req = cfg1 ? 0 : cfg2 ? (cfg3 ? 3 : 4) : cfg3 ? 2 : 1;
    const attached = w.plugged && now >= b.offUntil && now >= b.plugT + 150;
    if (!attached) { b.vset = 0; b.vtarget = 0; b.req = -1; }
    else {
      if (b.vtarget === 0) b.vtarget = 5000;
      if (req !== b.req) { b.req = req; b.reqT = now; b.nego = 1; }
      if (b.nego && now - b.reqT >= (req ? 60 : 20)) {
        b.nego = 0; const mv = LEVEL_MV[req], ok = ch.pd && ch.amps[mv];
        b.vtarget = ok ? mv : 5000; if (ch.pd) b.ccDip = now + 30;
        this.log('carregador', ok || req === 0 ? 'Carregador: vai para ' + (b.vtarget / 1000) + ' V' : 'Carregador: não oferece ' + mv / 1000 + ' V, fica em 5 V');
      }
      const step = 0.15 * DT * 1000 * 1000; /* 0,15 V por ms */
      if (b.vset > b.vtarget) b.sinkT = now + 50;
      b.vset += Math.max(-step, Math.min(step, b.vtarget - b.vset));
      if (b.vset < 4750 && b.vtarget === 5000) b.vset = Math.min(5000, b.vset + step * 4);
    }
    b.pg = attached && b.req >= 0 && Math.abs(b.vset - LEVEL_MV[b.req]) < 1;
    /* Chave: o ALERT corta a porta direto, sem passar pelo firmware */
    const on = this.powered && this.outEn && !this.ina.alert;
    b.gate += ((on ? 1 : 0) - b.gate) * (on ? DT / 100e-6 : 0.9); if (b.gate < 1e-3) b.gate = 0;
    /* Fonte com limite de 1,5 x a corrente nominal e 220 uF na saída; cabo de 0,1 ohm */
    const max = attached ? (ch.amps[b.vtarget] || 3) * 1.5 : 0;
    b.isrc = attached ? Math.max(now < b.sinkT ? -1 : 0, Math.min(max, (b.vset / 1000 - b.vcap) / 0.05)) : 0;
    b.vcap += (b.isrc - (w.plugged ? b.icable || 0 : 0) - (attached ? 0 : b.vcap / 10)) * DT / 220e-6;
    const gs = w.plugged ? 1 / 0.1 : 0, vs = b.vcap;
    const cb = 22e-6 / DT, co = (w.cap ? 471e-6 : 1e-6) / DT, gw = b.gate / 0.05;
    const gb = b.vbus > 3.5 ? 0.07 / b.vbus / b.vbus : 1e-4;
    const gl = 1e-5 + (w.short ? 20 : 0) + (w.loadA > 0 ? w.loadA / Math.max(b.vout, 1) : 0), ge = w.ext ? 2 : 0;
    const A = cb + gs + gw + gb, D = co + gw + gl + ge, e = cb * b.vbus + gs * vs, f = co * b.vout + ge * 14, det = A * D - gw * gw;
    const vb = (e * D + gw * f) / det, vo = (A * f + gw * e) / det;
    b.icable = gs * (vs - vb);
    b.vbus = Math.min(vb, 24); b.vout = vo; b.iout = gw * (vb - vo);
    if (attached) {
      b.over = b.isrc > (ch.amps[b.vtarget] || 3) * 1.15 ? b.over + DT : 0;
      if (b.over > 0.03) { b.over = 0; b.offUntil = now + 1500; this.log('carregador', 'Carregador: sobrecarga, desligou por 1,5 s'); }
    }
    /* Conversor de 3,3 V */
    if (!this.powered) {
      b.v33 = Math.max(0, b.v33 - DT * 0.015 / 30e-6);
      if (b.vbus > 3.8) { if (b.buckT === INF) b.buckT = now + 4; if (now >= b.buckT) { b.buckT = INF; b.v33 = 3.3; this.ina = this.newIna(); this.oled = this.newOled(); this.ina.restart(); this.csr = 0; this.lastState = -1; this.reset(1 << 27, 'Placa energizada: o microcontrolador parte'); } }
      else b.buckT = INF;
    } else if (b.vbus > 3.5) b.v33 = Math.min(3.3, b.v33 + 0.02);
    else if ((b.v33 -= DT * 0.015 / 30e-6) < 2) { this.log('reset', 'Faltou energia: a placa apagou'); this.oled = this.newOled(); this.ina = this.newIna(); this.halt(); }
    const n = this.ina; n.sv += b.vout; n.si += b.iout; n.sn++;
    this.sumV += b.vout; this.sumI += b.iout; this.sumN++; if (b.iout > this.peakI) this.peakI = b.iout;
    /* Captura rápida: 10 us por ponto */
    const q = this.fast, p = q.p; q.v[p] = b.vbus; q.o[p] = b.vout; q.i[p] = b.iout; q.g[p] = this.outEn ? 1 : 0; q.p = (p + 1) % q.n;
    if (this.capArm && --this.capArm.left <= 0) { const k = this.capArm, o = { why: k.why, t: k.t, pre: q.n - 600, v: [], o: [], i: [], g: [] };
      for (let j = 1200; j < q.n; j++) { const x = (q.p + j) % q.n; o.v.push(q.v[x]); o.o.push(q.o[x]); o.i.push(q.i[x]); o.g.push(q.g[x]); }
      o.pre -= 1200; this.capture = o; this.capArm = null; }
  }
  record() {
    const s = this.supply(), n = this.sumN || 1;
    this.history.push({ t: this.ms / 1000, vbus: this.board.vbus, vout: this.sumV / n, i: this.sumI / n, peak: this.peakI, lim: s.out_on ? s.active / 1000 : null });
    if (this.history.length > 3000) this.history.shift();
    this.sumV = this.sumI = this.sumN = this.peakI = 0;
    if (this.powered && s.state !== this.lastState && this.ms > 5) { this.lastState = s.state; this.log('estado', 'Estado: ' + STATES[s.state] + (s.state === 5 ? ' (' + FAULTS[s.fault] + ')' : '')); }
  }
  supply() { const a = 0x50, m = this.ram, w = this.m32; return { state: m[a], fault: m[a + 1], level: m[a + 2], cursor: m[a + 3], limit: w[a + 4 >> 2], active: w[a + 8 >> 2], editing: !!m[a + 12], out_on: !!m[a + 13] }; }

  /* ---------- comandos da tela ---------- */
  turn(n) { this.enc.queue += 4 * n; if (this.enc.t === INF) this.enc.t = this.cyc + 1; this.nextEv = 0; }
  press(down) { if (this.world.button === down) return; this.world.button = down; const c = this.cyc, u = HZ / 1000, up = !down;
    this.enc.bounce = [[c + 1, up], [c + 0.6 * u, down], [c + 1.1 * u, up], [c + 2 * u, down], [c + 2.3 * u, up]]; this.nextEv = 0; }
  send(text) { for (const c of text) this.uart.rxq.push(c.charCodeAt(0)); this.nextEv = 0; }
  plug(on) { this.world.plugged = on; if (on) this.board.plugT = this.ms; this.log('carregador', on ? 'Cabo ligado' : 'Cabo desligado'); }
  setCharger(k) { this.world.charger = k; this.board.vset = 0; this.board.plugT = this.ms; this.board.offUntil = 0; this.log('carregador', 'Trocado: ' + CHARGERS[k].name); }
}
if (typeof module !== 'undefined') module.exports = { Simulator, CHARGERS };
