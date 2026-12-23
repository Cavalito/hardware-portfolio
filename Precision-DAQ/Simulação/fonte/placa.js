/* A placa em volta do microcontrolador: periféricos do STM32G031, isolador, ADS124S08,
 * filtros de entrada e os sensores ligados nos bornes. */
'use strict';
const VREF_CAL = 1655, AVDD_OFF = 0.02;
const ESTADO = ['desligado', 'aguardando', 'ok', 'aberto', 'curto', 'abaixo da faixa', 'acima da faixa', 'sobrecarga', 'sem junta fria', 'sem conversor'];
const AVISO = ['conversor isolado sem resposta', 'entrada fora de 9 a 30 V', 'alimentação isolada fora da faixa', 'canal com defeito', 'valores de fábrica', 'última partida pelo watchdog', 'partida com o botão SERVICE', 'configuração não gravada'];
const TIPO_RTD = ['desligado', 'PT100', 'PT1000'], TIPO_TC = ['desligado', 'K', 'J', 'T', 'N'];

/* Sensores: as mesmas normas do firmware, escritas de novo aqui */
const rtdOhm = (t, r0) => r0 * (1 + 3.9083e-3 * t - 5.775e-7 * t * t + (t < 0 ? -4.183e-12 * (t - 100) * t ** 3 : 0));
const pol = (c, x) => c.reduceRight((s, k) => s * x + k, 0);
const ITS90 = {
  1: [0, [0, 0.394501280250e-1, 0.236223735980e-4, -0.328589067840e-6, -0.499048287770e-8, -0.675090591730e-10, -0.574103274280e-12, -0.310888728940e-14, -0.104516093650e-16, -0.198892668780e-19, -0.163226974860e-22], [-0.176004136860e-1, 0.389212049750e-1, 0.185587700320e-4, -0.994575928740e-7, 0.318409457190e-9, -0.560728448890e-12, 0.560750590590e-15, -0.320207200030e-18, 0.971511471520e-22, -0.121047212750e-25]],
  2: [760, [0, 0.503811878150e-1, 0.304758369300e-4, -0.856810657200e-7, 0.132281952950e-9, -0.170529583370e-12, 0.209480906970e-15, -0.125383953360e-18, 0.156317256970e-22], [0.296456256810e3, -0.149761277860e1, 0.317871039240e-2, -0.318476867010e-5, 0.157208190040e-8, -0.306913690560e-12]],
  3: [0, [0, 0.387481063640e-1, 0.441944343470e-4, 0.118443231050e-6, 0.200329735540e-7, 0.901380195590e-9, 0.226511565930e-10, 0.360711542050e-12, 0.384939398830e-14, 0.282135219250e-16, 0.142515947790e-18, 0.487686622860e-21, 0.107955392700e-23, 0.139450270620e-26, 0.797951539270e-30], [0, 0.387481063640e-1, 0.332922278800e-4, 0.206182434040e-6, -0.218822568460e-8, 0.109968809280e-10, -0.308157587720e-13, 0.454791352900e-16, -0.275129016730e-19]],
  4: [0, [0, 0.261591059620e-1, 0.109574842280e-4, -0.938411115540e-7, -0.464120397590e-10, -0.263033577160e-11, -0.226534380030e-13, -0.760893007910e-16, -0.934196678350e-19], [0, 0.259293946010e-1, 0.157101418800e-4, 0.438256272370e-7, -0.252611697940e-9, 0.643118193390e-12, -0.100634715190e-14, 0.997453389920e-18, -0.608632456070e-21, 0.208492293390e-24, -0.306821961510e-28]],
};
const tcMv = (k, t) => { const q = ITS90[k]; return t <= q[0] ? pol(q[1], t) : pol(q[2], t) + (k === 1 ? 0.1185976 * Math.exp(-0.1183432e-3 * (t - 126.9686) ** 2) : 0); };
const crc8 = (a) => { let c = 0; for (const b of a) { c ^= b; for (let k = 0; k < 8; k++) c = c & 128 ? (c << 1 ^ 7) & 255 : c << 1; } return c; };

/* Desvio de cada peça em relação ao valor nominal, dentro da tolerância do datasheet */
const PECAS = [
  { r15: 1.8e-4, sh1: 4e-4, sh2: -3e-4, vref: 1.5e-4, ganho: 5e-5, idac: 6e-3, rt1: 0.12, ii: 0.05e-9, vdda: 3.31 },
  { r15: -2.5e-4, sh1: -6e-4, sh2: 5e-4, vref: -2e-4, ganho: -4e-5, idac: -9e-3, rt1: -0.15, ii: -0.05e-9, vdda: 3.27 },
];
const TAXA = { 9: [2.656, 9e-6], 4: [56.504, 1e-6] }; /* ms por conversão e ruído sem ganho */
const RUIDO = { 1: 0.90e-6, 8: 0.14e-6, 32: 0.07e-6 };

