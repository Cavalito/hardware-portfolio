/* Cortex-M4F: executa o binário real do firmware.
 * Cada instrução Thumb-2 é decodificada uma vez e traduzida para JavaScript;
 * trechos seguidos viram uma função só, para rodar perto do tempo real.
 * Interrupções são atendidas entre trechos (até 48 instruções). */
'use strict';
const INF = Infinity, FLASH0 = 0x08000000, RAM0 = 0x20000000, RAM_TAM = 0x5800;
const sx = (v, n) => v << 32 - n >> 32 - n;
const hx = (v) => '0x' + (v >>> 0).toString(16).toUpperCase().padStart(8, '0');
const NZ = 1, CC = 2, VV = 4, TODAS = 7;
const COND = ['nz===0', 'nz!==0', 'c!==0', 'c===0', 'nz<0', 'nz>=0', 'v!==0', 'v===0', 'c!==0&&nz!==0', 'c===0||nz===0', '(nz<0?1:0)===v', '(nz<0?1:0)!==v', 'nz!==0&&(nz<0?1:0)===v', 'nz===0||(nz<0?1:0)!==v', 'true'];
const COND_LE = [NZ, NZ, CC, CC, NZ, NZ, VV, VV, NZ | CC, NZ | CC, NZ | VV, NZ | VV, NZ | VV, NZ | VV, 0];

