/* Executa o binário do CampoNode (ESP32-C3, RISC-V RV32IMC), instrução por instrução.
   As funções do sistema (ESP-IDF, FreeRTOS, ROM) são trocadas por equivalentes daqui, pelo endereço. */
'use strict';
const INF = Infinity, S = 1e6, TICK = 1000; /* tempo em microssegundos; FreeRTOS a 1000 Hz */
const RETORNO = 0x7ffffff0;
class Programa {
  constructor(bin, simb) {
    this.simb = simb; this.nome = {}; for (const k in simb) this.nome[simb[k] >>> 0] = k;
    const dv = new DataView(bin.buffer, bin.byteOffset, bin.length); if (bin[0] !== 0xe9) throw new Error('imagem inválida');
    this.seg = []; let p = 24; for (let i = 0; i < bin[1]; i++) { const a = dv.getUint32(p, true), n = dv.getUint32(p + 4, true); this.seg.push([a, bin.subarray(p + 8, p + 8 + n)]); p += 8 + n; }
    this.rod = new Uint8Array(0x80000); this.iram = new Uint8Array(0x20000); this.text = new Uint8Array(0x60000);
    for (const [a, d] of this.seg) { if (a >>> 16 === 0x3c06 || a >>> 20 === 0x3c0) this.rod.set(d, a - 0x3c000000); else if (a >>> 20 === 0x403) this.iram.set(d, a - 0x40380000); else if (a >>> 24 === 0x42) this.text.set(d, a - 0x42000000); }
    this.cT = this.cache(0x30000); this.cI = this.cache(0x10000);
  }
  cache(n) { return { op: new Uint8Array(n), rd: new Uint8Array(n), a: new Uint8Array(n), b: new Uint8Array(n), im: new Int32Array(n), ln: new Uint8Array(n) }; }
}
/* códigos internos */
const O = {}; 'x LUI AUIPC JAL JALR BEQ BNE BLT BGE BLTU BGEU LB LH LW LBU LHU SB SH SW ADDI SLTI SLTIU XORI ORI ANDI SLLI SRLI SRAI ADD SUB SLL SLT SLTU XOR SRL SRA OR AND MUL MULH MULHSU MULHU DIV DIVU REM REMU FENCE HLE'.split(' ').forEach((n, i) => { O[n] = i; });
const sx = (v, b) => v << 32 - b >> 32 - b;
function decodifica(w) { /* devolve [op, rd, rs1, rs2, imediato, tamanho] */
  const b = (h, l) => w >>> l & (1 << h - l + 1) - 1;
  if ((w & 3) !== 3) {
    const f = b(15, 13), r = b(11, 7), r2 = b(6, 2), c1 = 8 + b(9, 7), c2 = 8 + b(4, 2), i6 = sx(b(12, 12) << 5 | b(6, 2), 6);
    const lwi = b(5, 5) << 6 | b(12, 10) << 3 | b(6, 6) << 2, cj = sx(b(12, 12) << 11 | b(8, 8) << 10 | b(10, 9) << 8 | b(6, 6) << 7 | b(7, 7) << 6 | b(2, 2) << 5 | b(11, 11) << 4 | b(5, 3) << 1, 12), cb = sx(b(12, 12) << 8 | b(6, 5) << 6 | b(2, 2) << 5 | b(11, 10) << 3 | b(4, 3) << 1, 9);
    switch ((w & 3) << 3 | f) {
      case 0: { const n = b(10, 7) << 6 | b(12, 11) << 4 | b(5, 5) << 3 | b(6, 6) << 2; return n ? [O.ADDI, c2, 2, 0, n, 2] : null; }
      case 2: return [O.LW, c2, c1, 0, lwi, 2]; case 6: return [O.SW, 0, c1, c2, lwi, 2];
      case 8: return [O.ADDI, r, r, 0, i6, 2]; case 9: return [O.JAL, 1, 0, 0, cj, 2]; case 10: return [O.ADDI, r, 0, 0, i6, 2];
      case 11: return r === 2 ? [O.ADDI, 2, 2, 0, sx(b(12, 12) << 9 | b(4, 3) << 7 | b(5, 5) << 6 | b(2, 2) << 5 | b(6, 6) << 4, 10), 2] : [O.LUI, r, 0, 0, i6 << 12, 2];
      case 12: { const k = b(11, 10); if (k === 0) return [O.SRLI, c1, c1, 0, b(6, 2), 2]; if (k === 1) return [O.SRAI, c1, c1, 0, b(6, 2), 2]; if (k === 2) return [O.ANDI, c1, c1, 0, i6, 2]; return [[O.SUB, O.XOR, O.OR, O.AND][b(6, 5)], c1, c1, c2, 0, 2]; }
      case 13: return [O.JAL, 0, 0, 0, cj, 2]; case 14: return [O.BEQ, 0, c1, 0, cb, 2]; case 15: return [O.BNE, 0, c1, 0, cb, 2];
      case 16: return [O.SLLI, r, r, 0, b(6, 2), 2]; case 18: return [O.LW, r, 2, 0, b(3, 2) << 6 | b(12, 12) << 5 | b(6, 4) << 2, 2];
      case 20: if (!b(12, 12)) return r2 ? [O.ADD, r, 0, r2, 0, 2] : [O.JALR, 0, r, 0, 0, 2]; return r2 ? [O.ADD, r, r, r2, 0, 2] : r ? [O.JALR, 1, r, 0, 0, 2] : null;
      case 22: return [O.SW, 0, 2, r2, b(8, 7) << 6 | b(12, 9) << 2, 2];
    }
    return null;
  }
  const rd = b(11, 7), a = b(19, 15), c = b(24, 20), f3 = b(14, 12), f7 = w >>> 25, I = w >> 20;
  switch (w & 127) {
    case 0x37: return [O.LUI, rd, 0, 0, w & 0xfffff000, 4]; case 0x17: return [O.AUIPC, rd, 0, 0, w & 0xfffff000, 4];
    case 0x6f: return [O.JAL, rd, 0, 0, (w >> 31 << 20) | b(19, 12) << 12 | b(20, 20) << 11 | b(30, 21) << 1, 4]; case 0x67: return [O.JALR, rd, a, 0, I, 4];
    case 0x63: { const im = (w >> 31 << 12) | b(7, 7) << 11 | b(30, 25) << 5 | b(11, 8) << 1; return [[O.BEQ, O.BNE, 0, 0, O.BLT, O.BGE, O.BLTU, O.BGEU][f3], 0, a, c, im, 4]; }
    case 0x03: return [[O.LB, O.LH, O.LW, 0, O.LBU, O.LHU][f3], rd, a, 0, I, 4]; case 0x23: return [[O.SB, O.SH, O.SW][f3], 0, a, c, (w >> 25 << 5) | b(11, 7), 4];
    case 0x13: if (f3 === 1) return [O.SLLI, rd, a, 0, c, 4]; if (f3 === 5) return [f7 & 32 ? O.SRAI : O.SRLI, rd, a, 0, c, 4]; return [[O.ADDI, 0, O.SLTI, O.SLTIU, O.XORI, 0, O.ORI, O.ANDI][f3], rd, a, 0, I, 4];
    case 0x33: if (f7 === 1) return [O.MUL + f3, rd, a, c, 0, 4]; if (f7 === 32) return [f3 ? O.SRA : O.SUB, rd, a, c, 0, 4]; return [[O.ADD, O.SLL, O.SLT, O.SLTU, O.XOR, O.SRL, O.OR, O.AND][f3], rd, a, c, 0, 4];
    case 0x0f: return [O.FENCE, 0, 0, 0, 0, 4];
  }
  return null;
}