/* ADS124S08 com os pinos ligados aos filtros e sensores */
class Conversor {
  constructor(placa) { this.p = placa; this.pino = Array.from({ length: 13 }, () => ({ v: 0, t: 0, alvo: 0, tau: 0, rampa: 0 })); this.apaga(); }
  apaga() { this.vivo = false; this.reg = null; this.dout = 1; this.fim = INF; this.pronto = false; this.cs = 1; }
  nasce(c) { this.vivo = true; this.reg = [0, 0x80, 0x01, 0, 0x14, 0x10, 0, 0xff, 0, 0x10, 0, 0, 0, 0, 0, 0x40, 0, 0]; this.livre = c + 4096 / 4.096 * US; this.fim = INF; this.pronto = false; this.dado = 0; this.st = 0; this.cmd = []; this.fila = []; this.liga(c); }
  V(k, c) { const n = this.pino[k], t = (c - n.t) / HZ; if (t <= 0) return n.v; if (n.rampa) { const d = n.alvo - n.v, m = n.rampa * t; return Math.abs(d) <= m ? n.alvo : n.v + Math.sign(d) * m; } return n.tau ? n.alvo + (n.v - n.alvo) * Math.exp(-t / n.tau) : n.alvo; }
  /* média do pino em uma janela, como o filtro digital faz */
  media(k, a, b) { let s = 0; for (let x = 0; x < 8; x++) s += this.V(k, a + (b - a) * (x + 0.5) / 8); return s / 8; }
  /* Recalcula para onde cada pino vai com a configuração e os sensores atuais */
  liga(c) {
    if (!this.vivo) return;
    const g = this.reg, w = this.p.world, q = this.p.pecas, av = this.p.avdd, d = w.defeito, corr = [0, 1e-5, 5e-5, 1e-4, 2.5e-4, 5e-4, 7.5e-4, 1e-3][g[6] & 15] || 0, ref = g[5] & 3, I0 = ref ? corr * (1 + q.idac) : 0, m1 = g[7] & 15, teste = (g[9] >> 5) === 7, tp = teste ? g[2] >> 4 : -1, tn = teste ? g[2] & 15 : -1, IB = 1e-5;
    if (corr && !ref) this.p.warn('fonte de corrente ligada sem a referência interna');
    const r15 = 4020 * (1 + q.r15), R = w.rtd.tipo ? rtdOhm(w.rtd.t, w.rtd.tipo === 1 ? 100 : 1000) : INF, elem = d === 'rtd_curto' ? 0.2 : d === 'rtd_aberto' ? INF : R, laco = d === 'fmais' || d === 'fmenos' ? INF : 3000 + elem + r15, tcj = w.borne + q.rt1, rt = d === 'rt1' ? INF : rtdOhm(tcj, 1000);
    let topo = 0, sp = null, sn = null, cj = 0; const lim = (Rt) => Math.min(I0, Math.max(0, av - 0.4) / Rt);
    if (m1 === 3 && laco < INF) topo = lim(laco) * r15; if (m1 === 8 && rt < INF) topo = lim(3000 + rt + r15) * r15;
    const i1 = m1 === 3 && laco < INF ? lim(laco) : 0;
    /* RTD: S− no lado de F−, S+ no lado de F+; elemento aberto isola S+ (e F+ vai ao teto pela fonte) */
    const temBase = d !== 'fmenos'; sn = d === 'smenos' ? null : temBase ? topo : null;
    if (d === 'smais') sp = null; else if (elem === INF) sp = m1 === 3 && I0 ? av : d === 'fmais' ? topo : null; else if (!temBase) sp = m1 === 3 && I0 ? av : null; else sp = d === 'fmais' ? topo : topo + i1 * elem;
    if (d === 'fmenos' && sp != null) sn = sp;
    cj = m1 === 8 ? (rt < INF ? topo + lim(3000 + rt + r15) * rt : av) : rt < INF ? topo : null;
    const ii = q.ii, fio = (k, v, C) => {
      const n = this.pino[k], agora = this.V(k, c), fonte = tp === k ? IB : tn === k ? -IB : 0; n.v = agora; n.t = c;
      if (v == null) { n.tau = 0; n.alvo = fonte > 0 ? av : 0; n.rampa = fonte ? IB / C : 2e-9 / C; }
      else { n.rampa = 0; n.tau = 3000 * C; n.alvo = Math.min(av, Math.max(0, v + (fonte + ii) * 3000)); } };
    fio(0, sp, 21e-9); fio(1, sn, 21e-9); fio(2, topo, 1e-9);
    const vb = g[8] & 0x20 ? av / 2 : null, tcOk = d !== 'tc_aberto' && w.tc.tipo, E = w.tc.tipo ? (tcMv(w.tc.tipo, w.tc.t) - tcMv(w.tc.tipo, w.borne)) / 1000 : 0;
    fio(5, vb, 21e-9); if (vb != null) { this.pino[5].alvo = vb; this.pino[5].tau = 350 * 21e-9; }
    fio(4, tcOk ? (vb == null ? null : vb + E) : null, 21e-9); if (tcOk && vb != null && tp === 4) this.pino[4].alvo = vb + E + IB * 6000;
    if (tcOk && vb != null) this.pino[4].alvo += ii * 3000;
    [6, 7].forEach((k, x) => fio(k, this.p.laco(x) / 1000 * 49.9 * (1 + (x ? q.sh2 : q.sh1)), 10e-9));
    fio(9, cj, 1e-9); this.pino[12].alvo = 0; this.vref0 = topo;
  }
  registra(k, v, c) { if (k === 1) { this.reg[1] &= v & 0x80 ? 255 : 127; return; } this.reg[k] = v; if (k < 10) { this.liga(c); if (k === 3 && !(v & 8) && v & 7) this.p.warn('PGA desligado com ganho diferente de 1'); } }
  inicia(c) {
    const g = this.reg, tx = TAXA[g[4] & 15]; if (!tx) { this.p.warn('taxa não modelada'); return; }
    if (!(g[4] & 0x20)) this.p.warn('modo contínuo não modelado');
    const esp = [14, 25, 64, 256, 1024, 2048, 4096, 1][g[3] >> 5] / 256 * MS, osc = 1 + this.p.pecas.idac, um = tx[0] * MS * osc;
    this.jan = [[c + esp, c + esp + um]]; if (g[4] & 0x80) this.jan.push([c + 2 * esp + um, c + 2 * esp + 2 * um]); this.fim = this.jan[this.jan.length - 1][1]; this.pronto = false;
  }
  avanca(c) { if (this.vivo && c >= this.fim) { this.fim = INF; this.converte(); this.pronto = true; this.dout = 0; } }
  converte() {
    const g = this.reg, q = this.p.pecas, mon = g[9] >> 5, chop = g[4] & 0x80, pga = g[3] & 8, G = 1 << (g[3] & 7), interna = (g[5] >> 2 & 3) === 2, av = this.p.avdd; let v, st = g[1] & 0x80;
    const janela = (k) => this.jan.reduce((s, j) => s + this.media(k, j[0], j[1]), 0) / this.jan.length, vr = interna ? 2.5 * (1 + q.vref) : Math.max(this.vref0, 1e-3);
    if (interna && !(g[5] & 3)) this.p.warn('referência interna escolhida e desligada');
    if (g[5] >> 6 === 1 && !interna && this.vref0 < 0.3) st |= 1;
    let ganho = G;
    if (mon === 2) v = 0.129 + 403e-6 * (this.p.world.borne + 4 - 25); else if (mon === 3) { v = av / 4; ganho = 1; } else if (mon === 4) { v = this.p.viso / 4; ganho = 1; }
    else {
      const a = janela(g[2] >> 4), b = janela(g[2] & 15); v = a - b;
      if (pga) { /* cada saída do PGA vai até 0,15 V dos trilhos */
        const cm = (a + b) / 2, hi = cm + G * v / 2, lo = cm - G * v / 2, L = 0.15, H = av - 0.15; if (g[6] & 0x80) st |= (hi > H ? 32 : 0) | (hi < L ? 16 : 0) | (lo > H ? 8 : 0) | (lo < L ? 4 : 0);
        v = (Math.min(av, Math.max(0, hi)) - Math.min(av, Math.max(0, lo))) / G;
      }
    }
    v += (chop ? 0.2e-6 : 15e-6 / ganho) + this.p.gauss() * (chop ? RUIDO[ganho] || 1e-6 : 9e-6 / ganho);
    this.dado = Math.max(-8388608, Math.min(8388607, Math.round(v * (1 + q.ganho) * ganho / vr * 8388608))); this.st = st;
  }
  seleciona(cs, c) { if (cs === this.cs) return; this.cs = cs; this.cmd = []; this.fila = []; if (!cs && this.vivo) { this.avanca(c); this.dout = this.pronto ? 0 : this.dout; } }
  /* um byte trocado na SPI */
  byte(b, c) {
    if (!this.vivo || this.cs) return 255; if (c < this.livre) this.p.warn('ADS124S08 acessado antes de 4096 ciclos da partida');
    this.avanca(c); const o = this.fila.length ? this.fila.shift() : 0;
    if (this.esc) { this.registra(this.esc.k++, b, c); if (!--this.esc.n) this.esc = null; }
    else if (this.lendo) { if (!this.fila.length) this.lendo = false; }
    else if (this.cmd.length) { const k = this.cmd[0] & 31, n = (b & 31) + 1; if ((this.cmd[0] & 0xe0) === 0x40) this.esc = { k, n }; else { this.fila = this.reg.slice(k, k + n); this.lendo = true; } this.cmd = []; }
    else if ((b & 0xe0) === 0x40 || (b & 0xe0) === 0x20) this.cmd = [b];
    else if (b === 0x06) { this.nasce(c); this.cs = 0; }
    else if (b === 0x08) this.inicia(c);
    else if (b === 0x12) { const d = [this.st, this.dado >> 16 & 255, this.dado >> 8 & 255, this.dado & 255]; this.fila = [...d, crc8(d)]; this.lendo = true; this.pronto = false; }
    else if (b !== 0) this.p.warn('comando desconhecido no ADS124S08: ' + b);
    this.dout = o & 1; return o;
  }
}

