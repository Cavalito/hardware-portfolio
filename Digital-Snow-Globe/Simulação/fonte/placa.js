/* A placa em volta do microcontrolador: periféricos do STM32G031, driver da matriz,
 * acelerômetro, carregador, bateria, amplificador e o próprio globo na mão de alguém. */
'use strict';
const VREF_CAL = 1655, LSI = 32000, BIT = 40; /* 400 kHz: 40 ciclos por bit */
const num = (v, c) => Number(v).toLocaleString('pt-BR', { minimumFractionDigits: c, maximumFractionDigits: c });

/* Tensão de repouso de uma célula LiPo comum, de 0 a 100 % em passos de 10 % */
const OCV = [3.27, 3.61, 3.69, 3.73, 3.77, 3.81, 3.87, 3.94, 4.01, 4.10, 4.20];
const ocv = (s) => { if (s <= 0) return Math.max(2.4, 3.27 + s * 12); const x = Math.min(9.999, s * 10), k = x | 0; return OCV[k] + (OCV[k + 1] - OCV[k]) * (x - k); };
const CAPACIDADE = 500, R_CEL = 0.18; /* mAh e ohms (célula, proteção, Q1 e fios) */

/* IS31FL3733: o que importa para 137 LEDs ligados em 12 linhas e 14 colunas */
class Matriz {
  constructor(placa) { this.p = placa; this.zera(); }
  zera() { this.liga = new Uint8Array(24); this.pwm = new Uint8Array(192); this.cfg = 0; this.gcc = 0; this.pag = 0; this.livre = false; this.reg = 0; }
  get acesa() { return this.p.powered && this.p.sdb && (this.cfg & 1) === 1; }
  inicio(le) { this.k = 0; return this.p.world.defeito !== 'matriz'; }
  escreve(b) {
    if (this.k++ === 0) { this.reg = b; return; }
    const r = this.reg;
    if (r === 0xfe) { this.livre = b === 0xc5; return; }
    if (r === 0xfd) { if (this.livre) this.pag = b; else this.p.warn('página do IS31FL3733 trocada sem destravar'); this.livre = false; return; }
    if (this.pag === 0) { if (r < 24) this.liga[r] = b; } else if (this.pag === 1) { if (r < 192) { this.pwm[r] = b; if (r === 191) this.quadros = (this.quadros || 0) + 1; } }
    else if (this.pag === 3) { if (r === 0) this.cfg = b; else if (r === 1) this.gcc = b; else if (r === 15) this.pur = b; else if (r === 16) this.pdr = b; }
    this.reg++;
  }
  le() { if (this.pag === 3 && this.reg === 0x11) { const g = this.pag; this.zera(); this.pag = g; return 0; } this.reg++; return 0; }
  /* brilho de 0 a 1 em um LED, e corrente média total em mA */
  luz(i) { return this.acesa && this.liga[i >> 3] >> (i & 7) & 1 ? this.pwm[i] * this.gcc / 65025 : 0; }
  corrente() { if (!this.acesa) return 0; let s = 0; for (let i = 0; i < 192; i++) if (this.liga[i >> 3] >> (i & 7) & 1) s += this.pwm[i]; return s / 256 * this.gcc / 256 * 840 / 43 / 12.75; }
  mA() { return this.p.sdb ? 2 + this.corrente() : 0.002; }
}

