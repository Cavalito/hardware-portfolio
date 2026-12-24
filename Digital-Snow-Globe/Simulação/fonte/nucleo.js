/* Núcleo Cortex-M0+: executa o binário do firmware, instrução por instrução. */
'use strict';
const HZ = 16000000, INF = Infinity, US = 16, MS = 16000;
const FLASH_TAM = 65536, RAM_TAM = 8192;
class Nucleo {
  constructor(firmware) {
    this.flash = new Uint8Array(FLASH_TAM).fill(255); this.flash.set(firmware);
    this.f16 = new Uint16Array(this.flash.buffer); this.f32 = new Uint32Array(this.flash.buffer);
    this.ram = new Uint8Array(RAM_TAM); this.m16 = new Uint16Array(this.ram.buffer); this.m32 = new Uint32Array(this.ram.buffer);
    this.r = new Int32Array(16); this.cyc = 0; this.instructions = 0; this.nextEv = 0; this.dorme = false; this.travado = false;
    this.minSp = 0x20000000 + RAM_TAM; this.active = []; this.warned = new Set(); this.warnings = [];
  }
  partida() {
    this.powered = true; this.r.fill(0); this.r[13] = this.f32[0]; this.pc = this.f32[1] & ~1;
    this.N = this.Z = this.C = this.V = 0; this.primask = 0; this.active = []; this.chk = false; this.hard = false; this.dorme = false; this.travado = false; this.nextEv = 0;
  }
  warn(text) { if (!this.warned.has(text)) { this.warned.add(text); this.warnings.push(text); this.log('aviso', text); } }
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
    if (a >= 0x20000000 && a < 0x20000000 + RAM_TAM) { a &= RAM_TAM - 1; return n === 4 ? this.m32[a >> 2] | 0 : n === 2 ? this.m16[a >> 1] : this.ram[a]; }
    if (a >= 0x08000000 && a < 0x08000000 + FLASH_TAM) { a &= FLASH_TAM - 1; return n === 4 ? this.f32[a >> 2] | 0 : n === 2 ? this.f16[a >> 1] : this.flash[a]; }
    const v = this.pr(a, n); if (v === undefined) return this.fault('leitura em endereço inválido 0x' + a.toString(16)); return v | 0;
  }
  wr(a, n, v) {
    a >>>= 0;
    if (a % n) return this.fault('acesso desalinhado em 0x' + a.toString(16));
    if (a >= 0x20000000 && a < 0x20000000 + RAM_TAM) { a &= RAM_TAM - 1; if (n === 4) this.m32[a >> 2] = v; else if (n === 2) this.m16[a >> 1] = v; else this.ram[a] = v; return; }
    if (this.pw(a, n, v | 0) === false) this.fault('escrita em endereço inválido 0x' + a.toString(16));
  }
  fault(why) { this.warn('HardFault: ' + why); this.hard = true; this.chk = true; return 0; }
  pendente() { return this.levels() || this.sys.pend; }
  takeIrq() {
    this.chk = false;
    let cur = 4;
    for (const a of this.active) cur = Math.min(cur, a.prio);
    let num = 0, prio = cur;
    if (this.hard) { this.hard = false; num = 3; prio = -1; } else {
      const p = this.levels();
      if (this.sys.pend) { const q = this.nvic.shpr3 >>> 30; if (q < prio) { prio = q; num = 15; } }
      for (const irq of [5, 6, 13, 17]) if (p >>> irq & 1) {
        const q = this.nvic.ipr[irq >> 2] >>> ((irq & 3) * 8 + 6) & 3;
        if (q < prio) { prio = q; num = 16 + irq; }
      }
      if (!num) return;
      if (this.primask) return;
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
    if (num < 4) this.log('falha', 'HardFault: o firmware reinicia');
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
      if (this.dorme) { if (this.pendente()) this.dorme = false; else { this.cyc = Math.max(this.cyc, Math.min(this.nextEv, until)); continue; } if (this.chk) this.takeIrq(); }
      if (this.travado) { this.cyc = Math.max(this.cyc, Math.min(this.nextEv, until)); continue; }
      const pc = this.pc;
      if ((pc >>> 16) !== 0x0800) { this.fault('execução fora da flash em 0x' + (pc >>> 0).toString(16)); this.pc = 0x08000000; this.takeIrq(); continue; }
      const i = f16[(pc & 0xffff) >> 1], d = i & 7, m = i >> 3 & 7, o = i >> 6 & 31, P = pc + 4;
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
            if (r[13] < this.minSp) this.minSp = r[13];
          } else if (h === 12 || h === 13) {
            for (let x = 0; x < 8; x++) if (i >> x & 1) { r[x] = this.rd(r[13], 4); r[13] += 4; this.cyc++; }
            if (h & 1) { const v = this.rd(r[13], 4); r[13] += 4; nx = this.jump(v); this.cyc += 3; }
          } else if (i === 0xB672) this.primask = 1;
          else if (i === 0xB662) { this.primask = 0; this.chk = true; }
          else if (h === 10) {
            const v = r[m], k = i >> 6 & 3;
            r[d] = k === 0 ? (v << 24 | (v & 0xff00) << 8 | v >>> 8 & 0xff00 | v >>> 24)
              : k === 1 ? ((v & 0x00ff00ff) << 8 | v >>> 8 & 0x00ff00ff) : ((v & 255) << 8 | v >>> 8 & 255) << 16 >> 16;
          } else if (h === 15) { if (i === 0xBF30) this.dorme = true; }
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
          else if (i === 0xF3EF && (j & 0xff) === 16) { r[j >> 8 & 15] = this.primask; nx = pc + 4; }
          else if ((i & 0xfff0) === 0xF380 && (j & 0xff) === 16) { this.primask = r[i & 15] & 1; this.chk = true; nx = pc + 4; }
          else this.fault('instrução de 32 bits desconhecida ' + i.toString(16) + ' ' + j.toString(16));
        }
      }
      if (this.hard) { this.takeIrq(); continue; }
      if (this.didReset) { this.didReset = false; continue; }
      this.pc = nx;
    }
  }
}