class Modulo extends Nucleo {
  constructor(firmware, n, rede, nome) {
    super(firmware); this.n = n; this.rede = rede; this.nome = nome; this.onLog = () => {}; this.seed = 12345 + n * 7919; this.pecas = PECAS[(n - 1) % 2]; this.csr = 0; this.resets = 0; this.maxVolta = 0;
    this.world = { vin: 24, liga: true, cabo: true, servico: false, borne: 25, rtd: { tipo: 1, t: 25 }, tc: { tipo: 1, t: 25 }, i: [12, 8], defeito: '', ruidoSpi: 0 };
    this.v = 0; this.v33 = 0; this.viso = 0; this.buck = INF; this.placaT = 0; this.ads = new Conversor(this); this.apaga();
  }
  get ms() { return this.cyc / MS; }
  get avdd() { return Math.max(0, this.viso - AVDD_OFF); }
  log(kind, text) { this.onLog(this.ms, kind, text); }
  rnd() { this.seed = (Math.imul(this.seed, 1103515245) + 12345) & 0x7fffffff; return this.seed / 0x80000000; }
  gauss() { let s = 0; for (let k = 0; k < 12; k++) s += this.rnd(); return s - 6; }
  /* corrente real em cada laço, com o limitador da placa */
  laco(x) { const d = this.world.defeito; if (d === 'laco' + (x + 1) + '_aberto') return 0; return Math.min(d === 'laco' + (x + 1) + '_curto' ? 1e3 : this.world.i[x], 37.6); }
  muda(f) { f(this.world); this.ads.liga(this.cyc); }