/* LIS2DH12 */
class Acelerometro {
  constructor(placa) { this.p = placa; this.r = new Uint8Array(128); this.r[0x0f] = 0x33; this.r[0x20] = 7; this.f = [0, 0, 0]; this.t = 0; this.int1 = false; this.novo = true; }
  get taxa() { return [0, 1, 10, 25, 50, 100, 200, 400][this.r[0x20] >> 4] || 0; }
  inicio() { this.k = 0; return this.p.world.defeito !== 'sensor'; }
  escreve(b) { if (this.k++ === 0) { this.reg = b & 127; this.inc = b & 128; return; } if (this.reg < 0x1f || this.reg > 0x3f) this.p.warn('registrador do LIS2DH12 fora da faixa'); this.r[this.reg] = b; if (this.reg === 0x20) this.t = this.p.cyc + (this.taxa ? HZ / this.taxa : 0); if (this.inc) this.reg++; }
  le() { const v = this.r[this.reg]; if (this.reg === 0x26) this.novo = true; if (this.inc) this.reg++; return v; }
  /* uma amostra nova, na cadência programada */
  anda(c) {
    if (!this.taxa || c < this.t) return; this.t += HZ / this.taxa; if (this.t < c) this.t = c + HZ / this.taxa;
    const a = this.p.forca(), fs = 2 << (this.r[0x23] >> 4 & 3), lp = this.r[0x20] >> 3 & 1, passo = fs * 2 / (lp ? 256 : 1024);
    for (let k = 0; k < 3; k++) {
      const g = a[k] + this.p.gauss() * 0.006, q = Math.max(lp ? -128 : -512, Math.min(lp ? 127 : 511, Math.round(g / passo))), v = q * (lp ? 256 : 64) & 0xffff;
      this.r[0x28 + 2 * k] = v & 255; this.r[0x29 + 2 * k] = v >> 8; const x = q * passo; if (this.novo) this.f[k] = x; else this.f[k] += (x - this.f[k]) * 0.12; this.alto = this.alto || []; this.alto[k] = this.r[0x21] & 1 ? x - this.f[k] : x;
    }
    this.novo = false; const lim = (this.r[0x32] & 127) * fs * 0.008, cfg = this.r[0x30];
    this.int1 = (this.r[0x22] & 0x40) !== 0 && this.alto.some((x, k) => (cfg >> (2 * k + 1) & 1) && Math.abs(x) > lim);
  }
  mA() { return !this.taxa ? 0.0005 : this.r[0x20] >> 3 & 1 ? 0.003 : 0.011; }
}

class Placa extends Nucleo {
  constructor(firmware) {
    super(firmware); this.onLog = () => {}; this.onSom = null; this.seed = 4711; this.csr = 0; this.resets = 0; this.maxVolta = 0;
    this.world = { usb: false, vusb: 5, botao: false, temp: 25, defeito: '', ang: 0, frente: 0, ax: 0, ay: 0, soc: 0.8, tempo: 1 };
    this.sdb = false; this.amp = false; this.matriz = new Matriz(this); this.acel = new Acelerometro(this); this.mAh = 0; this.i = { bat: 0, leds: 0, usb: 0, carga: 0, total: 0 };
    this.vbat = ocv(this.world.soc); this.vsys = 0; this.vdd = 0; this.cv = false; this.cheia = false; this.aberta = false; this.placaT = 0; this.media = 0; this.ligaT = 0; this.zera(); this.powered = false;
  }
  get ms() { return this.cyc / MS; }
  log(kind, text) { this.onLog(this.ms, kind, text); }
  rnd() { this.seed = (Math.imul(this.seed, 1103515245) + 12345) & 0x7fffffff; return this.seed / 0x80000000; }
  gauss() { let s = 0; for (let k = 0; k < 6; k++) s += this.rnd(); return (s - 3) * 1.41; }
  muda(f) { f(this.world); this.fonte(0); this.bordas(); this.nextEv = 0; }
  /* Força específica nos eixos do sensor: ele está no verso, com X para baixo, Y para a esquerda e Z para trás.
   * ang em radianos, positivo quando o lado direito desce; frente: quanto a placa deita para trás */
  forca() {
    const w = this.world, c = Math.cos(w.ang), s = Math.sin(w.ang), fx = w.ax, fy = 1 + w.ay;
    const dir = c * fx - s * fy, cima = s * fx + c * fy, f = Math.cos(w.frente);
    return [-cima * f, -dir, -cima * Math.sin(w.frente)];
  }

