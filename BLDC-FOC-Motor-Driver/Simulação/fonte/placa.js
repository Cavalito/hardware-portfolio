/* Periféricos do STM32G431, placa e motor de um módulo de acionamento.
 * Correntes de fase: positivas saindo da placa. */
'use strict';
const HZ = 170e6, MS = 170000, US = 170, PI2 = 2 * Math.PI;
const FALHAS = [['nFAULT', 'o driver de gate avisou falha'], ['SOBRECORRENTE', 'corrente de fase acima do limite'], ['TENSÃO BAIXA', 'barramento abaixo de 9 V'], ['TENSÃO ALTA', 'barramento acima do limite'], ['ENCODER', 'leitura inválida ou ímã ausente'], ['SEM COMANDO', 'mestre calado por 0,2 s'], ['TEMPERATURA', 'placa acima de 100 °C ou sensor solto'], ['CONFIG. DO DRIVER', 'registradores não conferem'], ['TRAVADO', 'motor parado com corrente no limite'], ['MEDIDA', 'soma das três correntes diferente de zero'], ['SEGUIDOR', 'o módulo seguido parou de falar'], ['ALINHAMENTO', 'encoder não acompanhou o campo'], ['CRISTAL', 'cristal não partiu']];
const ESTADOS = ['partida', 'pronto', 'alinhando', 'girando', 'falha'];
const MOTOR = { R: 0.2, L: 0.25e-3, fluxo: 0.0076, polos: 4, J: 6e-5, atrito: 0.004, visc: 1.2e-5 };
const RDS = 0.0068, SHUNT = 0.005, CBUS = 300e-6, DIODO = 0.8, MORTO = 300e-9;

/* Página de configuração igual à que o firmware grava */
function paginaConfig(no, dir, valida, offset) {
  const w = new Uint32Array(4), f = new Float32Array(1); w[0] = 0x464F4331; w[1] = no | (dir < 0 ? 256 : 0) | (valida ? 65536 : 0); f[0] = offset; w[2] = new Uint32Array(f.buffer)[0];
  w[3] = ~(w[0] + (w[1] ^ 0x5A5A5A5A) + w[2]); return new Uint8Array(w.buffer);
}

/* Gravação circular, uma amostra a cada 0,2 ms */
const CURVAS = ['a', 'b', 'c', 'iq', 'id', 'rpm', 'v', 'fr', 'pos'];
class Historico {
  constructor() { this.N = 65536; this.n = 0; this.t = new Float64Array(this.N); for (const c of CURVAS) this[c] = new Float32Array(this.N); }
  grava(t, x) { const k = this.n++ & this.N - 1; this.t[k] = t; for (let j = 0; j < 9; j++) this[CURVAS[j]][k] = x[j]; }
}

/* Registradores que não começam em zero (RM0440) */
const VALOR_INICIAL = [[0x40022000, 0x40601], [0x40021000, 0x500], [0x40021008, 5], [0x4002100C, 0x1000], [0x40007000, 0x200], [0x40007008, 0x8000], [0x40007080, 0x100], [0x40013004, 0x700], [0x40003C04, 0x700], [0x40012C2C, 0xFFFF], [0x40012C60, 1]];