  /* ---------- partida ---------- */
  apaga() { this.powered = false; this.zera(); }
  reset(flags, why) { this.zera(); this.csr |= flags | 1 << 26; this.partida(); this.fed = 0; this.resets++; this.log('reset', why); this.didReset = true; }
  zera() {
    this.gpio = [0xEBFFFFFF | 0, -1].map((m) => ({ MODER: m, OTYPER: 0, PUPDR: 0, ODR: 0, AFR: [0, 0] }));
    this.rcc = { CR: 0x500, IOPENR: 0, APBENR1: 0, APBENR2: 0 }; this.fl = { ACR: 0x40600, CR: 0x80000000 | 0, SR: 0, key: 0, busy: 0, w: null };
    this.sys = { ctrl: 0, load: 0, t: INF, pend: false }; this.nvic = { en: 0, ipr: new Int32Array(8), shpr3: 0 };
    this.wdg = { on: false, PR: 0, RLR: 0xfff, unlocked: false, busy: 0, t: INF };
    this.adc = { ISR: 0, CR: 0, CFGR1: 0, CFGR2: 0, SMPR: 0, CHSELR: 0, CCR: 0, DR: 0, t: INF, what: 0, seq: [] };
    this.u = { CR1: 0, CR2: 0, CR3: 0, BRR: 0, RTOR: 0, ISR: 0xC0, RDR: 0, hold: -1, shift: -1, t: INF, rto: INF, de: false, deT: INF };
    this.spi = { CR1: 0, CR2: 0x700, rx: [], t: 0 }; this.pinos();
  }
  levels() { const b = this.u; return ((b.ISR & 128 && b.CR1 & 128) || (b.ISR & 64 && b.CR1 & 64) || (b.ISR & 0x28 && b.CR1 & 32) || (b.ISR & 0x800 && b.CR1 & 1 << 26) || (b.ISR & 1 && b.CR1 & 256) ? 1 << 27 : 0) & this.nvic.en; }