  /* ---------- partida ---------- */
  reset(flags, why) { this.zera(); this.csr |= flags | 1 << 26; this.partida(); this.fed = 0; this.resets++; this.log('reset', why); this.didReset = true; }
  apaga(why) { this.zera(); this.powered = false; this.dorme = false; this.matriz.zera(); this.acel = new Acelerometro(this); this.saidas(); if (why) this.log('reset', why); }
  zera() {
    this.gpio = [0xEBFFFFFF | 0, -1].map((m) => ({ MODER: m, OTYPER: 0, PUPDR: 0, ODR: 0, AFR: [0, 0] }));
    this.rcc = { CR: 0x500, IOPENR: 0, APBENR1: 0, APBENR2: 0, CCIPR: 0, CSR: 0 }; this.flash_ = 0x40600; this.pwr = 0x208; this.scr = 0;
    this.sys = { ctrl: 0, load: 0, t: INF, pend: false }; this.nvic = { en: 0, ipr: new Int32Array(8), shpr3: 0 };
    this.wdg = { on: false, PR: 0, RLR: 0xfff, unlocked: false, busy: 0, t: INF };
    this.adc = { ISR: 0, CR: 0, CFGR1: 0, CFGR2: 0, SMPR: 0, CHSELR: 0, CCR: 0, DR: 0, t: INF, what: 0, seq: [] };
    this.ext = { RT: 0, FT: 0, RP: 0, FP: 0, IMR: 0xfff80000 | 0, pin: -1 };
    this.lp = { ISR: 0, IER: 0, CFGR: 0, CR: 0, ARR: 1, t: INF, ok: INF };
    this.tim = { CR1: 0, DIER: 0, SR: 0, CCMR1: 0, CCER: 0, PSC: 0, ARR: 0xffff, RCR: 0, CCR1: 0, BDTR: 0, t: INF };
    this.i2 = { CR1: 0, CR2: 0, TIMINGR: 0, ISR: 1, RXDR: 0, t: INF, fase: '', n: 0, alvo: null, data: 0 };
    this.saidas();
  }
  get stop() { const s = this.dorme && (this.scr & 4) !== 0; if (s) this.dormiu = true; return s; }
  levels() {
    const e = (this.ext.RP | this.ext.FP) & this.ext.IMR;
    return ((e & 3 ? 32 : 0) | (e & 12 ? 64 : 0) | (this.tim.SR & this.tim.DIER & 1 ? 1 << 13 : 0) | (this.lp.ISR & this.lp.IER & 2 && (!this.stop || this.ext.IMR & 1 << 29) ? 1 << 17 : 0)) & this.nvic.en;
  }

  /* ---------- pinos ---------- */
  out(p, k) { const g = this.gpio[p]; return (g.MODER >>> (2 * k) & 3) === 1 ? g.ODR >> k & 1 : -1; }
  af(p, k, f) { const g = this.gpio[p]; return (g.MODER >>> (2 * k) & 3) === 2 && (g.AFR[k >> 3] >>> (4 * (k & 7)) & 15) === f; }
  saidas() {
    this.sdb = this.powered && this.out(1, 0) === 1; this.amp = this.powered && this.out(1, 1) === 1;
    this.en1 = this.powered && this.out(0, 6) === 1; this.ce = this.powered && this.out(0, 7) === 1;
    /* barramento preso: nove pulsos de SCL soltam o SDA */
    const scl = this.out(1, 6); if (this.preso && scl === 0 && this.sclAntes !== 0) { if (--this.preso === 0) this.log('estado', 'SDA solto pelos pulsos de recuperação'); } this.sclAntes = scl;
  }
  entrada(p) {
    const g = this.gpio[p], w = this.world; let v = 0;
    if (p === 0) v = (this.acel.int1 ? 1 : 0) | (w.botao ? 0 : 2) | (this.pgood ? 0 : 4) | (this.i.carga > 0 && !this.cheia ? 0 : 8); else v = (this.preso ? 64 : 192);
    for (let k = 0; k < 16; k++) { const m = g.MODER >>> (2 * k) & 3; if (m === 3) v &= ~(1 << k); else if (m === 1) v = g.OTYPER >> k & 1 ? (g.ODR >> k & 1 ? v : v & ~(1 << k)) : v & ~(1 << k) | g.ODR & 1 << k; }
    return v;
  }
  bordas() { if (!this.powered) return; const e = this.ext, v = this.entrada(0) & 7; if (e.pin >= 0) { const s = v & ~e.pin, d = e.pin & ~v; if (s & e.RT) e.RP |= s & e.RT; if (d & e.FT) e.FP |= d & e.FT; if (s | d) this.chk = true; } e.pin = v; }