class Chip {
  constructor(prog, placa) {
    this.P = prog; this.placa = placa; this.ram = new Uint8Array(0x60000); this.rtc = new Uint8Array(0x2000); this.nvs = {}; this.t = 0; this.instr = 0; this.on = false; this.f64 = new DataView(new ArrayBuffer(8));
    this.x = new Int32Array(32); this.pc = 0; this.tasks = []; this.entrada = []; this.semente = 1;
    this.d32 = new DataView(this.ram.buffer); this.dr = new DataView(prog.rod.buffer); this.dk = new DataView(this.rtc.buffer);
  }
  /* ---- memória ---- */
  onde(a) { a >>>= 0; if (a >= 0x3fc80000 && a < 0x3fce0000) return [this.d32, a - 0x3fc80000]; if (a >= 0x3c000000 && a < 0x3c080000) return [this.dr, a - 0x3c000000]; if (a >= 0x50000000 && a < 0x50002000) return [this.dk, a - 0x50000000]; throw new Error('acesso fora da memória: ' + a.toString(16) + ' em ' + this.pc.toString(16)); }
  r8(a) { const [d, o] = this.onde(a); return d.getUint8(o); } r16(a) { const [d, o] = this.onde(a); return d.getUint16(o, true); } r32(a) { const [d, o] = this.onde(a); return d.getInt32(o, true); }
  w8(a, v) { const [d, o] = this.onde(a); if (d === this.dr) throw new Error('escrita em memória somente leitura'); d.setUint8(o, v); }
  w16(a, v) { const [d, o] = this.onde(a); if (d === this.dr) throw new Error('escrita em memória somente leitura'); d.setUint16(o, v, true); }
  w32(a, v) { const [d, o] = this.onde(a); if (d === this.dr) throw new Error('escrita em memória somente leitura'); d.setInt32(o, v, true); }
  bytes(a, n) { const o = []; for (let i = 0; i < n; i++) o.push(this.r8(a + i)); return o; }
  poe(a, d) { for (let i = 0; i < d.length; i++) this.w8(a + i, d[i]); }
  str(a) { let s = []; for (let c; (c = this.r8(a++));) s.push(c); return new TextDecoder().decode(new Uint8Array(s)); }
  /* ---- partida ---- */
  boot(causa, motivo) { /* causa: máscara do despertar; motivo: esp_reset_reason */
    this.on = true; this.t0 = this.t; this.causa = causa; this.motivo = motivo; this.ram.fill(0);
    for (const [a, d] of this.P.seg) { if (a >>> 20 === 0x3fc) this.ram.set(d, a - 0x3fc80000); if (a >>> 24 === 0x50 && motivo !== 8) this.rtc.set(d, a - 0x50000000); }
    this.topo = 0x3fc98000; this.livres = {}; this.tasks = []; this.fila = {}; this.isr = null; this.entrada = []; this.nh = 0; this.uart = {};
    this.tarefa(this.P.simb.app_main, 0, 1, 8192, 'main'); this.cur = null;
  }
  aloca(n) { n = Math.max(16, n + 15 & ~15); const L = this.livres[n]; let a; if (L && L.length) a = L.pop(); else { a = this.topo; this.topo += n + 16; if (this.topo > 0x3fcc0000) throw new Error('memória esgotada'); this.w32(a, n); a += 16; } return a; }
  libera(a) { if (!a) return; const n = this.r32(a - 16); (this.livres[n] = this.livres[n] || []).push(a); }
  tarefa(fn, arg, prio, pilha, nome) { const b = this.aloca(pilha), x = new Int32Array(32), tls = this.aloca(64); x[2] = b + pilha - 32 & ~15; x[1] = RETORNO; x[3] = this.P.simb.gp; x[10] = arg; x[4] = tls; this.tasks.push({ x, pc: fn, prio, nome, base: b, espera: null }); }
  bloqueia(ms_us, teste) { this.cur.espera = { t: ms_us, f: teste || null }; this.para = true; }
  /* Executa até o tempo pedido. Devolve quando dorme, reinicia ou chega ao fim do prazo. */
  run(ate) {
    while (this.on && this.t < ate) {
      let q = null, prox = ate;
      for (const k of this.tasks) {
        const e = k.espera; if (e) { let v; if (e.f && (v = e.f()) !== undefined) { k.espera = null; k.x[10] = v; } else if (e.t <= this.t) { k.espera = null; k.x[10] = e.fim ? e.fim() : 0; } else { prox = Math.min(prox, e.t); continue; } }
        if (!q || k.prio > q.prio) q = k;
      }
      if (!q) { this.t = Math.max(this.t, Math.min(prox, this.placa.proximo(this.t))); this.placa.passo(); continue; }
      this.cur = q; this.x = q.x; this.pc = q.pc; this.para = false; this.exec(); q.pc = this.pc; if (this.x[2] < q.base) throw new Error('pilha estourou em ' + q.nome);
      this.placa.passo();
    }
  }
  interrompe(sobe) { /* borda no pluviômetro; bordas: 1 subida, 2 descida, 3 ambas */
    if (!this.on || !this.isr || !(this.bordas & (sobe ? 1 : 2))) return; const x = new Int32Array(32), v = [this.x, this.pc, this.para, this.cur]; x[2] = this.pilhaIsr = this.pilhaIsr && this.pilhaT === this.t0 ? this.pilhaIsr : (this.pilhaT = this.t0, this.aloca(1024) + 1000 & ~15); x[1] = RETORNO; x[3] = this.P.simb.gp; x[10] = this.isr[1];
    this.x = x; this.pc = this.isr[0]; this.para = false; this.exec(); [this.x, this.pc, this.para, this.cur] = v;
  }
  exec() {
    const P = this.P, r = this.x; let pc = this.pc >>> 0, n = 0, C, i; const d32 = this.d32;
    const L = (a, f) => { if (a >= 0x3fc80000 && a < 0x3fce0000) return f === 2 ? d32.getInt32(a - 0x3fc80000, true) : f === 1 ? d32.getUint16(a - 0x3fc80000, true) : d32.getUint8(a - 0x3fc80000); this.pc = pc; return f === 2 ? this.r32(a) : f === 1 ? this.r16(a) : this.r8(a); };
    for (;;) {
      if (pc >= 0x42000000 && pc < 0x42060000) { C = P.cT; i = pc - 0x42000000 >> 1; } else if (pc >= 0x40380000 && pc < 0x403a0000) { C = P.cI; i = pc - 0x40380000 >> 1; }
      else if (pc === RETORNO) { this.pc = pc; this.para = true; break; } else { this.pc = pc; this.t += n / 160; this.instr += n; n = 0; this.chama(pc); if (this.para) { this.pc = r[1]; break; } pc = r[1] >>> 0; continue; }
      let op = C.op[i];
      if (!op) { const M = C === P.cT ? P.text : P.iram, k = i * 2, w = M[k] | M[k + 1] << 8 | M[k + 2] << 16 | M[k + 3] << 24, d = P.nome[pc] && TROCA[P.nome[pc]] ? [O.HLE, 0, 0, 0, 0, 2] : decodifica(w); if (!d) throw new Error('instrução desconhecida em ' + pc.toString(16)); C.op[i] = op = d[0]; C.rd[i] = d[1]; C.a[i] = d[2]; C.b[i] = d[3]; C.im[i] = d[4]; C.ln[i] = d[5]; }
      const a = r[C.a[i]], im = C.im[i], rd = C.rd[i]; let nx = pc + C.ln[i], v; n++;
      switch (op) {
        case 1: v = im; break; case 2: v = pc + im | 0; break; case 3: v = nx | 0; nx = pc + im; break; case 4: v = nx | 0; nx = (a + im & ~1) >>> 0; break;
        case 5: if (a === r[C.b[i]]) nx = pc + im; pc = nx; continue; case 6: if (a !== r[C.b[i]]) nx = pc + im; pc = nx; continue; case 7: if (a < r[C.b[i]]) nx = pc + im; pc = nx; continue; case 8: if (a >= r[C.b[i]]) nx = pc + im; pc = nx; continue;
        case 9: if (a >>> 0 < r[C.b[i]] >>> 0) nx = pc + im; pc = nx; continue; case 10: if (a >>> 0 >= r[C.b[i]] >>> 0) nx = pc + im; pc = nx; continue;
        case 11: v = L(a + im >>> 0, 0) << 24 >> 24; break; case 12: v = L(a + im >>> 0, 1) << 16 >> 16; break; case 13: v = L(a + im >>> 0, 2); break; case 14: v = L(a + im >>> 0, 0); break; case 15: v = L(a + im >>> 0, 1); break;
        case 16: this.pc = pc; this.w8(a + im, r[C.b[i]]); pc = nx; continue; case 17: this.pc = pc; this.w16(a + im, r[C.b[i]]); pc = nx; continue; case 18: { const q = a + im >>> 0; if (q >= 0x3fc80000 && q < 0x3fce0000) d32.setInt32(q - 0x3fc80000, r[C.b[i]], true); else { this.pc = pc; this.w32(q, r[C.b[i]]); } pc = nx; continue; }
        case 19: v = a + im | 0; break; case 20: v = a < im ? 1 : 0; break; case 21: v = a >>> 0 < im >>> 0 ? 1 : 0; break; case 22: v = a ^ im; break; case 23: v = a | im; break; case 24: v = a & im; break; case 25: v = a << im; break; case 26: v = a >>> im; break; case 27: v = a >> im; break;
        case 28: v = a + r[C.b[i]] | 0; break; case 29: v = a - r[C.b[i]] | 0; break; case 30: v = a << (r[C.b[i]] & 31); break; case 31: v = a < r[C.b[i]] ? 1 : 0; break; case 32: v = a >>> 0 < r[C.b[i]] >>> 0 ? 1 : 0; break; case 33: v = a ^ r[C.b[i]]; break; case 34: v = a >>> (r[C.b[i]] & 31); break; case 35: v = a >> (r[C.b[i]] & 31); break; case 36: v = a | r[C.b[i]]; break; case 37: v = a & r[C.b[i]]; break;
        case 38: v = Math.imul(a, r[C.b[i]]); break; case 39: v = Number(BigInt(a) * BigInt(r[C.b[i]]) >> 32n); break; case 40: v = Number(BigInt(a) * BigInt(r[C.b[i]] >>> 0) >> 32n); break; case 41: v = Number(BigInt(a >>> 0) * BigInt(r[C.b[i]] >>> 0) >> 32n) | 0; break;
        case 42: { const b = r[C.b[i]]; v = b === 0 ? -1 : a / b | 0; break; } case 43: { const b = r[C.b[i]] >>> 0; v = b === 0 ? -1 : (a >>> 0) / b | 0; if (b) v = Math.floor((a >>> 0) / b) | 0; break; } case 44: { const b = r[C.b[i]]; v = b === 0 ? a : a % b | 0; break; } case 45: { const b = r[C.b[i]] >>> 0; v = b === 0 ? a : (a >>> 0) % b | 0; break; }
        case 46: pc = nx; continue;
        case 47: this.pc = pc; this.t += n / 160; this.instr += n; n = 0; this.chama(pc); if (this.para) { this.pc = r[1]; this.t += n / 160; return; } pc = r[1] >>> 0; continue;
      }
      if (rd) r[rd] = v; pc = nx;
    }
    this.t += n / 160; this.instr += n;
  }
  chama(pc) { const n = this.P.nome[pc], f = TROCA[n]; if (!f) throw new Error('função não prevista em ' + pc.toString(16) + ' ' + (n || '')); const v = f.call(this, this.x, this.x[10], this.x[11], this.x[12], this.x[13]); if (v !== undefined && !this.para) this.x[10] = v; }
  dbl(i) { const d = this.f64; d.setInt32(0, this.x[i], true); d.setInt32(4, this.x[i + 1], true); return d.getFloat64(0, true); }
  rdbl(v) { const d = this.f64; d.setFloat64(0, v, true); this.x[10] = d.getInt32(0, true); this.x[11] = d.getInt32(4, true); }
  i64(i) { return BigInt(this.x[i + 1]) << 32n | BigInt(this.x[i] >>> 0); }
  r64(v) { this.x[10] = Number(BigInt.asIntN(32, v)); this.x[11] = Number(BigInt.asIntN(32, v >> 32n)); }
  /* printf: k = registrador do primeiro argumento variável */
  formata(fmt, k) {
    let sp = this.x[2]; const w = () => k <= 17 ? this.x[k++] : (sp += 4, this.r32(sp - 4)), par = () => { if (k <= 17) k = k + 1 & ~1; else sp = sp + 7 & ~7; const a = w(), b = w(); return [a, b]; };
    return this.str(fmt).replace(/%([-0 +#]*)(\d*)(?:\.(\d+))?(hh|h|ll|l|z)?([diuxXcsfgp%])/g, (_, fl, wd, pr, lg, t) => {
      let s; if (t === '%') return '%';
      if (t === 's') { const a = w(); s = a ? this.str(a) : '(null)'; if (pr != null) s = s.slice(0, +pr); } else if (t === 'c') s = String.fromCharCode(w());
      else if (t === 'f' || t === 'g') { const [a, b] = par(), d = this.f64; d.setInt32(0, a, true); d.setInt32(4, b, true); const v = d.getFloat64(0, true); s = t === 'f' ? v.toFixed(pr == null ? 6 : +pr) : String(v); }
      else if (lg === 'll') { const [a, b] = par(); s = String(BigInt(b) << 32n | BigInt(a >>> 0)); } else { const a = w(); s = t === 'd' || t === 'i' ? String(a) : t === 'u' ? String(a >>> 0) : (a >>> 0).toString(16); if (t === 'X') s = s.toUpperCase(); if (pr != null) s = s.padStart(+pr, '0'); }
      return fl.includes('-') ? s.padEnd(+wd || 0) : s.padStart(+wd || 0, fl.includes('0') ? '0' : ' ');
    });
  }
}
const cmp = (f) => function () { const a = this.dbl(10), b = this.dbl(12); return f(a, b); };
const TROCA = {
  /* ---- FreeRTOS ---- */
  vTaskDelay(x, t) { this.bloqueia((Math.floor(this.t / TICK) + (t >>> 0)) * TICK); }, xTaskGetTickCount() { return Math.floor((this.t - this.t0) / TICK); },
  xTaskCreatePinnedToCore(x, fn, nome, pilha, arg) { this.tarefa(fn, arg, x[14], pilha, this.str(nome)); return 1; },
  xQueueGenericCreate(x, n, tam) { const h = this.aloca(16); this.fila[h] = { n, tam, q: [] }; return h; },
  xQueueGenericSend(x, h, item) { const f = this.fila[h]; if (f.q.length >= f.n) return 0; f.q.push(this.bytes(item, f.tam)); return 1; },
  xQueueReceive(x, h, buf) { const f = this.fila[h]; this.bloqueia(INF, () => { if (!f.q.length) return undefined; this.poe(buf, f.q.shift()); return 1; }); },
  /* ---- seriais ---- */
  uart_driver_install(x, p) { this.uart[p] = { rx: [] }; return 0; }, uart_driver_delete(x, p) { delete this.uart[p]; return 0; }, uart_flush(x, p) { this.uart[p].rx.length = 0; return 0; }, uart_param_config(x, p, c) { this.uart[p].baud = this.r32(c); return 0; }, uart_set_mode: () => 0, uart_set_rx_timeout: () => 0, _uart_set_pin6: () => 0,
  uart_write_bytes(x, p, b, n) { this.placa.serial(p, this.bytes(b, n), this.uart[p]); return n; }, uart_wait_tx_done(x, p) { this.bloqueia(Math.max(this.t, this.uart[p].livre || 0), null); },
  uart_read_bytes(x, p, buf, n, tk) { const u = this.uart[p], fim = this.t + tk * TICK, le = () => { const k = Math.min(n, u.rx.length); this.poe(buf, u.rx.splice(0, k)); return k; }; if (u.rx.length >= n) return le(); this.bloqueia(fim, () => u.rx.length >= n ? le() : undefined); this.cur.espera.fim = le; },
  /* ---- I2C ---- */
  i2c_new_master_bus(x, c, h) { this.w32(h, 1); return 0; }, i2c_master_bus_add_device(x, b, c, h) { this.w32(h, this.r16(c + 4)); this.i2cEnd = this.r16(c + 4); return 0; }, i2c_master_bus_rm_device: () => 0,
  i2c_master_probe(x, b, a) { this.t += 200; return this.placa.i2c(a) ? 0 : 0x105; }, i2c_master_transmit(x, d, b, n) { this.t += 100 * (n + 1); const e = this.placa.i2c(this.i2cEnd); if (!e) return 0x103; e.escreve(this.bytes(b, n)); return 0; }, i2c_master_receive(x, d, b, n) { this.t += 100 * (n + 1); const e = this.placa.i2c(this.i2cEnd); if (!e) return 0x103; this.poe(b, e.le(n)); return 0; },
  /* ---- conversor analógico ---- */
  adc_oneshot_new_unit(x, c, h) { this.w32(h, 1); return 0; }, adc_oneshot_config_channel: () => 0, adc_cali_create_scheme_curve_fitting(x, c, h) { this.w32(h, 1); return 0; }, adc_oneshot_read(x, h, canal, o) { this.t += 40; this.w32(o, Math.round(Math.max(0, Math.min(2500, this.placa.analogico(canal))) / 2500 * 4095)); return 0; }, adc_cali_raw_to_voltage(x, h, raw, o) { this.w32(o, Math.round(raw * 2500 / 4095)); return 0; },
  /* ---- pinos ---- */
  gpio_get_level(x, p) { return this.placa.le(p); }, gpio_hold_dis: () => 0, gpio_hold_en: () => 0, gpio_reset_pin(x, p) { this.placa.pino(p, 'dir', 0); return 0; }, gpio_set_direction(x, p, d) { this.placa.pino(p, 'dir', d & 2 ? 1 : 0); return 0; }, gpio_set_level(x, p, v) { this.placa.pino(p, 'v', v ? 1 : 0); return 0; }, gpio_set_pull_mode: () => 0, gpio_set_intr_type(x, p, t) { this.bordas = t; return 0; }, gpio_install_isr_service: () => 0, gpio_isr_handler_add(x, p, f, a) { this.isr = [f, a]; return 0; }, gpio_isr_handler_remove() { this.isr = null; return 0; },
  /* ---- tempo e sono ---- */
  esp_timer_get_time() { this.r64(BigInt(Math.floor(this.t - this.t0))); }, gettimeofday(x, tv) { const s = BigInt(Math.floor(this.t / S)); this.w32(tv, Number(BigInt.asIntN(32, s))); this.w32(tv + 4, Number(s >> 32n)); this.w32(tv + 8, Math.floor(this.t % S)); return 0; }, esp_rom_delay_us(x, u) { this.t += u; },
  esp_sleep_get_wakeup_causes() { return this.causa; }, esp_reset_reason() { return this.motivo; }, esp_sleep_enable_timer_wakeup() { this.despT = Number(this.i64(10)); return 0; }, esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown() { this.despG = true; return 0; },
  esp_deep_sleep_start() { this.para = true; this.on = false; this.placa.dormiu(this.t + this.despT, !!this.despG); this.despG = false; }, esp_restart() { this.para = true; this.on = false; this.placa.reiniciou(); },
  /* ---- memória permanente ---- */
  nvs_flash_init: () => 0, nvs_flash_erase() { this.nvs = {}; return 0; }, nvs_open(x, ns, modo, h) { if (modo === 0 && !Object.keys(this.nvs).length) return 0x1102; this.w32(h, 1); return 0; }, nvs_close: () => 0, nvs_commit: () => 0, nvs_erase_all() { this.nvs = {}; return 0; },
  nvs_get_blob(x, h, k, o, l) { const v = this.nvs[this.str(k)]; if (!v) return 0x1102; if (this.r32(l) < v.length) return 0x110c; this.poe(o, v); this.w32(l, v.length); return 0; }, nvs_set_blob(x, h, k, v, n) { this.nvs[this.str(k)] = this.bytes(v, n); return 0; }, nvs_get_u32(x, h, k, o) { const v = this.nvs[this.str(k)]; if (v === undefined) return 0x1102; this.w32(o, v); return 0; }, nvs_set_u32(x, h, k, v) { this.nvs[this.str(k)] = v; return 0; },
  /* ---- textos ---- */
  esp_log() { this.placa.texto(this.formata(this.x[12], 13)); }, esp_log_timestamp() { return Math.floor((this.t - this.t0) / 1000); }, printf(x, f) { this.placa.texto(this.formata(f, 11)); return 0; }, putchar(x, c) { this.placa.texto(String.fromCharCode(c)); return c; }, fflush: () => 0, clearerr: () => 0, fgetc() { return this.entrada.length ? this.entrada.shift() : -1; },
  /* ---- diversos ---- */
  esp_fill_random(x, b, n) { for (let i = 0; i < n; i++) { this.semente = Math.imul(this.semente, 1103515245) + 12345 | 0; this.w8(b + i, this.semente >>> 16); } }, esp_ota_mark_app_valid_cancel_rollback: () => 0, ble_start() { this.placa.ble = true; }, ble_stop() { this.placa.ble = false; }, ble_connected: () => 0,
  malloc(x, n) { return this.aloca(n); }, free(x, a) { this.libera(a); }, calloc(x, a, b) { const p = this.aloca(a * b); this.poe(p, new Uint8Array(a * b)); return p; }, realloc(x, a, n) { const p = this.aloca(n); if (a) { this.poe(p, this.bytes(a, Math.min(n, this.r32(a - 16)))); this.libera(a); } return p; },
  __errno() { return this.x[4]; }, _lock_acquire_recursive: () => {}, _lock_release_recursive: () => {}, _lock_acquire: () => {}, _lock_release: () => {}, __retarget_lock_init_recursive: () => {}, __retarget_lock_acquire_recursive: () => {}, __retarget_lock_release_recursive: () => {}, __flockfile_init: () => {},
  _esp_error_check_failed() { throw new Error('ESP_ERROR_CHECK falhou'); }, abort() { throw new Error('abort'); }, __assert_func() { throw new Error('assert'); },
  /* ---- funções da ROM: ponto flutuante, 64 bits e textos ---- */
  __adddf3() { this.rdbl(this.dbl(10) + this.dbl(12)); }, __subdf3() { this.rdbl(this.dbl(10) - this.dbl(12)); }, __muldf3() { this.rdbl(this.dbl(10) * this.dbl(12)); }, __divdf3() { this.rdbl(this.dbl(10) / this.dbl(12)); }, __floatsidf(x, a) { this.rdbl(a); }, __floatunsidf(x, a) { this.rdbl(a >>> 0); }, __fixdfsi() { return Math.trunc(this.dbl(10)) | 0; }, __fixunsdfsi() { return Math.trunc(this.dbl(10)) >>> 0 | 0; },
  __truncdfsf2() { const v = this.dbl(10); this.f64.setFloat32(0, v, true); return this.f64.getInt32(0, true); }, __extendsfdf2(x, a) { this.f64.setInt32(0, a, true); this.rdbl(this.f64.getFloat32(0, true)); },
  __eqdf2: cmp((a, b) => a === b ? 0 : 1), __nedf2: cmp((a, b) => a === b ? 0 : 1), __ltdf2: cmp((a, b) => a < b ? -1 : a === b ? 0 : 1), __ledf2: cmp((a, b) => a < b ? -1 : a === b ? 0 : 1), __gtdf2: cmp((a, b) => a > b ? 1 : a === b ? 0 : -1), __gedf2: cmp((a, b) => a > b ? 1 : a === b ? 0 : -1), __unorddf2: cmp((a, b) => isNaN(a) || isNaN(b) ? 1 : 0),
  __divdi3() { this.r64(this.i64(10) / this.i64(12)); }, __moddi3() { this.r64(this.i64(10) % this.i64(12)); }, __udivdi3() { this.r64(BigInt.asUintN(64, this.i64(10)) / BigInt.asUintN(64, this.i64(12))); }, __umoddi3() { this.r64(BigInt.asUintN(64, this.i64(10)) % BigInt.asUintN(64, this.i64(12))); },
  __ashldi3(x, a, b, n) { this.r64(BigInt.asIntN(64, this.i64(10) << BigInt(n))); }, __ashrdi3(x, a, b, n) { this.r64(this.i64(10) >> BigInt(n)); }, __lshrdi3(x, a, b, n) { this.r64(BigInt.asUintN(64, this.i64(10)) >> BigInt(n)); }, __clzsi2(x, a) { return Math.clz32(a); }, __clzdi2(x, a, b) { return b ? Math.clz32(b) : 32 + Math.clz32(a); },
  memset(x, a, v, n) { for (let i = 0; i < n; i++) this.w8(a + i, v); return a; }, strlen(x, a) { let n = 0; while (this.r8(a + n)) n++; return n; }, strnlen(x, a, m) { let n = 0; m >>>= 0; while (n < m && this.r8(a + n)) n++; return n; }, strchr(x, a, c) { for (;; a++) { const v = this.r8(a); if (v === (c & 255)) return a; if (!v) return 0; } },
  strstr(x, a, b) { const s = this.bytes(a, TROCA.strlen.call(this, x, a)), t = this.bytes(b, TROCA.strlen.call(this, x, b)); for (let i = 0; i + t.length <= s.length; i++) if (t.every((v, j) => v === s[i + j])) return a + i; return 0; },
};