  /* ---------- pinos ---------- */
  out(p, k) { const g = this.gpio[p]; return (g.MODER >>> (2 * k) & 3) === 1 ? g.ODR >> k & 1 : -1; }
  af(p, k, f) { const g = this.gpio[p]; return (g.MODER >>> (2 * k) & 3) === 2 && (g.AFR[k >> 3] >>> (4 * (k & 7)) & 15) === f; }
  pinos() {
    this.ledCom = this.powered && this.out(0, 8) === 0; this.ledFlt = this.powered && this.out(0, 9) === 0;
    this.isoLiga = this.out(1, 0) !== 0; if (this.powered && this.out(1, 0) === 1 && !(this.gpio[1].OTYPER & 1)) this.warn('ISO_EN em push-pull contra a saída de falha do isolador');
    if (this.ads) this.ads.seleciona(this.out(0, 4) === 0 ? 0 : 1, this.cyc);
  }
  entrada(p) {
    const g = this.gpio[p]; let v = 0;
    if (p === 0) { this.ads.avanca(this.cyc); if (!this.ads.vivo || this.ads.cs || this.ads.dout) v |= 64; }
    else { if (!this.world.servico) v |= 16; if (this.isoLiga && this.world.defeito !== 'iso_curto') v |= 1; v |= 128; }
    for (let k = 0; k < 16; k++) { const m = g.MODER >>> (2 * k) & 3; if (m === 3) v &= ~(1 << k); else if (m === 1 && !(g.OTYPER >> k & 1)) v = v & ~(1 << k) | g.ODR & 1 << k; }
    return v;
  }