class Modulo extends Nucleo {
  constructor(firmware, no, rede, nome) {
    super(firmware); this.rede = rede; this.nome = nome; this.no = no;
    this.flash.set(paginaConfig(no, 1, false, 0), 0x1F800);
    this.apb = new Int32Array(0x24000 >> 2); this.gpio = new Int32Array(0x1800 >> 2); this.anal = new Int32Array(0x1400 >> 2); this.ppb = new Map();
    this.rnd = 12345 + no * 777; this.onLog = () => {}; this.onSerial = () => {}; this.hist = new Historico(); this.ligado = true;
    /* o mundo em volta da placa */
    this.w = { fonte: 24, rf: 0.08, absorve: false, resistor: true, cristal: true, cabo: true, encoder: true, ima: true, nfault: false, curto: false, temp: 32, carga: 0, tipo: 'atrito', inercia: 0, travado: false, montagem: 1.1 + no * 0.73, sentido: no === 2 ? -1 : 1, erroMed: 0, vdda: 3.3, vref: 1.212, divisor: 1 };
    this.calVref = 1655; /* 1,212 V lidos com 3,0 V, como faz a fábrica */
    this.i = [0, 0, 0]; this.vbus = 24; this.w_ = 0; this.th = 0.4 * no; this.torque = 0; this.iFonte = 0; this.iFreio = 0; this.freioHw = false; this.vmax = 0; this.imax = 0; this.eFreio = 0;
    this.drv = { on: false, t: 0, reg: [], falha: 0, vds: 0, dormia: true }; this.drvReset(); this.fault = false; this.pend = []; this.tFis = 0;
    this.gpioAnt = 0; this.leds = 0; this.reset('energizado');
  }
  log(c, t) { this.onLog(this.cyc / MS, c, t); }
  drvReset() { this.drv.reg = [0, 0, 0, 0x3FF, 0x7FF, 0x159, 0x283, 0]; this.drv.falha = 0; this.drv.vds = 0; }
  reset(motivo, watchdog) {
    this.apb.fill(0); this.gpio.fill(0); this.anal.fill(0); this.ppb.clear(); this.nucleoReset(); this.gpio[0] = 0xABFFFFFF | 0; this.gpio[0x100] = 0xFFFFFEBF | 0; this.gpio[0x200] = -1;
    for (const [e, v] of VALOR_INICIAL) this.apb[e - 0x40000000 >> 2] = v; this.anal[2] = this.anal[0x42] = 0x20000000; this.anal[3] = this.anal[0x43] = 0x80000000 | 0;
    this.dc = { lido: false, velho: null }; this.parado = null; this.sys = { t: INF, load: 0, ctrl: 0 }; this.irqSys = false; this.wdg = { on: false, rlr: 4095, pr: 0, t: INF }; this.csr = watchdog ? 1 << 29 : 0; this.dwt0 = this.cyc;
    this.tim = { t0: INF, on: false, sr: 0, bdtr: 0, dier: 0, ccr: [0, 0, 0], sh: [0, 0, 0], arr: 2833, moe: false, tr: INF, up: INF, congelado: false };
    this.adc = { jeosT: INF, jeos: false, ie: false, jdr: [0, 0, 0, 0, 0], start: false, dr: 0, regT: INF };
    this.sp1 = { t: INF, tx: 0, rx: false, dr: 0, ult: 0, cs: true }; this.sp3 = { t: INF, tx: 0, rx: false, dr: 0, ult: 0, cs: true }; this.enc = { lat: 0, cmd: 0, resp: 0, ef: 0, errfl: 0 };
    this.u = { cr1: 0, tx: false, txT: INF, rx: [], rxT: INF, dr: 0, rxne: false }; this.fcr = { tranca: true, k: 0 };
    this.fd = { CCCR: 1, NBTP: 0x06000A03, RXGFC: 0, pend: [], put: 0, f: [{ put: 0, get: 0, n: 0 }, { put: 0, get: 0, n: 0 }], tec: 0, rec: 0, bo: false, joinT: INF, ram: new Uint32Array(212) };
    this.resetEm = null; if (this.partidas) this.log('aviso', 'reiniciou: ' + motivo); this.partidas = (this.partidas || 0) + 1; this.drvLiga(false); this.agenda();
  }
  aperta() { this.reset('botão RESET'); }
  energia(on) { this.ligado = on; }
  /* chamado pela rede a cada passo */
  acompanha() { this.fisica(this.cyc); if (this.apagado && this.vbus > 4.5) { this.apagado = false; this.reset('energizado'); } }
  /* ---- pinos ---- */
  saida(p, k) { const b = p << 8; return (this.gpio[b] >>> 2 * k & 3) === 1 && !!(this.gpio[b + 5] >>> k & 1); }
  drvLiga(on) { const d = this.drv; if (on === d.on) return; d.on = on; if (on) { this.drvReset(); d.t = this.cyc; } }
  drvPronto() { return this.drv.on && this.vbus > 5.8 && this.cyc - this.drv.t > 0.9 * MS; }
  nfault() { return !this.w.nfault && this.drvPronto() && !this.drv.falha; } /* true = alto = sem falha */
  gpioMudou(p) {
    if (p === 0) {
      const cs1 = (this.gpio[0] >>> 8 & 3) !== 1 || !!(this.gpio[5] >>> 4 & 1), cs3 = (this.gpio[0] >>> 30 & 3) !== 1 || !!(this.gpio[5] >>> 15 & 1);
      if (cs1 !== this.sp1.cs) { this.sp1.cs = cs1; if (cs1) this.encQuadro(); } if (cs3 !== this.sp3.cs) { this.sp3.cs = cs3; if (cs3) this.drvQuadro(); }
    } else if (p === 1) { this.drvLiga(this.saida(1, 2)); }
    else if (p === 2) { this.leds = ((this.gpio[0x200] >>> 28 & 3) === 1 && !(this.gpio[0x205] >>> 14 & 1) ? 1 : 0) | ((this.gpio[0x200] >>> 30 & 3) === 1 && !(this.gpio[0x205] >>> 15 & 1) ? 2 : 0); }
  }
  /* ---- encoder AS5047P ---- */
  acaso() { this.rnd = Math.imul(this.rnd, 1103515245) + 12345 | 0; return (this.rnd >>> 8 & 0xFFFF) / 65536 - 0.5; }
  par(x) { let y = x & 0x7FFF; y ^= y >> 8; y ^= y >> 4; y ^= y >> 2; y ^= y >> 1; return x & 0x7FFF | (y & 1) << 15; }
  encQuadro() { /* subida do CS: executa o comando e guarda a resposta */
    const c = this.sp1.ult, e = this.enc, a = c & 0x3FFF; if (!this.w.encoder) return;
    const ok = this.par(c) === c; if (!ok) { e.errfl |= 4; e.resp = this.par(0x4000); return; }
    let d = 0; this.fisica(this.cyc);
    if (a === 0x3FFF || a === 0x3FFE) { let g = this.w.sentido * (this.th + 0.0035 * Math.sin(this.th)) + this.w.montagem; g -= Math.floor(g / PI2) * PI2; d = (this.w.ima ? Math.floor(g / PI2 * 16384 + this.acaso() * 2) : Math.floor((this.acaso() + 0.5) * 16384)) & 0x3FFF; }
    else if (a === 0x3FFC) d = this.w.ima ? 0x180 : 0x9FF; else if (a === 1) { d = e.errfl; e.errfl = 0; }
    e.resp = this.par(d | (e.errfl ? 0x4000 : 0));
  }
  drvQuadro() { /* quadro do DRV8323: escreve na subida do CS */
    const c = this.sp3.ult; if (!this.drv.on || c >> 15) return; const a = c >> 11 & 15; if (a < 2 || a > 6) return; const v = c & 0x7FF;
    if (a === 2 && v & 1) { this.drv.falha = 0; this.drv.vds = 0; } this.drv.reg[a] = a === 2 ? v & ~1 : v;
  }
  drvLe(c) { const a = c >> 11 & 15, d = this.drv; if (!d.on || !(c >> 15)) return 0; if (a === 0) return d.falha ? 0x600 : 0; if (a === 1) return d.vds; return d.reg[a & 7]; }
  /* ---- física ---- */
  break_(q) { const t = this.tim; if (!(t.bdtr >> 12 & 1)) return; if (!(t.sr & 128)) this.breakT = this.cyc; t.sr |= 128; if (t.moe) { t.moe = false; t.bdtr &= ~(1 << 15); if (q) this.log('falha', q); } this.olha = true; }
  /* Avança motor e barramento até c; a tensão é a média de cada passo, no máximo 1/4 do período de PWM */
  fisica(c) { let n = 0; while (this.tFis < c - 1) { const dt = Math.min(1417, c - this.tFis); this.passoFis(dt / HZ); this.tFis += dt; if (++n > 4e6) break; } }
  passoFis(h) {
    const w = this.w, M = MOTOR, i = this.i, pol = M.polos, we = this.w_ * pol, te = this.th * pol, T = this.tim, d = this.drv, ponte = T.moe && !T.congelado && d.on && !d.falha && this.vbus > 5.8, V = this.vbus;
    const sn = Math.sin(te), cs = Math.cos(te), e = [-we * M.fluxo * sn, -we * M.fluxo * (-0.5 * sn - 0.8660254 * cs), -we * M.fluxo * (-0.5 * sn + 0.8660254 * cs)];
    let ib = 0;
    if (ponte) {
      const v = [0, 0, 0]; let vn = 0;
      for (let k = 0; k < 3; k++) { const D = T.sh[k] / T.arr, s = i[k] > 0.1 ? 1 : i[k] < -0.1 ? -1 : i[k] * 10; let y = D * V - i[k] * (RDS + (1 - D) * SHUNT); if (D > 0) y -= s * (V + 2 * DIODO) * MORTO * 30000; v[k] = y; vn += (y - e[k]) / 3; }
      if (w.curto) { /* fases A e B unidas por 50 mΩ, fora do motor */ const x = (v[0] - v[1] - 0.05 * this.iCurto) / 4e-6; this.iCurto += x * h; } else this.iCurto = 0;
      for (let k = 0; k < 3; k++) i[k] += (v[k] - vn - e[k] - M.R * i[k]) / M.L * h;
      const q = [i[0] + this.iCurto, i[1] - this.iCurto, i[2]]; this.iFase = q; for (let k = 0; k < 3; k++) ib += T.sh[k] / T.arr * q[k];
      const lim = ((this.anal[0x1008 >> 2] & 4095) / 4096 - 0.5) * w.vdda / 0.05 + 0.4; /* comparadores: DAC3, com VDDA como referência */
      for (let k = 0; k < 3; k++) { const y = Math.abs(q[k]); if (y > this.imax) this.imax = y; if (q[k] > lim && T.sh[k] < T.arr) { this.break_('comparador: fase ' + 'ABC'[k] + ' passou de ' + Math.round(lim) + ' A, ponte desligada'); } if (y * RDS > [0.06, 0.13, 0.2, 0.26, 0.31, 0.45, 0.53, 0.6, 0.68, 0.75, 0.94, 1.13, 1.3, 1.5, 1.7, 1.88][d.reg[5] & 15] && (d.reg[5] >> 6 & 3) === 0) { d.falha = 1; d.vds |= 1 << 5 - 2 * k; this.log('falha', 'DRV8323: tensão alta no MOSFET da fase ' + 'ABC'[k]); this.break_('nFAULT baixo: ponte desligada pelo TIM1'); } }
    } else { /* só os diodos dos MOSFETs */
      if (this.iCurto) this.iCurto = 0;
      const con = []; for (let k = 0; k < 3; k++) if (Math.abs(i[k]) > 1e-3) con.push(k); else i[k] = 0;
      if (con.length < 2) { i.fill(0); let a = 0, b = 0; for (let k = 1; k < 3; k++) { if (e[k] > e[a]) a = k; if (e[k] < e[b]) b = k; } if (e[a] - e[b] > V + 2 * DIODO) { i[a] = -2e-3; i[b] = 2e-3; } }
      else {
        const s = i.map((x) => Math.sign(x)), v = s.map((x) => x > 0 ? -DIODO : x < 0 ? V + DIODO : 0); let vn = 0; for (const k of con) vn += (v[k] - e[k]) / con.length; for (const k of con) { i[k] += (v[k] - vn - e[k] - M.R * i[k]) / M.L * h; if (Math.sign(i[k]) !== s[k]) i[k] = 0; }
        if (con.length === 2) { const k = 3 - con[0] - con[1], vt = vn + e[k]; if (vt > V + DIODO) i[k] = -2e-3; else if (vt < -DIODO) i[k] = 2e-3; } const so = i[0] + i[1] + i[2]; const q = con.filter((k) => i[k]); if (q.length) for (const k of q) i[k] -= so / q.length;
      }
      this.iFase = [i[0], i[1], i[2]]; for (let k = 0; k < 3; k++) if (i[k] < 0) ib += i[k];
    }
    /* freio: comparador da placa ou pino do microcontrolador */
    if (V > 31.7) this.freioHw = true; else if (V < 30.7) this.freioHw = false;
    this.freio = (this.freioHw || this.saida(1, 9)) && V > 4; this.iFreio = this.freio && w.resistor ? V / 10 : 0; this.eFreio += this.iFreio * V * h;
    const vf = this.ligado ? w.fonte : 0; let is = vf > 0.5 ? (vf - V) / w.rf : 0; if (is < 0 && !w.absorve) is = 0; if (is > 60) is = 60; this.iFonte += (is - this.iFonte) * Math.min(1, h * 5e4);
    const tvs = V > 36.7 ? (V - 36.7) / 0.35 : 0; let nv = V + (is - ib - this.iFreio - tvs - (V > 2 ? 0.03 : 0)) / CBUS * h; if (is && !w.absorve && V < vf && nv > vf) nv = vf; if (is && Math.abs(vf - V) < 3 && h / (CBUS * w.rf) > 0.5) { const eq = vf - (ib + this.iFreio + 0.03) * w.rf; nv = w.absorve || eq < vf ? V + (eq - V) * (1 - Math.exp(-h / (CBUS * w.rf))) : Math.max(nv, V); }
    this.vbus = Math.max(0, nv); if (this.vbus > this.vmax) this.vmax = this.vbus;
    /* mecânica */
    const J = M.J + w.inercia, iq = 2 / 3 * (-i[0] * sn + i[1] * (0.5 * sn + 0.8660254 * cs) + i[2] * (0.5 * sn - 0.8660254 * cs)); this.iq = iq; this.id = 2 / 3 * (i[0] * cs + i[1] * (-0.5 * cs + 0.8660254 * sn) + i[2] * (-0.5 * cs - 0.8660254 * sn));
    const tm = 1.5 * pol * M.fluxo * iq; this.torque = tm; const at = M.atrito + (w.tipo === 'atrito' ? Math.abs(w.carga) : 0), ext = w.tipo === 'empurra' ? w.carga : 0;
    if (w.travado) { this.w_ = 0; } else { let f = tm + ext - M.visc * this.w_; if (Math.abs(this.w_) < 0.05 && Math.abs(f) < at) this.w_ = 0; else { const s = this.w_ > 0.05 ? 1 : this.w_ < -0.05 ? -1 : Math.sign(f), a = (f - s * at) / J * h; const nw = this.w_ + a; this.w_ = this.w_ * nw < 0 && Math.abs(f) < at ? 0 : nw; } this.th += this.w_ * h; }
  }
  /* ---- eventos no tempo ---- */
  agenda() { const n = Math.min(this.tim.tr, this.tim.up, this.adc.jeosT, this.sys.t, this.wdg.t, this.u.txT, this.u.rxT, this.fd.joinT, this.resetEm ? 0 : INF); this.next = n; }
  eventos() {
    for (let g = 0; g < 1000; g++) {
      if (this.resetEm) { const [m, w] = this.resetEm; this.reset(m, w); return; }
      const T = this.tim, c = this.cyc;
      if (T.up <= c && T.up <= T.tr && T.up <= this.adc.jeosT) { this.fisica(T.up); for (let k = 0; k < 3; k++) T.sh[k] = T.ccr[k]; T.up += 2 * T.arr; if (!this.nfault() && (this.gpio[0x100] >>> 24 & 3) === 2) this.break_(this.w.nfault ? 'nFAULT baixo: ponte desligada pelo TIM1' : null); if (this.vbus < 3.6) { this.pr_queda(); return; } }
      else if (T.tr <= c && T.tr <= this.adc.jeosT) { this.fisica(T.tr); this.amostra(); T.tr += 2 * T.arr; if (this.adc.start) this.adc.jeosT = Math.min(this.adc.jeosT, T.tr - 2 * T.arr + 448); }
      else if (this.adc.jeosT <= c) { this.adc.jeosT = INF; this.adc.jeos = true; this.olha = true; }
      else if (this.sys.t <= c) { this.sys.t += this.sys.load + 1; this.irqSys = true; this.olha = true; }
      else if (this.u.txT <= c) { this.u.tx = false; this.u.txT = INF; this.olha = true; }
      else if (this.u.rxT <= c) { this.u.dr = this.u.rx.shift(); this.u.rxne = true; this.u.rxT = this.u.rx.length ? c + 87 * US : INF; this.olha = true; }
      else if (this.fd.joinT <= c) { this.fd.joinT = INF; if (this.fd.bo) { this.fd.bo = false; this.fd.tec = this.fd.rec = 0; this.log('ok', 'CAN de volta'); } }
      else if (this.wdg.t <= c) { this.log('falha', 'watchdog: o programa parou, reinício'); this.reset('watchdog', true); return; }
      else break;
    }
    this.agenda();
  }
  pr_queda() { this.apagado = true; this.reset('alimentação caiu'); this.dorme = true; this.tim.moe = false; this.sys.t = INF; this.next = INF; this.leds = 0; }
  amostra() { /* começo da conversão, no meio da condução dos MOSFETs inferiores */
    const T = this.tim, a = this.adc, cal = this.saida(2, 13), g = [5, 10, 20, 40][this.drv.reg[6] >> 6 & 3], q = this.iFase || [0, 0, 0], est = this.drvPronto(), off = [6, -9, 4];
    const ad = (v) => Math.max(0, Math.min(4095, Math.round(v / this.w.vdda * 4096 + this.acaso() * 3)));
    const so = (k) => { if (!est) return 0; const lig = T.moe ? T.sh[k] < T.arr - 60 : q[k] > 0; const i = cal || !lig ? 0 : q[k] + (k === 0 ? this.w.erroMed : 0); return ad(this.w.vdda / 2 + g * SHUNT * i) + off[k]; };
    a.jdr[1] = so(0); a.jdr[0] = so(1); a.jdr[2] = so(2); a.jdr[3] = ad(this.vbus * 6.8 / 106.8 * this.w.divisor); const Rn = 1e4 * Math.exp(3610 * (1 / (this.w.temp + 273.15) - 1 / 298.15)); a.jdr[4] = ad(this.w.vdda * Rn / (Rn + 1e4));
  }
  /* conversão regular do ADC1: só VREFINT, no canal 18 */
  regular() {
    const a = this.adc, A = this.anal, smp = A[0x18 >> 2] >> 24 & 7, cic = ([2.5, 6.5, 12.5, 24.5, 47.5, 92.5, 247.5, 640.5][smp] + 12.5) * 4;
    if ((A[0x30 >> 2] >> 6 & 31) !== 18) this.aviso('conversão regular em canal sem modelo'); if (!(A[0x308 >> 2] >> 22 & 1)) this.aviso('VREFINT lido sem VREFEN'); if (cic - 50 < 4 * US) this.aviso('VREFINT amostrado por menos de 4 µs');
    if (a.regT !== INF && a.regT > this.cyc) this.aviso('ADSTART com conversão em andamento'); if (this.cyc + cic > this.tim.tr) this.aviso('leitura de VREFINT cruza a das correntes');
    a.dr = Math.max(0, Math.min(4095, Math.round(this.w.vref / this.w.vdda * 4096 + this.acaso() * 3))); a.regT = this.cyc + cic;
  }
  /* ---- depurador: para e continua o núcleo ---- */
  para() {
    if (this.parado) return; this.fisica(this.cyc); const T = this.tim, z = (k) => this.ppb.get(k) | 0; this.parado = { c: this.cyc, up: T.up, tr: T.tr, sys: this.sys.t, wdg: this.wdg.t };
    if (z(0xE0042010) >> 11 & 1) { T.congelado = true; T.up = T.tr = INF; } if (z(0xE0042008) >> 12 & 1) this.wdg.t = INF; this.sys.t = INF; this.agenda();
  }
  segue() {
    const p = this.parado; if (!p) return; this.fisica(this.cyc); const T = this.tim, d = this.cyc - p.c; this.parado = null; if (T.congelado) { T.congelado = false; T.up = p.up + d; T.tr = p.tr + d; }
    if (this.wdg.t === INF) this.wdg.t = p.wdg + d; this.sys.t = p.sys + d; this.dwt0 += d; this.isr0 += d; this.olha = true; this.agenda();
  }
  run(ate) { while (this.parado && this.cyc < ate) { this.cyc = Math.max(this.cyc, Math.min(this.next, ate)); if (this.cyc >= this.next) this.eventos(); } if (!this.parado) super.run(ate); }
  /* ---- cache de dados e área de sistema ---- */
  lento(a, n) {
    if (a === 0x1FFF75AA) return this.calVref;
    if (a >= FLASH0 + 0x1F800 && a < FLASH0 + 0x20000 && this.apb[0x22000 >> 2] >> 10 & 1) {
      this.dc.lido = true; const v = this.dc.velho; if (v) { this.aviso('página da flash relida pelo cache velho'); let x = 0; for (let k = 0; k < n; k++) x |= v[a - FLASH0 - 0x1F800 + k] << 8 * k; return x; }
    }
    return super.lento(a, n);
  }
  gravaHist() { const q = this.iFase || [0, 0, 0]; this.hist.grava(this.cyc / MS, [q[0], q[1], q[2], this.iq || 0, this.id || 0, this.w_ * 60 / PI2, this.vbus, this.iFreio, this.th / PI2]); }
  atende() {
    if (this.primask) return; const at = this.pilhaIrq.length ? this.pilhaIrq[this.pilhaIrq.length - 1][1] : 256; let n = 0, p = at; const en = this.ppb.get(0xE000E100) | 0, en1 = this.ppb.get(0xE000E104) | 0, pr = (k) => this.ppb.get(0xE000E400 + k) | 0;
    const tenta = (k, q) => { if (q < p) { p = q; n = k; } };
    if (this.adc.jeos && this.adc.ie && en >> 18 & 1) tenta(34, pr(18)); if (this.tim.sr & 0x2080 && this.tim.dier & 128 && en >> 24 & 1) tenta(40, pr(24));
    if (this.irqSys && this.sys.ctrl & 2) tenta(15, this.ppb.get(0xE000ED23) | 0); if (en1 >> 7 & 1 && (this.u.rxne && this.u.cr1 & 32 || !this.u.tx && this.u.cr1 & 128)) tenta(55, pr(39));
    if (!n) return; if (n === 15) this.irqSys = false; this.entraIrq(n, p); if (n === 34) { this.isr0 = this.cyc; }
  }
  voltaIrq(x) { const n = this.pilhaIrq.length && this.pilhaIrq[this.pilhaIrq.length - 1][0]; if (n === 34) { const d = this.cyc - this.isr0; if (d > (this.isrMax || 0)) this.isrMax = d; this.isrN = (this.isrN || 0) + 1; this.isrSoma = (this.isrSoma || 0) + d; } super.voltaIrq(x); }
  /* ---- registradores ---- */
  pr(a, n) {
    const o = a & 0x3FF, b = a - o;
    if (a >= 0xE0000000) { if (a === 0xE0001004) return this.cyc - this.dwt0; if (a === 0xE000E010) return this.sys.ctrl; if (a === 0xE000ED0C) return 0xFA050000 | 0; return this.ppb.get(a) | 0; }
    if (a >= 0x48000000 && a < 0x48001800) { const p = (a - 0x48000000) >> 10, k = o >> 2; if (k === 4) { let v = this.gpio[p << 8 | 5]; if (p === 1) v = v & ~(1 << 12) | (this.nfault() ? 1 << 12 : 0); return v; } return this.gpio[(a - 0x48000000) >> 2]; }
    if (a >= 0x50000000 && a < 0x50001400) {
      if (o === 0 && b === 0x50000000 && a === 0x50000000) return 1 | (this.adc.jeos ? 64 : 0) | (this.adc.regT <= this.cyc ? 4 : 0); if (a === 0x50000040) { if (this.adc.regT !== INF && this.adc.regT > this.cyc) this.aviso('VREFINT lido antes do fim da conversão'); this.adc.regT = INF; return this.adc.dr; } if (a === 0x50000100) return 1; if (a === 0x50000008 || a === 0x50000108) return this.anal[a - 0x50000000 >> 2] & 0x7FFFFFFF & (this.adc.regT <= this.cyc || this.adc.regT === INF ? ~4 : -1);
      if (a >= 0x50000080 && a < 0x50000090) return this.adc.jdr[1 + (o - 128 >> 2)]; if (a === 0x50000180) return this.adc.jdr[0]; return this.anal[a - 0x50000000 >> 2];
    }
    const R = this.apb[a - 0x40000000 >> 2];
    switch (b) {
      case 0x40021000: if (o === 0) return R & ~(1 << 25 | 1 << 17 | 1 << 10) | (R >> 24 & 1) << 25 | (R >> 16 & 1 && this.w.cristal ? 1 << 17 : 0) | 1 << 10; if (o === 8) return R & ~12 | (R & 3) << 2; if (o === 0x94) return this.csr; return R;
      case 0x40022000: if (o === 0x10) return 0; return R;
      case 0x40003000: return 0;
      case 0x40012C00: { const T = this.tim; if (o === 0x10) { if (!this.nfault() && (this.gpio[0x100] >>> 24 & 3) === 2) this.break_(null); return T.sr; } if (o === 0x44) return T.bdtr | (T.moe ? 1 << 15 : 0); return R; }
      case 0x40013000: case 0x40003C00: { const s = b === 0x40013000 ? this.sp1 : this.sp3; if (s.t <= this.cyc) { s.t = INF; s.rx = true; } if (o === 8) return (s.rx ? 1 : 0) | 2 | (s.t !== INF ? 128 : 0); if (o === 12) { s.rx = false; return s.dr; } return R; }
      case 0x40004800: if (o === 0) return this.u.cr1; if (o === 0x1C) return (this.u.rxne ? 32 : 0) | (this.u.tx ? 0 : 128) | 64; if (o === 0x24) { this.u.rxne = false; return this.u.dr; } return R;
      case 0x40006400: return this.fdLe(o);
      case 0x4000A400: return o < 848 ? this.fd.ram[o >> 2] : 0;
    }
    if (a >= 0x40024000 && a !== 0xE0042008) this.aviso('leitura em endereço sem modelo ' + hx(a)); return R;
  }
  pw(a, v, n) {
    const o = a & 0x3FF, b = a - o;
    if (a >= 0xE0000000) {
      if (a === 0xE000E014) { this.sys.load = v; return; } if (a === 0xE000E010) { this.sys.ctrl = v; this.sys.t = v & 1 ? this.cyc + this.sys.load + 1 : INF; this.agenda(); return; }
      if (a >= 0xE000E100 && a < 0xE000E110) { this.ppb.set(a, this.ppb.get(a) | v); this.olha = true; return; } if (a >= 0xE000E180 && a < 0xE000E190) { this.ppb.set(a - 128, this.ppb.get(a - 128) & ~v); return; }
      if (a === 0xE000ED0C && v & 4) { this.resetEm = ['pedido pelo programa', false]; this.next = 0; return; } this.ppb.set(a, v); return;
    }
    if (a >= 0x48000000 && a < 0x48001800) {
      const p = (a - 0x48000000) >> 10, k = o >> 2, q = p << 8; if (!(this.apb[0x2104C >> 2] >> p & 1)) { this.aviso('GPIO sem clock'); return; }
      if (k === 6) this.gpio[q + 5] = this.gpio[q + 5] & ~(v >>> 16) | v & 65535; else this.gpio[q + k] = v; if (k === 6 || k === 0 || k === 5) this.gpioMudou(p); return;
    }
    if (a >= 0x50000000 && a < 0x50001400) {
      if (a === 0x50000000) { if (v & 64) this.adc.jeos = false; return; } if (a === 0x50000004) this.adc.ie = !!(v & 64); this.anal[a - 0x50000000 >> 2] = v; if (a === 0x50000008 && v & 4) this.regular(); if (a === 0x50000008 && v & 8) { if (!(v & 1)) this.aviso('ADC iniciado sem ADEN'); this.adc.start = true; } return;
    }
    const ix = a - 0x40000000 >> 2, old = this.apb[ix]; if (ix >= this.apb.length) { this.aviso('escrita em endereço sem modelo ' + hx(a)); return; } this.apb[ix] = v;
    switch (b) {
      case 0x40021000: if (o === 0x94 && v >> 23 & 1) this.csr = 0; if (o === 8 && (v & 3) === 3) { const p = this.apb[0x2100C >> 2], m = (p >> 4 & 15) + 1, N = p >> 8 & 127, f = 16 / m * N / 2; if (f !== 170) this.aviso('relógio de ' + f + ' MHz'); if ((this.apb[0x22000 >> 2] & 15) < 4) this.aviso('flash sem estados de espera'); if (this.apb[0x7080 >> 2] >> 8 & 1) this.aviso('regulador sem modo reforçado'); } return;
      case 0x40022000: this.flashReg(o, v); return;
      case 0x40003000: if (o === 0) { if (v === 0xCCCC) this.wdg.on = true; if (this.wdg.on && (v === 0xAAAA || v === 0xCCCC)) { this.wdg.t = this.cyc + (this.apb[0x3008 >> 2] + 1) * (4 << this.apb[0x3004 >> 2]) / 32000 * HZ; this.agenda(); } } return;
      case 0x40012C00: this.timEsc(o, v); return;
      case 0x40013000: case 0x40003C00: if (o === 12) { const um = b === 0x40013000, s = um ? this.sp1 : this.sp3, c = this.apb[(um ? 0x13000 : 0x3C00) >> 2]; if (!(c & 64)) this.aviso('SPI desligada'); if (s.cs) this.aviso('SPI sem seleção do chip'); if ((c & 3) !== 1) this.aviso('SPI fora do modo 1'); s.ult = v & 65535; s.t = this.cyc + 16 * (2 << (c >> 3 & 7)); s.dr = um ? (this.w.encoder ? this.enc.resp : 65535) : this.drvLe(s.ult); } return;
      case 0x40004800: if (o === 0) { this.u.cr1 = v; this.olha = true; } else if (o === 0x28) { this.u.tx = true; this.u.txT = this.cyc + 10 * (this.apb[0x480C >> 2] || 1476); this.agenda(); this.onSerial(String.fromCharCode(v & 255)); } return;
      case 0x40006400: this.fdEsc(o, v); return;
      case 0x4000A400: if (o < 848) this.fd.ram[o >> 2] = v; return;
    }
  }
  timEsc(o, v) {
    const T = this.tim;
    switch (o) {
      case 0: if (v & 1 && !T.on) { T.on = true; this.fisica(this.cyc); T.up = this.cyc + 2 * T.arr; T.tr = this.cyc + (this.apb[0x12C40 >> 2] || T.arr); this.agenda(); } return;
      case 0x0C: T.dier = v; this.olha = true; return; case 0x10: T.sr &= v; if (!this.nfault() && (this.gpio[0x100] >>> 24 & 3) === 2) this.break_(null); return; case 0x2C: T.arr = v; return;
      case 0x34: case 0x38: case 0x3C: T.ccr[o - 0x34 >> 2] = Math.min(v, T.arr); return;
      case 0x44: { this.fisica(this.cyc); const m = !!(v >> 15 & 1) && !(T.sr & 128 && !this.nfault()); if (m && !T.moe) { if (!this.drvPronto()) this.aviso('PWM ligado com o DRV8323 fora de serviço'); if ((this.drv.reg[6] >> 6 & 3) !== 1) this.aviso('PWM ligado com ganho errado no DRV8323'); } T.moe = m; T.bdtr = v & ~(1 << 15); return; }
    }
  }
  flashReg(o, v) {
    const f = this.fcr, x = this.apb;
    if (o === 0) { if (!(v >> 18 & 1)) this.aviso('FLASH_ACR sem DBG_SWEN: depurador desligado'); if (v >> 12 & 1) { if (v >> 10 & 1) this.aviso('DCRST com o cache de dados ligado'); else this.dc = { lido: false, velho: null }; } return; }
    if (o === 8) { if (v >>> 0 === 0x45670123) f.k = 1; else if (v >>> 0 === 0xCDEF89AB && f.k === 1) { f.tranca = false; f.k = 0; } return; }
    if (o !== 0x14) return; if (v >>> 31) { f.tranca = true; return; } if (f.tranca) { this.aviso('flash trancada'); return; }
    if (v >> 16 & 1 && v & 2) { const p = v >> 3 & 127; if (p === 63 && this.dc.lido) this.dc.velho = this.flash.slice(0x1F800, 0x20000); this.flash.fill(255, p * 2048, p * 2048 + 2048); if (this.tim.moe) this.aviso('flash apagada com a ponte ligada'); this.cyc += 22 * MS; this.log('ok', 'configuração gravada na flash (núcleo parado por 22 ms)'); }
  }
  gravaFlash(a, x, n) { if (this.fcr.tranca || !(this.apb[0x22014 >> 2] & 1)) { this.aviso('escrita na flash sem PG'); return; } const o = a - FLASH0; for (let k = 0; k < n; k++) { this.flash[o + k] &= x >> 8 * k; if (this.dc.velho && o >= 0x1F800) this.dc.velho[o + k - 0x1F800] = x >> 8 * k; } this.cyc += 7000; }
  /* ---- FDCAN ---- */
  canAtivo() { return this.ligado && !this.apagado && this.w.cabo && !(this.fd.CCCR & 1) && this.fd.joinT === INF && this.w.cristal && !this.saida(1, 7); }
  fdLe(o) { const f = this.fd; switch (o) { case 0x18: return f.CCCR; case 0x1C: return f.NBTP; case 0x44: return f.bo ? 128 : 0; case 0x90: case 0x98: { const q = f.f[o === 0x90 ? 0 : 1]; return q.n | q.get << 8 | q.put << 16; } case 0xC4: return f.pend.length >= 3 ? 1 << 21 : f.put << 16; case 0xC8: return f.pend.reduce((m, k) => m | 1 << k, 0); } return this.apb[0x6400 + o >> 2]; }
  fdEsc(o, v) {
    const f = this.fd; switch (o) {
      case 0x18: { const a = f.CCCR; f.CCCR = v; if (a & 1 && !(v & 1)) { const bt = (f.NBTP >> 16 & 511) + 1; const tq = (f.NBTP >> 8 & 255) + (f.NBTP & 127) + 3; if (16e6 / bt / tq !== 5e5) this.aviso('CAN fora de 500 kbit/s'); f.joinT = this.cyc + (f.bo ? 1419 : 11) * 2 * US; this.agenda(); } if (v & 1) { f.joinT = INF; if (!(a & 1)) f.pend = []; } return; }
      case 0x1C: f.NBTP = v; return; case 0x94: case 0x9C: { const q = f.f[o === 0x94 ? 0 : 1]; if (q.n) { q.n--; q.get = ((v & 7) + 1) % 3; } return; }
      case 0xCC: for (let k = 0; k < 3; k++) if (v >> k & 1) { f.pend.push(k); f.put = (k + 1) % 3; } return; case 0xD0: f.pend = f.pend.filter((k) => !(v >> k & 1)); return;
    }
  }
  canProximo() { const f = this.fd; if (!f.pend.length) return null; const k = f.pend[0], e = 158 + 18 * k, n = Math.min(8, f.ram[e + 1] >> 16 & 15), d = []; for (let j = 0; j < n; j++) d.push(f.ram[e + 2 + (j >> 2)] >> 8 * (j & 3) & 255); return { id: f.ram[e] >> 18 & 0x7FF, d, k }; }
  canEnviado(k) { const f = this.fd; f.pend = f.pend.filter((x) => x !== k); if (f.tec) f.tec--; }
  canFalhou(ruim) { const f = this.fd; if (ruim || f.tec < 128) f.tec += 8; if (f.tec > 255 && !f.bo) { f.bo = true; f.CCCR |= 1; f.pend = []; this.log('falha', 'CAN: bus-off por excesso de erros'); } }
  canRecebe(id, d) {
    const f = this.fd, ls = this.apb[0x6480 >> 2] >> 16 & 31; for (let k = 0; k < ls; k++) { const w = f.ram[k], t = w >> 27 & 7; if (!t || w >>> 30 !== 1 || (w >> 16 & 0x7FF) !== id && (w & 0x7FF) !== id) continue; const q = f.f[t - 1]; if (q.n >= 3) { this.perdidas = (this.perdidas || 0) + 1; return; } const e = (t === 1 ? 44 : 98) + 18 * q.put; f.ram[e] = id << 18; f.ram[e + 1] = d.length << 16; f.ram[e + 2] = (d[0] | d[1] << 8 | d[2] << 16 | d[3] << 24) >>> 0; f.ram[e + 3] = (d[4] | d[5] << 8 | d[6] << 16 | d[7] << 24) >>> 0; q.put = (q.put + 1) % 3; q.n++; return; }
  }
  escreve(texto) { for (const c of texto) this.u.rx.push(c.charCodeAt(0)); if (this.u.rxT === INF) this.u.rxT = this.cyc + 87 * US; this.agenda(); }
}