  /* ---------- registradores ---------- */
  clocked(name, ok) { if (!ok) this.warn(name + ' usado com o relógio desligado'); return ok; }
  pr(a, n) {
    const off = a & 0x3ff, top = a >>> 16;
    if (a === 0x1FFF75AA) return VREF_CAL;
    if (top === 0x5000) {
      const p = a >> 10 & 63; if (p > 1 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return 0; const g = this.gpio[p];
      switch (off) { case 0: return g.MODER; case 4: return g.OTYPER; case 12: return g.PUPDR; case 16: return this.entrada(p); case 20: return g.ODR; case 32: return g.AFR[0]; case 36: return g.AFR[1]; default: return 0; }
    }
    if (top === 0xE000) { const N = this.nvic; if (a === 0xE000E010) return this.sys.ctrl; if (a === 0xE000E014) return this.sys.load; if (a === 0xE000E100) return N.en; if (a >= 0xE000E400 && a < 0xE000E420) return N.ipr[(a - 0xE000E400) >> 2]; if (a === 0xE000ED10) return this.scr; if (a === 0xE000ED20) return N.shpr3; return 0; }
    if (n !== 4) this.warn('registrador lido com largura errada em 0x' + a.toString(16));
    switch (a & ~0x3ff) {
      case 0x40021000: { const c = this.rcc; switch (off) { case 0: return c.CR; case 0x34: return c.IOPENR; case 0x3C: return c.APBENR1; case 0x40: return c.APBENR2; case 0x54: return c.CCIPR; case 0x60: return this.csr | c.CSR; default: return 0; } }
      case 0x40022000: return off === 0 ? this.flash_ : 0;
      case 0x40007000: return off === 0 ? this.pwr : 0;
      case 0x40003000: return off === 0xC ? (this.cyc < this.wdg.busy ? 3 : 0) : off === 4 ? this.wdg.PR : off === 8 ? this.wdg.RLR : 0;
      case 0x40021800: { const e = this.ext; switch (off) { case 0: return e.RT; case 4: return e.FT; case 12: return e.RP; case 16: return e.FP; case 0x80: return e.IMR; default: return 0; } }
      case 0x40007C00: { const l = this.lp; if (!this.clocked('LPTIM1', this.rcc.APBENR1 >>> 31)) return 0; this.lpAnda(); switch (off) { case 0: return l.ISR; case 8: return l.IER; case 12: return l.CFGR; case 16: return l.CR; case 24: return l.ARR; default: return 0; } }
      case 0x40012C00: { const t = this.tim; if (!this.clocked('TIM1', this.rcc.APBENR2 >> 11 & 1)) return 0; switch (off) { case 0: return t.CR1; case 12: return t.DIER; case 16: return t.SR; case 24: return t.CCMR1; case 32: return t.CCER; case 0x34: return t.CCR1; case 0x44: return t.BDTR; default: return 0; } }
      case 0x40005400: { const i = this.i2; if (!this.clocked('I2C1', this.rcc.APBENR1 >> 21 & 1)) return 0; if (i.t <= this.cyc) this.i2cAnda(); switch (off) { case 0: return i.CR1; case 4: return i.CR2; case 16: return i.TIMINGR; case 0x18: return i.ISR | (this.preso && i.CR1 & 1 ? 1 << 15 : 0); case 0x24: this.i2cLido(); return i.RXDR; default: return 0; } }
      case 0x40012400: { const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return 0; this.adcAnda();
        switch (off) { case 0: return d.ISR; case 8: return d.CR; case 12: return d.CFGR1; case 0x10: return d.CFGR2; case 0x14: return d.SMPR; case 0x28: return d.CHSELR; case 0x40: d.ISR &= ~4; return d.DR; case 0x308: return d.CCR; default: return 0; } }
    }
    return top === 0x4000 || top === 0x4001 || top === 0x4002 ? 0 : undefined;
  }
  pw(a, n, v) {
    const off = a & 0x3ff, top = a >>> 16;
    if (top === 0x5000) {
      const p = a >> 10 & 63; if (p > 1 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return; const g = this.gpio[p];
      if (off === 24) { const o = (g.ODR & ~(v >>> 16) | v & 0xffff) & 0xffff; if (o === g.ODR) return; g.ODR = o; }
      else switch (off) { case 0: g.MODER = v; break; case 4: g.OTYPER = v & 0xffff; break; case 12: g.PUPDR = v; break; case 20: g.ODR = v & 0xffff; break; case 32: g.AFR[0] = v; break; case 36: g.AFR[1] = v; break; }
      this.saidas(); return;
    }
    if (top === 0xE000) {
      const N = this.nvic, s = this.sys; this.chk = true; this.nextEv = 0;
      if (a === 0xE000E010) { if ((v & 1) && !(s.ctrl & 1)) s.t = this.cyc + s.load + 1; if (!(v & 1)) s.t = INF; s.ctrl = v; } else if (a === 0xE000E014) s.load = v & 0xffffff;
      else if (a === 0xE000E100) N.en |= v; else if (a === 0xE000E180) N.en &= ~v; else if (a >= 0xE000E400 && a < 0xE000E420) N.ipr[(a - 0xE000E400) >> 2] = v; else if (a === 0xE000ED20) N.shpr3 = v; else if (a === 0xE000ED10) this.scr = v;
      else if (a === 0xE000ED0C && (v >>> 16) === 0x05FA && v & 4) this.reset(1 << 28, 'Reset pedido pelo próprio firmware'); return;
    }
    if (n !== 4) this.warn('registrador escrito com largura errada em 0x' + a.toString(16));
    this.nextEv = 0;
    switch (a & ~0x3ff) {
      case 0x40021000: { const c = this.rcc; if (off === 0) c.CR = v; else if (off === 0x34) c.IOPENR = v; else if (off === 0x3C) c.APBENR1 = v; else if (off === 0x40) c.APBENR2 = v; else if (off === 0x54) c.CCIPR = v; else if (off === 0x60) { c.CSR = v & 1 ? 3 : 0; if (v & 1 << 23) this.csr = 0; } return; }
      case 0x40022000: if (off === 0) this.flash_ = v; return;
      case 0x40007000: if (off === 0) this.pwr = v; return;
      case 0x40015800: return;
      case 0x40003000: { const w = this.wdg;
        if (off === 0) { if (v === 0xCCCC) { w.on = true; w.t = this.cyc + 4096 * 4 * HZ / LSI; } if (v === 0x5555) w.unlocked = true; if (v === 0xAAAA) { w.unlocked = false; if (this.fed && !this.dormiu) this.maxVolta = Math.max(this.maxVolta, this.cyc - this.fed); this.dormiu = false; this.fed = this.cyc; if (w.on) w.t = this.cyc + (w.RLR + 1) * (4 << w.PR) * HZ / LSI; } }
        else if (w.unlocked) { if (off === 4) w.PR = v & 7; if (off === 8) w.RLR = v & 0xfff; w.busy = this.cyc + 160 * US; } else this.warn('watchdog alterado sem destravar'); return; }
      case 0x40021800: { const e = this.ext; this.chk = true; switch (off) { case 0: e.RT = v; break; case 4: e.FT = v; break; case 12: e.RP &= ~v; break; case 16: e.FP &= ~v; break; case 0x80: e.IMR = v; break; } return; }
      case 0x40007C00: { const l = this.lp; if (!this.clocked('LPTIM1', this.rcc.APBENR1 >>> 31)) return; this.chk = true;
        if (off === 4) l.ISR &= ~v; else if (off === 8) { if (l.CR & 1) this.warn('LPTIM1 configurado ligado'); l.IER = v; } else if (off === 12) { if (l.CR & 1) this.warn('LPTIM1 configurado ligado'); l.CFGR = v; }
        else if (off === 16) { if (v & 2) { if (!(l.CR & 1)) this.warn('LPTIM1 disparado desligado'); l.t = this.cyc + (l.ARR + 1) * (1 << (l.CFGR >> 9 & 7)) * HZ / LSI; } if (!(v & 1)) l.t = l.ok = INF; l.CR = v & 1; }
        else if (off === 24) { if (!(l.CR & 1)) this.warn('ARR do LPTIM1 escrito com ele desligado'); l.ARR = v & 0xffff; l.ok = this.cyc + 3 * HZ / LSI; } return; }
      case 0x40012C00: { const t = this.tim; if (!this.clocked('TIM1', this.rcc.APBENR2 >> 11 & 1)) return; this.chk = true;
        switch (off) { case 0: if (v & 1 && !(t.CR1 & 1)) t.t = this.cyc + (t.ARR + 1) * (t.PSC + 1) * (t.RCR + 1); if (!(v & 1)) t.t = INF; t.CR1 = v; break; case 12: t.DIER = v; break; case 16: t.SR &= v; break; case 24: t.CCMR1 = v; break; case 32: t.CCER = v; break; case 0x28: t.PSC = v & 0xffff; break; case 0x2C: t.ARR = v & 0xffff; break; case 0x30: t.RCR = v & 0xffff; break; case 0x34: t.CCR1 = v & 0xffff; break; case 0x44: t.BDTR = v; break; case 20: if (v & 1) t.SR |= 1; break; } return; }
      case 0x40005400: if (this.clocked('I2C1', this.rcc.APBENR1 >> 21 & 1)) this.i2cEscreve(off, v); return;
      case 0x40012400: { const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return; this.adcAnda();
        switch (off) { case 0: d.ISR &= ~v; break; case 12: d.CFGR1 = v; break; case 0x10: if (d.CR & 1) this.warn('relógio do ADC trocado com ele ligado'); d.CFGR2 = v; break; case 0x14: d.SMPR = v; break; case 0x308: d.CCR = v; break; case 0x28: d.CHSELR = v; d.what = 1; d.t = this.cyc + 16; break;
          case 8: if (v & 1 << 31) { if (!(v & 1 << 28)) this.warn('ADC calibrado sem regulador'); d.CR = v; d.what = 2; d.t = this.cyc + 164 * 2; }
            else if (v & 2) { d.CR = v & ~3; d.ISR &= ~1; }
            else if (v & 4) { if (!(d.ISR & 1)) this.warn('ADC iniciado antes de ficar pronto'); d.CR = v; d.seq = []; for (let k = 0; k < 19; k++) if (d.CHSELR >> k & 1) d.seq.push(k); this.converte(); }
            else { if (v & 1 && !(d.CR & 1)) { d.what = 4; d.t = this.cyc + 64; } d.CR = v; } } return; }
    }
    return top === 0x4000 || top === 0x4001 || top === 0x4002 ? undefined : false;
  }

  /* ---------- I2C1 mestre ---------- */
  i2cEscreve(off, v) {
    const i = this.i2;
    if (off === 0) { i.CR1 = v; if (!(v & 1)) { i.ISR = 1; i.t = INF; i.fase = ''; i.alvo = null; } } else if (off === 16) { if (i.CR1 & 1) this.warn('TIMINGR escrito com o I2C ligado'); i.TIMINGR = v; }
    else if (off === 0x18) { if (v & 1) { i.ISR |= 1; i.ISR &= ~2; } } else if (off === 0x1C) i.ISR &= ~(v & 0x3f38);
    else if (off === 4) {
      if (v & 1 << 13) {
        if (!(i.CR1 & 1)) this.warn('I2C iniciado desligado'); if (!this.af(1, 6, 6) || !this.af(1, 7, 6) || (this.gpio[1].OTYPER & 0xc0) !== 0xc0) this.warn('pinos do I2C sem a função certa');
        if ((i.TIMINGR >>> 0) !== 0x10320309) this.warn('I2C fora da tabela de 400 kHz'); i.CR2 = v; i.n = v >> 16 & 255; i.fase = 'end'; i.ISR = (i.ISR & ~0x40) | 1 << 15; i.t = this.cyc + 10 * BIT; if (this.preso) i.t = INF;
      } else { i.CR2 = v; if (v & 1 << 14) { i.fase = 'stop'; i.t = this.cyc + 2 * BIT; } }
    } else if (off === 0x28) { if (!(i.ISR & 2)) { this.warn('I2C: TXDR escrito sem TXIS'); return; } i.ISR &= ~3; i.data = v & 255; i.fase = 'tx'; i.t = this.cyc + 9 * BIT; }
  }
  i2cFim() { const i = this.i2; if (i.CR2 & 1 << 25) { i.fase = 'stop'; i.t = this.cyc + 2 * BIT; } else { i.ISR |= 0x40; i.t = INF; } }
  i2cLido() { const i = this.i2; if (!(i.ISR & 4)) return; i.ISR &= ~4; if (--i.n) { i.fase = 'rx'; i.t = this.cyc + 9 * BIT; } else this.i2cFim(); }
  i2cAnda() {
    const i = this.i2; i.t = INF;
    if (i.fase === 'end') {
      const e = i.CR2 >> 1 & 127, le = i.CR2 >> 10 & 1; i.CR2 &= ~(1 << 13); i.alvo = !this.powered ? null : e === 0x50 ? this.matriz : e === 0x19 ? this.acel : null;
      if (!i.alvo || !(le ? this.world.defeito !== (e === 0x50 ? 'matriz' : 'sensor') : i.alvo.inicio())) { i.ISR |= 16; i.fase = 'stop'; i.t = this.cyc + 2 * BIT; return; }
      if (le) { i.fase = 'rx'; i.t = this.cyc + 9 * BIT; } else i.ISR |= 3;
    } else if (i.fase === 'tx') { i.alvo.escreve(i.data); if (--i.n) i.ISR |= 3; else { i.ISR |= 1; this.i2cFim(); } }
    else if (i.fase === 'rx') { i.RXDR = i.alvo.le(); i.ISR |= 4; }
    else if (i.fase === 'stop') { i.ISR = (i.ISR & ~(1 << 15)) | 32; i.fase = ''; i.alvo = null; }
  }

  /* ---------- ADC ---------- */
  converte() { const d = this.adc, s = [1.5, 3.5, 7.5, 12.5, 19.5, 39.5, 79.5, 160.5][d.SMPR & 7]; d.what = 3; d.t = this.cyc + (s + 12.5) * [1, 2, 4, 1][d.CFGR2 >>> 30]; }
  adcAnda() {
    const d = this.adc; if (this.cyc < d.t) return; d.t = INF;
    if (d.what === 1) d.ISR |= 1 << 13; else if (d.what === 2) d.CR &= 0x7fffffff; else if (d.what === 4) d.ISR |= 1;
    else {
      const ch = d.seq.shift(); let v = 0; if (ch !== 13 && ((this.gpio[0].MODER >>> 2 * ch) & 3) !== 3) this.warn('PA' + ch + ' fora do modo analógico');
      if (ch === 13) { if (!(d.CCR & 1 << 22)) this.warn('referência interna desligada'); v = VREF_CAL * 3 / 4095; } else if (ch === 4) v = this.vbat / 2; else if (ch === 5) v = this.vts;
      d.DR = Math.max(0, Math.min(4095, Math.round(v / this.vdd * 4095 + this.gauss()))); d.ISR |= 4; d.CR &= ~4; if (!d.seq.length) d.ISR |= 8;
    }
  }
  lpAnda() { const l = this.lp; if (l.ok <= this.cyc) { l.ok = INF; l.ISR |= 16; } if (l.t <= this.cyc) { l.t = INF; l.ISR |= 2; this.chk = true; } }

  /* ---------- tempo ---------- */
  events() {
    for (let guard = 0; guard < 60; guard++) {
      const c = this.cyc; let did = false;
      if (this.powered) {
        const s = this.sys, w = this.wdg, t = this.tim, l = this.lp;
        if (s.t <= c) { s.t += s.load + 1; if (s.t <= c) s.t = c + s.load + 1; if (s.ctrl & 2 && !this.stop) { s.pend = true; this.chk = true; } did = true; }
        if (t.t <= c) { t.t += (t.ARR + 1) * (t.PSC + 1) * (t.RCR + 1); if (!this.stop) { t.SR |= 1; this.chk = true; this.som(); } did = true; }
        if (this.i2.t <= c) { this.i2cAnda(); did = true; } if (l.t <= c || l.ok <= c) { this.lpAnda(); did = true; }
        if (w.t <= c) { this.csr |= 1 << 29; this.reset(1 << 29, 'Reset pelo watchdog'); this.didReset = false; did = true; }
      }
      if (this.placaT <= c) { this.placaT += MS; if (this.powered) { this.acel.anda(c); this.bordas(); } this.fonte(1); did = true; } if (!did) break;
    }
    this.nextEv = this.powered ? Math.min(this.sys.t, this.tim.t, this.i2.t, this.lp.t, this.lp.ok, this.wdg.t, this.placaT) : this.placaT;
  }
  som() {
    const t = this.tim, vivo = this.amp && this.af(0, 8, 2) && t.BDTR & 1 << 15 && t.CCER & 1; const v = vivo ? t.CCR1 - 128 : 0;
    this.somRms = (this.somRms || 0) * 0.999 + v * v * 0.001; if (this.onSom) this.onSom(this.world.defeito === 'som' ? 0 : v / 128);
  }

  /* ---------- alimentação, a cada milissegundo ---------- */
  fonte(ms) {
    const w = this.world, i = this.i;
    i.leds = this.matriz.corrente();
    const toca = this.amp ? 4 + (this.somRms || 0) / 16384 * 90 : 0, mcu = !this.powered ? 0 : this.stop ? 0.0037 : 1.0;
    const carga = this.powered ? this.matriz.mA() + mcu + this.acel.mA() + toca + 0.0021 + 0.0016 + (this.sdb ? 0.1 : 0) : 0; i.total = carga;
    /* BQ24074: entrada boa entre 3,3 V (e acima da bateria) e 10,5 V */
    const oc = ocv(w.soc), boa = w.usb && w.vusb > 3.4 && w.vusb > this.vbat + 0.08 && w.vusb < 10.5; this.pgood = boa;
    const limite = !boa ? 0 : w.vusb < 4.5 ? 40 : this.en1 ? 480 : 95;
    const ntc = w.defeito === 'ntc' ? INF : 10000 * Math.exp(3977 * (1 / (w.temp + 273.15) - 1 / 298.15)); this.vts = boa ? Math.min(this.vdd || 0, 75e-6 * ntc) : 0;
    const quente = w.temp > 50 || w.temp < 0 || w.defeito === 'ntc', pode = boa && !this.ce && !quente && !this.aberta && w.vusb >= 4.5;
    let ich = 0;
    if (pode && !this.cheia) { const max = oc < 3 ? 21.9 : 221.4; ich = Math.max(0, Math.min(max, limite - carga, (4.2 - oc) / R_CEL * 1000)); if (oc + ich * R_CEL / 1000 > 4.19 && ich < 22.7 && limite - carga > 30) { this.cheia = true; this.log('estado', 'Carga completa'); } }
    if (!boa || oc < 4.08) this.cheia = false; i.carga = ich;
    const falta = boa ? Math.max(0, carga - limite) : carga; i.bat = this.aberta ? 0 : ich - falta - (boa ? 0.0065 : 0.0043); i.usb = boa ? Math.min(limite, carga + ich) + 1.1 : 0;
    this.vbat = this.aberta ? 0 : oc + i.bat * R_CEL / 1000;
    const h = ms / 3600000 * w.tempo; w.soc = Math.min(1, w.soc + i.bat * h / CAPACIDADE); this.mAh -= Math.min(0, i.bat) * h; this.media += (Math.abs(i.bat) - this.media) * Math.min(1, ms / 400);
    /* proteção da célula: abre em 2,75 V e só fecha com carregador */
    if (!this.aberta && this.vbat < 2.75 && !boa) { this.aberta = true; this.log('estado', 'A proteção da célula abriu'); } if (this.aberta && boa) { this.aberta = false; }
    this.vsys = boa ? Math.min(4.4, w.vusb - 0.1) : Math.max(0, this.vbat - 0.03);
    const vdd = Math.min(3.0, Math.max(0, this.vsys - 0.05)); this.vdd = vdd;
    if (this.powered && vdd < 2.0) this.apaga('Sem energia: a placa apagou');
    else if (!this.powered && vdd > 2.2) { this.powered = true; this.csr = 0; for (let k = 0; k < this.m32.length; k++) this.m32[k] = this.rnd() * 4294967296; this.vts = 0; this.reset(1 << 27, 'Placa energizada: o microcontrolador partiu'); this.didReset = false; }
  }
}