  /* ---------- registradores ---------- */
  clocked(name, ok) { if (!ok) this.warn(name + ' usado com o relógio desligado'); return ok; }
  pr(a, n) {
    const off = a & 0x3ff, top = a >>> 16;
    if (a === 0x1FFF75AA) return VREF_CAL;
    if (top === 0x5000) {
      const p = a >> 10 & 63; if (p > 1 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return 0; const g = this.gpio[p];
      switch (off) { case 0: return g.MODER; case 4: return g.OTYPER; case 12: return g.PUPDR; case 16: return this.entrada(p); case 20: return g.ODR; case 32: return g.AFR[0]; case 36: return g.AFR[1]; default: return 0; }
    }
    if (top === 0xE000) { const N = this.nvic; if (a === 0xE000E010) return this.sys.ctrl; if (a === 0xE000E014) return this.sys.load; if (a === 0xE000E100) return N.en; if (a >= 0xE000E400 && a < 0xE000E420) return N.ipr[(a - 0xE000E400) >> 2]; if (a === 0xE000ED20) return N.shpr3; return 0; }
    if (n !== 4 && (a & ~0x3ff) !== 0x40013000) this.warn('registrador lido com largura errada em 0x' + a.toString(16));
    switch (a & ~0x3ff) {
      case 0x40021000: { const c = this.rcc; switch (off) { case 0: return c.CR; case 0x34: return c.IOPENR; case 0x3C: return c.APBENR1; case 0x40: return c.APBENR2; case 0x60: return this.csr; default: return 0; } }
      case 0x40022000: { const f = this.fl; return off === 0 ? f.ACR : off === 0x10 ? f.SR | (this.cyc < f.busy ? 1 << 16 : 0) : off === 0x14 ? f.CR : 0; }
      case 0x40015800: return 0;
      case 0x40003000: return off === 0xC ? (this.cyc < this.wdg.busy ? 3 : 0) : off === 4 ? this.wdg.PR : off === 8 ? this.wdg.RLR : 0;
      case 0x40012400: { const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return 0; this.adcAnda();
        switch (off) { case 0: return d.ISR; case 8: return d.CR; case 12: return d.CFGR1; case 0x10: return d.CFGR2; case 0x14: return d.SMPR; case 0x28: return d.CHSELR; case 0x40: d.ISR &= ~4; if (d.seq.length && d.t === INF) this.converte(); return d.DR; case 0x308: return d.CCR; default: return 0; } }
      case 0x40013000: { const s = this.spi; if (!this.clocked('SPI1', this.rcc.APBENR2 & 1 << 12)) return 0;
        if (off === 0) return s.CR1; if (off === 4) return s.CR2; if (off === 8) return 2 | (s.rx.length && this.cyc >= s.t ? 1 : 0) | (this.cyc < s.t ? 128 : 0); if (off === 12) { if (n !== 1) this.warn('SPI lida com largura errada'); return s.rx.length ? s.rx.shift() : 0; } return 0; }
      case 0x40013800: { if (!this.clocked('USART1', this.rcc.APBENR2 & 1 << 14)) return 0; const u = this.u;
        switch (off) { case 0: return u.CR1; case 4: return u.CR2; case 8: return u.CR3; case 12: return u.BRR; case 20: return u.RTOR; case 28: return u.ISR; case 36: u.ISR &= ~32; this.chk = true; return u.RDR; default: return 0; } }
    }
    return top === 0x4000 || top === 0x4001 || top === 0x4002 ? 0 : undefined;
  }
  pw(a, n, v) {
    const off = a & 0x3ff, top = a >>> 16;
    if (top === 0x0800 && a < 0x08010000) { this.grava(a - 0x08000000, n, v); return; }
    if (top === 0x5000) {
      const p = a >> 10 & 63; if (p > 1 || !this.clocked('GPIO', this.rcc.IOPENR >> p & 1)) return; const g = this.gpio[p];
      if (off === 24) { const o = (g.ODR & ~(v >>> 16) | v & 0xffff) & 0xffff; if (o === g.ODR) return; g.ODR = o; }
      else switch (off) { case 0: g.MODER = v; break; case 4: g.OTYPER = v & 0xffff; break; case 12: g.PUPDR = v; break; case 20: g.ODR = v & 0xffff; break; case 32: g.AFR[0] = v; break; case 36: g.AFR[1] = v; break; }
      this.pinos(); return;
    }
    if (top === 0xE000) {
      const N = this.nvic, s = this.sys; this.chk = true; this.nextEv = 0;
      if (a === 0xE000E010) { s.ctrl = v; s.t = v & 1 ? this.cyc + s.load + 1 : INF; } else if (a === 0xE000E014) s.load = v & 0xffffff;
      else if (a === 0xE000E100) N.en |= v; else if (a === 0xE000E180) N.en &= ~v; else if (a >= 0xE000E400 && a < 0xE000E420) N.ipr[(a - 0xE000E400) >> 2] = v; else if (a === 0xE000ED20) N.shpr3 = v;
      else if (a === 0xE000ED0C && (v >>> 16) === 0x05FA && v & 4) this.reset(1 << 28, 'Reset pedido pelo próprio firmware'); return;
    }
    if (n !== 4 && (a & ~0x3ff) !== 0x40013000) this.warn('registrador escrito com largura errada em 0x' + a.toString(16));
    this.nextEv = 0;
    switch (a & ~0x3ff) {
      case 0x40021000: { const c = this.rcc; if (off === 0) c.CR = v; else if (off === 0x34) c.IOPENR = v; else if (off === 0x3C) c.APBENR1 = v; else if (off === 0x40) c.APBENR2 = v; else if (off === 0x60 && v & 1 << 23) this.csr = 0; return; }
      case 0x40022000: this.flashReg(off, v); return;
      case 0x40015800: return;
      case 0x40003000: { const w = this.wdg;
        if (off === 0) { if (v === 0xCCCC) w.on = true; if (v === 0x5555) w.unlocked = true; if (v === 0xAAAA) { w.unlocked = false; if (this.fed) this.maxVolta = Math.max(this.maxVolta, this.cyc - this.fed); this.fed = this.cyc; if (w.on) w.t = this.cyc + (w.RLR + 1) * (4 << w.PR) * HZ / 32000; } }
        else if (w.unlocked) { if (off === 4) w.PR = v & 7; if (off === 8) w.RLR = v & 0xfff; w.busy = this.cyc + 160 * US; } return; }
      case 0x40012400: { const d = this.adc; if (!this.clocked('ADC', this.rcc.APBENR2 & 1 << 20)) return; this.adcAnda();
        switch (off) { case 0: d.ISR &= ~v; break; case 12: d.CFGR1 = v; break; case 0x10: d.CFGR2 = v; break; case 0x14: d.SMPR = v; break; case 0x308: d.CCR = v; break; case 0x28: d.CHSELR = v; d.what = 1; d.t = this.cyc + 16; break;
          case 8: if (v & 1 << 31) { if (!(v & 1 << 28)) this.warn('ADC calibrado sem regulador'); d.CR = v; d.what = 2; d.t = this.cyc + 164 * 2; }
            else if (v & 4) { if (!(d.ISR & 1)) this.warn('ADC iniciado antes de ficar pronto'); d.CR = v; d.seq = []; for (let k = 0; k < 19; k++) if (d.CHSELR >> k & 1) d.seq.push(k); this.converte(); }
            else { if (v & 1 && !(d.CR & 1)) { d.what = 4; d.t = this.cyc + 64; } d.CR = v; } } return; }
      case 0x40013000: { const s = this.spi; if (!this.clocked('SPI1', this.rcc.APBENR2 & 1 << 12)) return; if (off === 0) s.CR1 = v; else if (off === 4) s.CR2 = v; else if (off === 12) this.spiEnvia(n, v & 255); return; }
      case 0x40013800: if (this.clocked('USART1', this.rcc.APBENR2 & 1 << 14)) this.uWrite(off, v); return;
    }
    return top === 0x4000 || top === 0x4001 || top === 0x4002 ? undefined : false;
  }

  /* ---------- SPI ---------- */
  spiEnvia(n, b) {
    const s = this.spi; if (n !== 1) this.warn('SPI escrita com largura errada'); if ((s.CR1 & 0x347) !== 0x345) this.warn('SPI fora do modo 1 mestre'); if ((s.CR2 >> 8 & 15) !== 7 || !(s.CR2 & 0x1000)) this.warn('SPI fora de 8 bits');
    if (!this.af(0, 5, 0) || !this.af(0, 6, 0) || !this.af(0, 7, 0)) this.warn('pinos da SPI sem a função certa');
    const bit = 2 << (s.CR1 >> 3 & 7); if (bit < 2) this.warn('SPI acima de 10 MHz'); if (this.cyc < s.t) this.warn('SPI escrita com transferência em curso');
    s.t = Math.max(this.cyc, s.t) + 8 * bit; let o = this.ads.byte(b, this.cyc); if (this.world.ruidoSpi && this.rnd() < this.world.ruidoSpi) o ^= 1 << (this.rnd() * 8 | 0); s.rx.push(o);
  }

  /* ---------- flash ---------- */
  flashReg(off, v) {
    const f = this.fl;
    if (off === 0) { if (v & 1 << 11 && f.ACR & 1 << 9) this.warn('cache da flash limpo sem desligar'); if (!(v & 1 << 18)) this.warn('o firmware desligou o depurador (DBG_SWEN)'); f.ACR = v; }
    else if (off === 8) { if (v === 0x45670123) f.key = 1; else if (f.key === 1 && (v >>> 0) === 0xCDEF89AB) f.CR &= 0x7fffffff; else this.warn('chave da flash errada'); }
    else if (off === 0x10) f.SR &= ~v;
    else if (off === 0x14) {
      if (f.CR >>> 31) { this.warn('flash alterada com a trava ligada'); return; }
      f.CR = v & ~(1 << 16); if (v & 1 << 16 && v & 2) { const p = v >> 3 & 31; if (p < 30) this.warn('página ' + p + ' apagada: é do programa'); this.flash.fill(255, p * 2048, p * 2048 + 2048); this.para(22 * MS); this.log('estado', 'Flash: página ' + p + ' apagada'); if (this.world.cortaNaGravacao) { this.world.cortaNaGravacao = false; this.energia(false); this.v33 = 0; this.v = 0; this.log('reset', 'Faltou energia durante a gravação'); this.csr = 0; this.apaga(); this.didReset = true; this.hard = false; } }
    }
  }
  /* a flash ocupada segura o núcleo; os tiques perdidos não voltam */
  para(t) { this.cyc += t; const s = this.sys; if (s.t < this.cyc) { s.pend = true; s.t = this.cyc + s.load + 1; } }
  grava(o, n, v) {
    const f = this.fl; if (n !== 4 || !(f.CR & 1) || f.CR >>> 31) { this.warn('escrita na flash sem PG'); return; }
    if (!f.w) { f.w = [o, v]; if (o & 7) this.warn('flash gravada fora de 8 bytes'); return; }
    if (o !== f.w[0] + 4) this.warn('metades da palavra fora de ordem'); if (this.f32[f.w[0] >> 2] !== 0xffffffff || this.f32[o >> 2] !== 0xffffffff) { f.SR |= 8; f.w = null; return; }
    this.f32[f.w[0] >> 2] = f.w[1]; this.f32[o >> 2] = v; f.w = null; this.para(85 * US);
  }

  /* ---------- ADC interno ---------- */
  converte() { const d = this.adc, s = [1.5, 3.5, 7.5, 12.5, 19.5, 39.5, 79.5, 160.5][d.SMPR & 7]; d.what = 3; d.t = this.cyc + (s + 12.5) * [1, 2, 4, 1][d.CFGR2 >>> 30]; }
  adcAnda() {
    const d = this.adc; if (this.cyc < d.t) return; d.t = INF;
    if (d.what === 1) d.ISR |= 1 << 13; else if (d.what === 2) d.CR &= 0x7fffffff; else if (d.what === 4) d.ISR |= 1;
    else { const ch = d.seq.shift(); let v = 0; if (ch === 13) { if (!(d.CCR & 1 << 22)) this.warn('referência interna desligada'); v = VREF_CAL * 3 / 4095; } else if (ch === 0) { if ((this.gpio[0].MODER & 3) !== 3) this.warn('PA0 fora do modo analógico'); v = this.v / 11; }
      d.DR = Math.max(0, Math.min(4095, Math.round(v / this.v33 * 4095 + this.gauss()))); d.ISR |= 4; if (!d.seq.length) { d.CR &= ~4; d.ISR |= 8; } else if (!(d.CFGR1 & 1 << 14)) this.warn('ADC sem WAIT perde amostras'); }
  }

  /* ---------- serial ---------- */
  uWrite(off, v) {
    const u = this.u; this.chk = true;
    if (off === 0) { u.CR1 = v; if (!(v & 1)) { u.ISR = 0xC0; u.rto = INF; } } else if (off === 4) u.CR2 = v; else if (off === 8) u.CR3 = v; else if (off === 12) u.BRR = v; else if (off === 20) u.RTOR = v;
    else if (off === 32) u.ISR &= ~(v & 0x84f); else if (off === 40) { u.ISR &= ~0xC0; if (u.shift < 0) this.uStart(v & 255); else u.hold = v & 255; }
  }
  uStart(b) {
    const u = this.u, guard = u.CR3 & 1 << 14 && !u.de ? (u.CR1 >> 21 & 31) / 16 : 0; if (!this.af(1, 6, 0) || !this.af(1, 3, 4)) this.warn('pinos da serial sem a função certa');
    u.shift = b; u.hold = -1; u.ISR |= 0x80; u.ISR &= ~0x40; u.t = this.cyc + (11 + guard) * u.BRR; u.de = true; u.deT = INF; this.rede.byte(this, b, this.cyc + guard * u.BRR, u.BRR * 11);
  }
  uDone() { const u = this.u; u.shift = -1; if (u.hold >= 0) this.uStart(u.hold); else { u.ISR |= 0x40; u.t = INF; u.deT = this.cyc + (u.CR1 >> 16 & 31) / 16 * u.BRR; } this.chk = true; }
  /* byte que chega pelo RS-485; ok falso quando a velocidade não bate ou houve colisão */
  recebe(b, ok) {
    const u = this.u; if (!this.powered || (u.CR1 & 5) !== 5 || u.de || !this.af(1, 7, 0)) return; this.chk = true; this.nextEv = 0;
    if (!ok) { u.ISR |= 2; b ^= 0xa5; } if (u.ISR & 32) u.ISR |= 8; else { u.RDR = b; u.ISR |= 32; } if (u.CR2 & 1 << 23) u.rto = this.cyc + (u.RTOR & 0xffffff) * u.BRR;
  }

  /* ---------- tempo ---------- */
  events() {
    for (let guard = 0; guard < 60; guard++) {
      const c = this.cyc; let did = false;
      if (this.powered) {
        const s = this.sys, u = this.u, w = this.wdg;
        if (s.t <= c) { s.t += s.load + 1; if (s.ctrl & 2) { s.pend = true; this.chk = true; } did = true; }
        if (u.t <= c) { this.uDone(); did = true; } if (u.deT <= c) { u.deT = INF; u.de = false; did = true; } if (u.rto <= c) { u.rto = INF; u.ISR |= 0x800; did = this.chk = true; }
        if (w.t <= c) { this.csr |= 1 << 29; this.reset(1 << 29, 'Reset pelo watchdog'); this.didReset = false; did = true; }
      }
      if (this.placaT <= c) { this.placaT += MS / 2; this.fonte(); did = true; } if (!did) break;
    }
    this.nextEv = this.powered ? Math.min(this.sys.t, this.u.t, this.u.deT, this.u.rto, this.wdg.t, this.placaT) : this.placaT;
  }
  /* alimentação, a cada 0,5 ms */
  fonte() {
    const w = this.world, d = w.defeito, alvo = w.liga ? Math.max(0, w.vin - 0.75) : 0; this.v += (alvo - this.v) * (alvo > this.v ? 0.6 : 0.25);
    if (!this.powered) { this.v33 *= 0.8; if (this.v > 3.8) { if (this.buck === INF) this.buck = this.cyc + 4 * MS; if (this.cyc >= this.buck) { this.buck = INF; this.v33 = this.pecas.vdda; this.csr = 0; for (let k = 0; k < this.m32.length; k++) this.m32[k] = this.rnd() * 4294967296; this.reset(1 << 27, 'Placa energizada: o microcontrolador parte'); this.didReset = false; } } else this.buck = INF; }
    else { this.v33 = Math.min(this.pecas.vdda, this.v); if (this.v33 < 2) { this.log('reset', 'Faltou energia: a placa apagou'); this.apaga(); } }
    /* saída isolada: sobe em cerca de 5 ms e descarrega os 32 uF em dezenas de ms */
    const iso = this.powered && this.isoLiga && this.v33 > 2.9 && d !== 'iso_curto' ? (d === 'iso_alta' ? 3.8 : d === 'iso_baixa' ? 2.9 : 3.3) : 0, antes = this.viso;
    this.viso = d === 'iso_curto' ? 0 : this.viso + (iso - this.viso) * (iso > this.viso ? 0.3 : 0.03); if (Math.abs(this.viso - iso) < 1e-4) this.viso = iso;
    if (this.ads.vivo && this.viso < 1.65) this.ads.apaga(); else if (!this.ads.vivo && this.viso > 2) { const cs = this.out(0, 4) === 0 ? 0 : 1; this.ads.nasce(this.cyc); this.ads.cs = cs; } if (this.viso !== antes) this.ads.liga(this.cyc);
  }
  energia(on) { this.world.liga = on; this.log('reset', on ? 'Alimentação ligada' : 'Alimentação desligada'); }
  trava() { this.travado = true; this.log('falha', 'Programa travado de propósito'); }
}