class Nucleo {
  constructor(firmware) {
    this.flash = new Uint8Array(131072).fill(255); this.flash.set(firmware); this.f16 = new Uint16Array(this.flash.buffer); this.f32 = new Int32Array(this.flash.buffer);
    this.ram = new Uint8Array(RAM_TAM); this.r16 = new Uint16Array(this.ram.buffer); this.r32 = new Int32Array(this.ram.buffer);
    this.r = new Int32Array(16); this.s = new Float32Array(32); this.si = new Int32Array(this.s.buffer);
    this.trechos = new Array(65536); this.cyc = 0; this.instr = 0; this.avisos = []; this.minSp = RAM0 + RAM_TAM;
    this.nucleoReset();
  }
  nucleoReset() {
    this.nz = 1; this.c = this.v = 0; this.fnz = 1; this.fc = this.fv = 0; this.primask = 0; this.fpca = false; this.pilhaIrq = []; this.dorme = false; this.olha = true; this.ipsr = 0;
    this.r.fill(0); this.r[13] = this.f32[0]; this.r[14] = -1; this.pc = this.f32[1] & ~1; this.next = 0;
  }
  aviso(t) { if (this.avisos.length < 30 && !this.avisos.includes(t)) this.avisos.push(t); }
  /* ---- memória ---- */
  l32(a) { const o = a - RAM0 >>> 0; return o < RAM_TAM && !(o & 3) ? this.r32[o >> 2] : this.lento(a >>> 0, 4); }
  l16(a) { const o = a - RAM0 >>> 0; return o < RAM_TAM && !(o & 1) ? this.r16[o >> 1] : this.lento(a >>> 0, 2); }
  l8(a) { const o = a - RAM0 >>> 0; return o < RAM_TAM ? this.ram[o] : this.lento(a >>> 0, 1); }
  g32(a, x) { const o = a - RAM0 >>> 0; if (o < RAM_TAM && !(o & 3)) this.r32[o >> 2] = x; else this.gLento(a >>> 0, x | 0, 4); }
  g16(a, x) { const o = a - RAM0 >>> 0; if (o < RAM_TAM && !(o & 1)) this.r16[o >> 1] = x; else this.gLento(a >>> 0, x & 65535, 2); }
  g8(a, x) { const o = a - RAM0 >>> 0; if (o < RAM_TAM) this.ram[o] = x; else this.gLento(a >>> 0, x & 255, 1); }
  lento(a, n) {
    const o = a - FLASH0, q = a - RAM0;
    if (o >= 0 && o < 131072) { let x = 0; for (let k = 0; k < n; k++) x |= this.flash[o + k] << 8 * k; return x; }
    if (q >= 0 && q < RAM_TAM) { let x = 0; for (let k = 0; k < n; k++) x |= this.ram[q + k] << 8 * k; return x; }
    if (a >= 0x40000000) return this.pr(a, n) | 0;
    throw this.falha('leitura em ' + hx(a));
  }
  gLento(a, x, n) {
    const q = a - RAM0;
    if (q >= 0 && q < RAM_TAM) { for (let k = 0; k < n; k++) this.ram[q + k] = x >> 8 * k; return; }
    if (a >= 0x40000000) { this.pw(a, x, n); return; }
    if (a >= FLASH0 && a < FLASH0 + 131072) { this.gravaFlash(a, x, n); return; }
    throw this.falha('escrita em ' + hx(a));
  }
  falha(t) { return new Error(t + ', PC perto de ' + hx(this.pc) + ', LR ' + hx(this.r[14])); }
  naoSei(pc, h, h2) { throw this.falha('instrução não modelada ' + h.toString(16) + ' ' + h2.toString(16) + ' em ' + hx(pc)); }
  salta(x) { if (x >>> 0 >= 0xFFFFFFE0) this.voltaIrq(x >>> 0); else this.pc = x & ~1; }
  /* ---- interrupções ---- */
  entraIrq(n, prio) {
    const r = this.r, fp = this.fpca, tam = fp ? 104 : 32; let sp = r[13]; const al = sp & 4 ? 1 : 0; sp = (sp - tam & ~7); const m = this;
    m.g32(sp, r[0]); m.g32(sp + 4, r[1]); m.g32(sp + 8, r[2]); m.g32(sp + 12, r[3]); m.g32(sp + 16, r[12]); m.g32(sp + 20, r[14]); m.g32(sp + 24, this.pc);
    m.g32(sp + 28, (this.nz < 0 ? 1 << 31 : 0) | (this.nz === 0 ? 1 << 30 : 0) | (this.c ? 1 << 29 : 0) | (this.v ? 1 << 28 : 0) | 1 << 24 | al << 9 | this.ipsr);
    if (fp) { for (let k = 0; k < 16; k++) m.g32(sp + 32 + 4 * k, this.si[k]); m.g32(sp + 96, (this.fnz < 0 ? 1 << 31 : 0) | (this.fnz === 0 ? 1 << 30 : 0) | (this.fc ? 1 << 29 : 0) | (this.fv ? 1 << 28 : 0)); }
    r[13] = sp; if (sp < this.minSp) this.minSp = sp;
    r[14] = (fp ? 0xFFFFFFE0 : 0xFFFFFFF0) | (this.pilhaIrq.length ? 1 : 9); this.pilhaIrq.push([n, prio]); this.ipsr = n; this.fpca = false; this.pc = this.f32[n] & ~1; this.cyc += fp ? 20 : 12; this.dorme = false;
  }
  voltaIrq(x) {
    const r = this.r, sp = r[13], m = this, fp = !(x & 16); this.pilhaIrq.pop();
    r[0] = m.l32(sp); r[1] = m.l32(sp + 4); r[2] = m.l32(sp + 8); r[3] = m.l32(sp + 12); r[12] = m.l32(sp + 16); r[14] = m.l32(sp + 20); this.pc = m.l32(sp + 24) & ~1; const p = m.l32(sp + 28);
    this.nz = p < 0 ? -1 : p & 1 << 30 ? 0 : 1; this.c = p >> 29 & 1; this.v = p >> 28 & 1; this.ipsr = p & 511;
    if (fp) { for (let k = 0; k < 16; k++) this.si[k] = m.l32(sp + 32 + 4 * k); const f = m.l32(sp + 96); this.fnz = f < 0 ? -1 : f & 1 << 30 ? 0 : 1; this.fc = f >> 29 & 1; this.fv = f >> 28 & 1; }
    this.fpca = fp; r[13] = sp + (fp ? 104 : 32) + (p & 512 ? 4 : 0); this.cyc += fp ? 18 : 10; this.olha = true;
  }
  /* ---- laço ---- */
  run(ate) {
    const T = this.trechos;
    while (this.cyc < ate) {
      if (this.cyc >= this.next) this.eventos();
      if (this.olha) { this.olha = false; this.atende(); }
      if (this.dorme) { const t = this.next < ate ? this.next : ate; if (t > this.cyc) this.cyc = t; continue; }
      const lim = this.next < ate ? this.next : ate;
      do { (T[this.pc - FLASH0 >> 1] || this.traduz(this.pc))(this); } while (this.cyc < lim && !this.olha && !this.dorme && this.next >= lim);
    }
  }
  /* ---- tradutor ---- */
  traduz(pc0) {
    const itens = [], visto = new Set(); let pc = pc0, it = [], fim = false, fp = false;
    while (!fim && itens.length < 48 || it.length) {
      if (visto.has(pc)) { itens.push({ js: '', sai: 'm.pc=' + pc + ';', n: 0, cy: 0 }); fim = true; break; }
      visto.add(pc);
      const o = pc - FLASH0 >> 1; if (o < 0 || o >= 65536) throw this.falha('execução fora da flash em ' + hx(pc));
      const h = this.f16[o], h2 = this.f16[o + 1], longa = h >= 0xE800, prox = pc + (longa ? 4 : 2);
      if ((h & 0xFF00) === 0xBF00 && h & 15) { /* IT */
        const c0 = h >> 4 & 15, mk = h & 15; it = [c0]; let n = 4; while (!(mk >> 4 - n & 1)) n--; for (let k = 1; k < n; k++) it.push(c0 & 14 | mk >> 4 - k & 1);
        itens.push({ js: '', n: 1, cy: 1 }); pc = prox; continue;
      }
      const cond = it.length ? it.shift() : 14, d = longa ? this.dec32(pc, h, h2, cond !== 14) : this.dec16(pc, h, cond !== 14);
      d.n = 1; d.cond = d.cond ?? 14; if (cond !== 14) d.cond = cond; if (d.fp) fp = true;
      itens.push(d); pc = prox;
      if (d.sai) { if (d.cond === 14) { if (d.segue != null) { pc = d.segue; d.js = (d.js || '') + (d.antes || ''); d.sai = null; } else fim = true; } }
    }
    if (!fim) itens.push({ js: '', sai: 'm.pc=' + pc + ';', n: 0, cy: 0 });
    /* flags vivas, de trás para a frente */
    let viva = TODAS, usa = 0;
    for (let k = itens.length - 1; k >= 0; k--) {
      const d = itens[k], w = d.fl ? (d.fl.nz ? NZ : 0) | (d.fl.c ? CC : 0) | (d.fl.v ? VV : 0) : 0; if (d.sai) viva = TODAS;
      d.usaF = w & viva; if (d.cond === 14 || d.cond == null) viva &= ~w; viva |= (d.le || 0) | (d.cond != null ? COND_LE[d.cond] : 0); usa |= d.usaF;
    }
    let cy = 0, n = 0; const L = ['const r=m.r,s=m.s,si=m.si,cy=m.cyc;let a=0,b=0,t=0,q=0,nz=m.nz,c=m.c,v=m.v;' + (fp ? 'm.fpca=true;' : '')], guarda = usa ? 'm.nz=nz;m.c=c;m.v=v;' : '';
    for (const d of itens) {
      cy += d.cy || 0; n += d.n; let x = (d.mem ? 'm.cyc=cy+' + cy + ';' : '') + (d.js || '');
      if (d.fl) { if (d.usaF & VV) x += 'v=' + d.fl.v + ';'; if (d.usaF & CC) x += 'c=' + d.fl.c + ';'; if (d.usaF & NZ) x += 'nz=' + d.fl.nz + ';'; }
      if (d.sai) x += (d.flagsFora ? '' : guarda) + 'm.cyc=cy+' + (cy + (d.cyT || 0)) + ';m.instr+=' + n + ';' + d.sai + 'return;';
      if (d.cond != null && d.cond !== 14) x = 'if(' + COND[d.cond] + '){' + x + '}';
      L.push(x);
    }
    const f = new Function('m', L.join('\n')); this.trechos[pc0 - FLASH0 >> 1] = f; return f;
  }
  soma(rd, a, b, fl, ex) { const f = { js: `a=${a};b=${b};t=a+b|0;` + (rd == null ? '' : `r[${rd}]=t;`), cy: 1, ...ex }; if (fl) f.fl = { nz: 't', c: '(a>>>0)+(b>>>0)>4294967295?1:0', v: '((a^t)&(b^t))>>>31' }; return f; }
  sub(rd, a, b, fl, ex) { const f = { js: `a=${a};b=${b};t=a-b|0;` + (rd == null ? '' : `r[${rd}]=t;`), cy: 1, ...ex }; if (fl) f.fl = { nz: 't', c: '(a>>>0)>=(b>>>0)?1:0', v: '((a^b)&(a^t))>>>31' }; return f; }
  somaC(rd, a, b, fl) { const f = { js: `a=${a};b=${b};q=c;t=a+b+q|0;r[${rd}]=t;`, cy: 1, le: CC }; if (fl) f.fl = { nz: 't', c: '(a>>>0)+(b>>>0)+q>4294967295?1:0', v: '((a^t)&(b^t))>>>31' }; return f; }
  logica(rd, e, fl, carry) { const g = fl && carry, f = { js: (g ? `q=${carry};` : '') + `t=${e}|0;` + (rd == null ? '' : `r[${rd}]=t;`), cy: 1 }; if (fl) { f.fl = { nz: 't' }; if (g) f.fl.c = 'q'; } return f; }
  /* deslocamento por constante: expressão e carry */
  desl(x, tipo, n) {
    if (tipo === 0) return n ? [`(${x}<<${n})`, `${x}>>>${32 - n}&1`] : [x, null];
    if (tipo === 1) return n ? [`(${x}>>>${n})`, `${x}>>>${n - 1}&1`] : ['0', `${x}>>>31`];
    if (tipo === 2) return n ? [`(${x}>>${n})`, `${x}>>>${n - 1}&1`] : [`(${x}>>31)`, `${x}>>>31`];
    return n ? [`(${x}>>>${n}|${x}<<${32 - n})`, `${x}>>>${n - 1}&1`] : [`(c<<31|${x}>>>1)`, `${x}&1`, CC];
  }
  deslReg(rd, x, q, tipo, fl) {
    const e = ['b<32?a<<b:0', 'b<32?a>>>b:0', 'a>>(b<31?b:31)', '(b&31)?a>>>(b&31)|a<<32-(b&31):a'][tipo], ca = ['b?(b<=32?(b===32?a&1:a>>>32-b&1):0):c', 'b?(b<=32?a>>>b-1&1:0):c', 'b?(b<32?a>>>b-1&1:a>>>31):c', 'b?t>>>31:c'][tipo];
    const f = { js: `a=${x};b=${q}&255;t=(${e})|0;r[${rd}]=t;`, cy: 1 }; if (fl) { f.fl = { nz: 't', c: ca }; f.le = CC; } return f;
  }
  ld(rt, e, n, sg, ex) { const f = { 4: 'l32', 2: 'l16', 1: 'l8' }[n]; let x = `m.${f}(${e})`; if (sg) x = n === 1 ? `${x}<<24>>24` : `${x}<<16>>16`; return { js: `r[${rt}]=${x};`, cy: 2, mem: true, ...ex }; }
  st(rt, e, n) { return { js: `m.${{ 4: 'g32', 2: 'g16', 1: 'g8' }[n]}(${e},r[${rt}]);`, cy: 1, mem: true }; }
  multi(rn, lista, carrega, desce, escreve) {
    const n = lista.length; let js = `a=r[${rn}]${desce ? '-' + 4 * n : ''}|0;`, pcs = false;
    if (carrega) { if (escreve) js += `r[${rn}]=${desce ? 'a' : 'a+' + 4 * n};`; lista.forEach((k, i) => { if (k === 15) { js += `t=m.l32(a+${4 * i});`; pcs = true; } else js += `r[${k}]=m.l32(a+${4 * i});`; }); }
    else { lista.forEach((k, i) => { js += `m.g32(a+${4 * i},r[${k}]);`; }); if (escreve) js += `r[${rn}]=${desce ? 'a' : 'a+' + 4 * n};`; if (rn === 13) js += 'if(a<m.minSp)m.minSp=a;'; }
    const f = { js, cy: n + 1, mem: true }; if (pcs) { f.sai = 'm.salta(t);'; f.cyT = 3; } return f;
  }
  dec16(pc, h, noIt) {
    const x = (k) => `r[${k}]`, a3 = h & 7, b3 = h >> 3 & 7, c3 = h >> 6 & 7, d3 = h >> 8 & 7, i5 = h >> 6 & 31, i8 = h & 255, S = !noIt, nao = { js: `m.naoSei(${pc},${h},0);`, cy: 1 };
    switch (h >> 11) {
      case 0: case 1: case 2: { const [e, c] = this.desl(x(b3), h >> 11, i5); return this.logica(a3, e, S, c); }
      case 3: { const q = h & 1024 ? String(c3) : x(c3); return h & 512 ? this.sub(a3, x(b3), q, S) : this.soma(a3, x(b3), q, S); }
      case 4: return this.logica(d3, String(i8), S);
      case 5: return this.sub(null, x(d3), String(i8), true);
      case 6: return this.soma(d3, x(d3), String(i8), S);
      case 7: return this.sub(d3, x(d3), String(i8), S);
      case 8:
        if (!(h & 1024)) {
          const A = x(a3), B = x(b3);
          switch (h >> 6 & 15) {
            case 0: return this.logica(a3, `(${A}&${B})`, S); case 1: return this.logica(a3, `(${A}^${B})`, S);
            case 2: return this.deslReg(a3, A, B, 0, S); case 3: return this.deslReg(a3, A, B, 1, S); case 4: return this.deslReg(a3, A, B, 2, S);
            case 5: return this.somaC(a3, A, B, S); case 6: return this.somaC(a3, A, '~' + B, S); case 7: return this.deslReg(a3, A, B, 3, S);
            case 8: return this.logica(null, `(${A}&${B})`, true); case 9: return this.sub(a3, '0', B, S); case 10: return this.sub(null, A, B, true); case 11: return this.soma(null, A, B, true);
            case 12: return this.logica(a3, `(${A}|${B})`, S); case 13: return this.logica(a3, `Math.imul(${A},${B})`, S); case 14: return this.logica(a3, `(${A}&~${B})`, S); default: return this.logica(a3, `~${B}`, S);
          }
        } else {
          const rd = h & 7 | h >> 4 & 8, rm = h >> 3 & 15, M = rm === 15 ? String(pc + 4) : x(rm);
          switch (h >> 8 & 3) {
            case 0: if (rd === 15) return nao; return { js: `r[${rd}]=r[${rd}]+${M};`, cy: 1 };
            case 1: return this.sub(null, x(rd), M, true);
            case 2: if (rd === 15) return { js: `t=${M};`, sai: 'm.salta(t);', cy: 1, cyT: 2 }; return { js: `r[${rd}]=${M};`, cy: 1 };
            default: return { js: `t=${M};` + (h & 128 ? `r[14]=${pc + 3};` : ''), sai: 'm.salta(t);', cy: 1, cyT: 2 };
          }
        }
      case 9: { const e = (pc + 4 & ~3) + 4 * i8; return { js: `r[${d3}]=${this.f32[e - FLASH0 >> 2]};`, cy: 2 }; }
      case 10: case 11: { const e = `${x(b3)}+${x(c3)}`; return [() => this.st(a3, e, 4), () => this.st(a3, e, 2), () => this.st(a3, e, 1), () => this.ld(a3, e, 1, true), () => this.ld(a3, e, 4), () => this.ld(a3, e, 2), () => this.ld(a3, e, 1), () => this.ld(a3, e, 2, true)][h >> 9 & 7](); }
      case 12: return this.st(a3, `${x(b3)}+${4 * i5}`, 4); case 13: return this.ld(a3, `${x(b3)}+${4 * i5}`, 4);
      case 14: return this.st(a3, `${x(b3)}+${i5}`, 1); case 15: return this.ld(a3, `${x(b3)}+${i5}`, 1);
      case 16: return this.st(a3, `${x(b3)}+${2 * i5}`, 2); case 17: return this.ld(a3, `${x(b3)}+${2 * i5}`, 2);
      case 18: return this.st(d3, `r[13]+${4 * i8}`, 4); case 19: return this.ld(d3, `r[13]+${4 * i8}`, 4);
      case 20: return { js: `r[${d3}]=${(pc + 4 & ~3) + 4 * i8};`, cy: 1 }; case 21: return { js: `r[${d3}]=r[13]+${4 * i8};`, cy: 1 };
      case 22: case 23: {
        if ((h & 0xFF00) === 0xB000) return { js: `r[13]=r[13]${h & 128 ? '-' : '+'}${4 * (h & 127)};`, cy: 1 };
        if ((h & 0xF500) === 0xB100) { const alvo = pc + 4 + ((h >> 3 & 31 | h >> 4 & 32) << 1); return { js: '', sai: `if(r[${a3}]${h & 2048 ? '!==' : '==='}0){m.pc=${alvo};m.cyc+=2;}else m.pc=${pc + 2};`, cy: 1 }; }
        if ((h & 0xFF00) === 0xB200) return { js: `r[${a3}]=` + [`${x(b3)}<<16>>16`, `${x(b3)}<<24>>24`, `${x(b3)}&65535`, `${x(b3)}&255`][h >> 6 & 3] + ';', cy: 1 };
        if ((h & 0xFE00) === 0xB400 || (h & 0xFE00) === 0xBC00) { const L = []; for (let k = 0; k < 8; k++) if (h >> k & 1) L.push(k); if (h & 256) L.push(h & 2048 ? 15 : 14); return this.multi(13, L, !!(h & 2048), !(h & 2048), true); }
        if ((h & 0xFFE8) === 0xB660) return { js: `m.primask=${h >> 4 & 1};m.olha=true;`, cy: 1 };
        if ((h & 0xFFC0) === 0xBA00) return { js: `t=${x(b3)};r[${a3}]=t<<24|(t<<8&0xFF0000)|(t>>>8&0xFF00)|t>>>24;`, cy: 1 };
        if (h === 0xBF30) return { js: '', sai: `m.pc=${pc + 2};m.dorme=true;m.olha=true;`, cy: 1 };
        if ((h & 0xFF0F) === 0xBF00) return { js: '', cy: 1 };
        return nao;
      }
      case 24: case 25: { const L = []; for (let k = 0; k < 8; k++) if (h >> k & 1) L.push(k); const c = !!(h & 2048); return this.multi(d3, L, c, false, !c || !L.includes(d3)); }
      case 26: case 27: { const c = h >> 8 & 15; if (c > 13) return nao; return { js: '', cond: c, sai: `m.pc=${pc + 4 + sx(i8, 8) * 2};`, cy: 1, cyT: 2 }; }
      case 28: { const alvo = pc + 4 + sx(h & 2047, 11) * 2; return { js: '', sai: `m.pc=${alvo};`, segue: noIt ? null : alvo, cy: 3 }; }
    }
    return nao;
  }
  imed(i12) { /* constante modificada do Thumb-2 */
    const b = i12 & 255; if (i12 < 0x400) return [[b, b | b << 16, b << 8 | b << 24, b | b << 8 | b << 16 | b << 24][i12 >> 8] | 0, null];
    const n = i12 >> 7, v = 128 | i12 & 127, r = (v >>> n | v << 32 - n) | 0; return [r, String(r >>> 31)];
  }
  dados(op, S, rn, rd, B, carry, le) {
    const A = `r[${rn}]`, f = (d) => { if (le) d.le = (d.le || 0) | le; return d; }, so = rd === 15;
    switch (op) {
      case 0: return f(this.logica(so ? null : rd, `(${A}&${B})`, S, carry)); case 1: return f(this.logica(rd, `(${A}&~${B})`, S, carry));
      case 2: return f(this.logica(rd, rn === 15 ? B : `(${A}|${B})`, S, carry)); case 3: return f(this.logica(rd, rn === 15 ? `~${B}` : `(${A}|~${B})`, S, carry));
      case 4: return f(this.logica(so ? null : rd, `(${A}^${B})`, S, carry)); case 8: return f(this.soma(so ? null : rd, A, B, S));
      case 10: return f(this.somaC(rd, A, B, S)); case 11: return f(this.somaC(rd, A, `~${B}`, S)); case 13: return f(this.sub(so ? null : rd, A, B, S)); case 14: return f(this.sub(rd, B, A, S));
    }
    return null;
  }
  dec32(pc, h, h2, noIt) {
    const nao = { js: `m.naoSei(${pc},${h},${h2});`, cy: 1 }, rn = h & 15, rd = h2 >> 8 & 15, rt = h2 >> 12, rm = h2 & 15, x = (k) => `r[${k}]`;
    if ((h & 0xFE40) === 0xE800) { const L = []; for (let k = 0; k < 16; k++) if (h2 >> k & 1) L.push(k); const desce = (h >> 7 & 3) === 2, c = !!(h & 16); if ((h >> 7 & 3) % 3 === 0) return nao; return this.multi(rn, L, c, desce, !!(h & 32)); }
    if ((h & 0xFE40) === 0xE840) {
      const P = h >> 8 & 1, U = h >> 7 & 1, W = h >> 5 & 1, c = h >> 4 & 1;
      if (P || W) { const i = 4 * (h2 & 255) * (U ? 1 : -1), base = rn === 15 ? String(pc + 4 & ~3) : x(rn); let js = `a=${base}${P ? '+' + i : ''}|0;`; js += c ? `t=m.l32(a);q=m.l32(a+4);` : `m.g32(a,r[${rt}]);m.g32(a+4,r[${rd}]);`; if (W) js += `r[${rn}]=${base}+${i};`; if (c) js += `r[${rt}]=t;r[${rd}]=q;`; return { js, cy: 3, mem: true }; }
      if ((h & 0xFFF0) === 0xE8D0 && (h2 & 0xFFE0) === 0xF000) { const base = rn === 15 ? String(pc + 4) : x(rn); return { js: h2 & 16 ? `t=m.l16(${base}+(r[${rm}]<<1));` : `t=m.l8(${base}+r[${rm}]);`, sai: `m.pc=${pc + 4}+2*t;`, cy: 2, cyT: 3, mem: true }; }
      return nao;
    }
    if ((h & 0xFE00) === 0xEA00) { /* registrador deslocado */
      const [B, c, le] = this.desl(x(rm), h2 >> 4 & 3, h2 >> 10 & 28 | h2 >> 6 & 3); return this.dados(h >> 5 & 15, !!(h & 16), rn, rd, B, c, le) || nao;
    }
    if ((h & 0xFC00) === 0xEC00 || (h & 0xFE00) === 0xEE00) return this.fpu(pc, h, h2) || nao;
    if ((h & 0xF800) === 0xF000 && !(h2 & 0x8000)) {
      const i12 = (h >> 10 & 1) << 11 | (h2 >> 12 & 7) << 8 | h2 & 255;
      if (!(h & 512)) { const [v, c] = this.imed(i12); return this.dados(h >> 5 & 15, !!(h & 16), rn, rd, `(${v})`, c) || nao; }
      const i16 = rn << 12 | i12, l = h2 >> 10 & 28 | h2 >> 6 & 3, w = h2 & 31;
      switch (h >> 4 & 31) {
        case 0: return { js: `r[${rd}]=${rn === 15 ? pc + 4 & ~3 : x(rn)}+${i12};`, cy: 1 }; case 10: return { js: `r[${rd}]=${rn === 15 ? pc + 4 & ~3 : x(rn)}-${i12};`, cy: 1 };
        case 4: return { js: `r[${rd}]=${i16};`, cy: 1 }; case 12: return { js: `r[${rd}]=r[${rd}]&65535|${i16 << 16};`, cy: 1 };
        case 20: return { js: `r[${rd}]=${x(rn)}<<${31 - l - w}>>${31 - w};`, cy: 1 };
        case 28: return { js: `r[${rd}]=${x(rn)}<<${31 - l - w}>>>${31 - w};`, cy: 1 };
        case 22: { const mk = (2 << w) - (1 << l) | 0, B = rn === 15 ? '0' : `${x(rn)}<<${l}&${mk}`; return { js: `r[${rd}]=r[${rd}]&${~mk}|${B};`, cy: 1 }; }
      }
      return nao;
    }
    if ((h & 0xF800) === 0xF000) {
      const S = h >> 10 & 1, j1 = h2 >> 13 & 1, j2 = h2 >> 11 & 1, lo = h2 & 2047;
      if (h2 & 0x1000) { /* B.W e BL */
        const alvo = pc + 4 + ((sx(S, 1) << 24 | (j1 ^ S ^ 1) << 23 | (j2 ^ S ^ 1) << 22 | (h & 1023) << 12 | lo << 1) | 0);
        return h2 & 0x4000 ? { js: '', antes: `r[14]=${pc + 5};`, sai: `r[14]=${pc + 5};m.pc=${alvo};`, segue: noIt ? null : alvo, cy: 3 } : { js: '', sai: `m.pc=${alvo};`, segue: noIt ? null : alvo, cy: 3 };
      }
      if (h2 & 0x4000) return nao;
      const c = h >> 6 & 15; if (c < 14) return { js: '', cond: c, sai: `m.pc=${pc + 4 + (sx(S, 1) << 20 | j2 << 19 | j1 << 18 | (h & 63) << 12 | lo << 1)};`, cy: 1, cyT: 2 };
      if (h === 0xF3BF) return { js: '', sai: `m.pc=${pc + 4};`, cy: 3 }; /* DSB, ISB, DMB */
      if (h === 0xF3EF) { const y = h2 & 255; if (y === 16) return { js: `r[${rd}]=m.primask;`, cy: 1 }; if (y === 5) return { js: `r[${rd}]=m.ipsr;`, cy: 1 }; return nao; }
      if ((h & 0xFFF0) === 0xF380 && (h2 & 255) === 16) return { js: `m.primask=r[${rn}]&1;m.olha=true;`, cy: 1 };
      return nao;
    }
    if ((h & 0xFE00) === 0xF800) {
      const carrega = h >> 4 & 1, sg = h >> 8 & 1, n = 1 << (h >> 5 & 3); if (n === 8) return nao; let e, pos = '';
      if (rn === 15) { const a = (pc + 4 & ~3) + (h & 128 ? 1 : -1) * (h2 & 4095); e = String(a); }
      else if (h & 128) e = `${x(rn)}+${h2 & 4095}`;
      else if (!(h2 & 2048)) { if (h2 & 0x7C0) return nao; e = `${x(rn)}+(${x(rm)}<<${h2 >> 4 & 3})`; }
      else { const i = (h2 & 512 ? 1 : -1) * (h2 & 255), P = h2 & 1024, W = h2 & 256; if (W) { pos = `r[${rn}]=q+${i};`; const f = carrega ? this.ld(rt, P ? `q+${i}` : 'q', n, sg) : this.st(rt, P ? `q+${i}` : 'q', n); if (rt === 15) { if (!carrega || n < 4) return nao; return { js: `q=${x(rn)};${pos}t=m.l32(${P ? `q+${i}` : 'q'});`, sai: 'm.salta(t);', cy: 2, cyT: 3, mem: true }; } f.js = `q=${x(rn)};` + (carrega ? pos + f.js : f.js + pos) + (rn === 13 ? 'if(r[13]<m.minSp)m.minSp=r[13];' : ''); return f; } e = `${x(rn)}+${i}`; }
      if (rt === 15) { if (!carrega) return nao; if (n < 4) return { js: '', cy: 1 }; return { js: `t=m.l32(${e});`, sai: 'm.salta(t);', cy: 2, cyT: 3, mem: true }; }
      return carrega ? this.ld(rt, e, n, sg) : this.st(rt, e, n);
    }
    if ((h & 0xFF00) === 0xFA00) {
      if (!(h & 128) && (h2 & 0xF0F0) === 0xF000) return this.deslReg(rd, x(rn), x(rm), h >> 5 & 3, !!(h & 16));
      const rot = h2 >> 4 & 3, R = rot ? `(${x(rm)}>>>${8 * rot}|${x(rm)}<<${32 - 8 * rot})` : x(rm);
      if ((h2 & 0xF080) === 0xF080 && !(h & 128)) { const e = [`(${R}<<16>>16)`, `(${R}&65535)`, null, null, `(${R}<<24>>24)`, `(${R}&255)`][h >> 4 & 7]; if (!e) return nao; return { js: `r[${rd}]=${rn === 15 ? '' : x(rn) + '+'}${e};`, cy: 1 }; }
      if ((h & 0xFFF0) === 0xFAB0 && (h2 & 0xF0F0) === 0xF080) return { js: `r[${rd}]=Math.clz32(${x(rm)});`, cy: 1 };
      if ((h & 0xFFF0) === 0xFA90 && (h2 & 0xF0F0) === 0xF080) return { js: `t=${x(rm)};r[${rd}]=t<<24|(t<<8&0xFF0000)|(t>>>8&0xFF00)|t>>>24;`, cy: 1 };
      return nao;
    }
    if ((h & 0xFF80) === 0xFB00) {
      if ((h & 0x70) === 0 && !(h2 & 0xE0)) { const p = `Math.imul(${x(rn)},${x(rm)})`; return { js: `r[${rd}]=${h2 & 16 ? `r[${rt}]-${p}` : rt === 15 ? p : `r[${rt}]+${p}`};`, cy: h2 & 16 ? 2 : 1 }; }
      return nao;
    }
    if ((h & 0xFF80) === 0xFB80) {
      const op = h >> 4 & 7;
      if (op === 1) return { js: `a=${x(rn)};b=${x(rm)};r[${rd}]=b?a/b:0;`, cy: 6 }; if (op === 3) return { js: `a=${x(rn)};b=${x(rm)};r[${rd}]=b?(a>>>0)/(b>>>0):0;`, cy: 6 };
      if ((op === 0 || op === 2) && !(h2 & 0xF0)) { const g = op ? 'BigInt.asUintN(32,BigInt(' : 'BigInt(', f = op ? '))' : ')'; return { js: `q=${g}${x(rn)}${f}*${g}${x(rm)}${f};r[${rt}]=Number(BigInt.asIntN(32,q));r[${rd}]=Number(BigInt.asIntN(32,q>>32n));`, cy: 1 }; }
    }
    return nao;
  }
  fpu(pc, h, h2) {
    const D = h >> 6 & 1, vd = h2 >> 12, vn = h & 15, vm = h2 & 15, dp = h2 >> 8 & 1, sd = vd << 1 | D, sn = vn << 1 | h2 >> 7 & 1, sm = vm << 1 | h2 >> 5 & 1, rn = h & 15, R = Math.fround, F = (js, cy) => ({ js, cy, fp: true });
    if ((h2 & 0xE00) !== 0xA00) return null;
    if ((h & 0xFE00) === 0xEC00) {
      const P = h >> 8 & 1, U = h >> 7 & 1, W = h >> 5 & 1, L = h >> 4 & 1, i = 4 * (h2 & 255), base = rn === 15 ? String(pc + 4 & ~3) : `r[${rn}]`, pri = dp ? (D << 4 | vd) * 2 : sd;
      if (!P && !U && !W) { /* VMOV entre dois registradores e um par */
        const rt = h2 >> 12, rt2 = h & 15, k = dp ? (h2 >> 5 & 1) << 5 | vm << 1 : sm; return F(L ? `r[${rt}]=si[${k}];r[${rt2}]=si[${k + 1}];` : `si[${k}]=r[${rt}];si[${k + 1}]=r[${rt2}];`, 2);
      }
      if (P && !W) { const e = `${base}${U ? '+' : '-'}${i}|0`, f = F(L ? `a=${e};si[${pri}]=m.l32(a);` : `a=${e};m.g32(a,si[${pri}]);`, 2); if (dp) f.js += L ? `si[${pri + 1}]=m.l32(a+4);` : `m.g32(a+4,si[${pri + 1}]);`; f.mem = true; return f; }
      const n = h2 & 255; let js = `a=${base}${P ? '-' + i : ''}|0;`; for (let k = 0; k < n; k++) js += L ? `si[${pri + k}]=m.l32(a+${4 * k});` : `m.g32(a+${4 * k},si[${pri + k}]);`; if (W) js += `r[${rn}]=a${P ? '' : '+' + i};`; if (rn === 13) js += 'if(a<m.minSp)m.minSp=a;'; const f = F(js, 1 + n); f.mem = true; return f;
    }
    if ((h & 0xFF00) !== 0xEE00) return null;
    if (h2 & 16) {
      if (dp) return null; const rt = h2 >> 12;
      if ((h & 0xFFE0) === 0xEE00) return F(h & 16 ? `r[${rt}]=si[${sn}];` : `si[${sn}]=r[${rt}];`, 1);
      if (h === 0xEEF1) return rt === 15 ? { js: '', cy: 1, fp: true, fl: { nz: 'm.fnz', c: 'm.fc', v: 'm.fv' } } : F(`r[${rt}]=(m.fnz<0?1<<31:0)|(m.fnz===0?1<<30:0)|(m.fc<<29)|(m.fv<<28);`, 1);
      if (h === 0xEEE1) return F(`t=r[${rt}];m.fnz=t<0?-1:t&1<<30?0:1;m.fc=t>>29&1;m.fv=t>>28&1;`, 1);
      return null;
    }
    if (dp) return null;
    const o = h2 >> 6 & 1, d = `s[${sd}]`, n = `s[${sn}]`, m = `s[${sm}]`;
    switch ((h >> 5 & 4) | h >> 4 & 3) {
      case 0: return F(`${d}=${d}${o ? '-' : '+'}Math.fround(${n}*${m});`, 3); case 1: return F(`${d}=${o ? '-' : ''}Math.fround(${n}*${m})-${d};`, 3);
      case 2: return F(`${d}=${o ? '-' : ''}(${n}*${m});`, 1); case 3: return F(`${d}=${n}${o ? '-' : '+'}${m};`, 1); case 4: return F(`${d}=${n}/${m};`, 14);
      case 5: return F(`${d}=${o ? '-' : ''}(${n}*${m})-${d};`, 3); case 6: return F(`${d}=${d}${o ? '-' : '+'}${n}*${m};`, 3);
    }
    const o3 = h2 >> 6 & 3;
    if (!(o3 & 1)) { const i8 = (h & 15) << 4 | h2 & 15, b = i8 >> 6 & 1, v = (i8 >> 7) << 31 | (b ^ 1) << 30 | (b ? 31 : 0) << 25 | (i8 & 63) << 19; return F(`si[${sd}]=${v};`, 1); }
    const comp = (q) => F(`a=${d};b=${q};if(a<b){m.fnz=-1;m.fc=0;m.fv=0;}else if(a===b){m.fnz=0;m.fc=1;m.fv=0;}else if(a>b){m.fnz=1;m.fc=1;m.fv=0;}else{m.fnz=1;m.fc=1;m.fv=1;}`, 1);
    switch (h & 15) {
      case 0: return F(o3 === 1 ? `si[${sd}]=si[${sm}];` : `si[${sd}]=si[${sm}]&0x7FFFFFFF;`, 1); case 1: return o3 === 1 ? F(`si[${sd}]=si[${sm}]^-2147483648;`, 1) : F(`${d}=Math.sqrt(${m});`, 14);
      case 4: return comp(m); case 5: return comp('0'); case 8: return F(`${d}=si[${sm}]${o3 & 2 ? '' : '>>>0'};`, 1);
      case 12: if (!(o3 & 2)) return null; return F(`a=${m};si[${sd}]=a>0?(a>=4294967295?-1:a):0;`, 1);
      case 13: if (!(o3 & 2)) return null; return F(`a=${m};si[${sd}]=a>=2147483647?2147483647:a<=-2147483648?-2147483648:a;`, 1);
      case 10: case 11: case 14: case 15: { const u = h & 1, tam = h2 & 128 ? 32 : 16, fb = tam - (vm << 1 | h2 >> 5 & 1), e = 2 ** fb; if (tam !== 32) return null; return h & 4 ? F(`a=Math.trunc(${d}*${e});si[${sd}]=${u ? 'a<0?0:a>4294967295?-1:a' : 'a>2147483647?2147483647:a<-2147483648?-2147483648:a'};`, 1) : F(`${d}=(si[${sd}]${u ? '>>>0' : ''})/${e};`, 1); }
    }
    return null;
  }
}
