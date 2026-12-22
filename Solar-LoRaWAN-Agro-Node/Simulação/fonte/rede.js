/* O que fica em volta do ESP32-C3: placa, sensores, módulo LoRa RAK3172, bateria, gateway e servidor. */
'use strict';
const HORA = 3600 * S, PARTIDA_FRIA = 300000, PARTIDA_SONO = 150000; /* tempo até app_main: estimativa */
const hexa = (b) => b.map((v) => v.toString(16).padStart(2, '0')).join('').toUpperCase();
const deHexa = (s) => (s.match(/../g) || []).map((v) => parseInt(v, 16));
const crc16 = (b) => { let c = 0xffff; for (const v of b) { c ^= v; for (let i = 0; i < 8; i++) c = c & 1 ? c >> 1 ^ 0xa001 : c >> 1; } return c; };
const crc8 = (b) => { let c = 0xff; for (const v of b) { c ^= v; for (let i = 0; i < 8; i++) c = c & 0x80 ? c << 1 & 0xff ^ 0x31 : c << 1 & 0xff; } return c; };
/* duração de um quadro LoRa, fórmula da Semtech (AN1200.13) */
function noAr(sf, bytes, bw = 125000) { const ts = 2 ** sf / bw, de = sf >= 11 && bw === 125000 ? 1 : 0, n = 8 + Math.max(0, Math.ceil((8 * bytes - 4 * sf + 28 + 16) / (4 * (sf - 2 * de))) * 5); return (12.25 + n) * ts * S; }
const SNRMIN = { 7: -7.5, 8: -10, 9: -12.5, 10: -15, 11: -17.5, 12: -20 };
const CURVA = [[0, 2900], [.03, 3200], [.06, 3380], [.12, 3500], [.25, 3620], [.5, 3750], [.8, 3970], [1, 4180]];
const interp = (c, x) => { for (let i = 1; i < c.length; i++) if (x <= c[i][0]) return c[i - 1][1] + (x - c[i - 1][0]) / (c[i][0] - c[i - 1][0]) * (c[i][1] - c[i - 1][1]); return c[c.length - 1][1]; };

class No {
  constructor(rede, prog, k) {
    this.rede = rede; this.k = k; this.c = new Chip(prog, this); this.c.semente = 7919 * k + 11; this.ev = []; this.onTexto = () => {}; this.onAT = () => {}; this.onLog = () => {};
    this.pin = {}; this.botao = false; this.contato = 1; this.ble = false; this.estado = 'desligado'; this.tDesp = INF; this.despG = false;
    this.km = [1.2, 4, 9][k - 1]; this.soc = 0.8; this.sombra = 0; this.soloReal = [31, 24, 38][k - 1]; this.tipT = INF; this.tips = 0; this.chuvaAc = 0; this.mAh = { sono: 0, acordado: 0, sonda: 0, radio: 0, solar: 0 }; this.tE = 0; this.acordou = []; this.hist = []; this.ciclo = []; this.ultimo = [];
    this.falha = { sonda: false, sht: false, solo: false, antena: false, chuva: false, painel: false };
    this.rak = { eui: 'AC1F09FFFE0000A' + k, key: '', join: '', mask: 2, adr: 1, dr: 2, cfm: 0, lpm: 0, junto: false, uso: -INF, linha: '', tx: false, rx: false, ocupado: false };
  }
  get t() { return this.c.t; } get vbat() { return interp(CURVA, this.soc); }
  em(t, f) { const e = { t, f }; let i = this.ev.length; while (i && this.ev[i - 1].t > t) i--; this.ev.splice(i, 0, e); return e; }
  proximo() { return this.ev.length ? this.ev[0].t : INF; }
  passo() { while (this.ev.length && this.ev[0].t <= this.c.t) this.ev.shift().f(); }
  log(cor, s) { this.onLog(this.t, this.k, cor, s); }
  /* ---- energia: correntes do orçamento em Docs/calculations.md ---- */
  corrente() { const s = this.c.on || this.partindo ? 25 : 0.02; return { base: s, sens: this.sens() ? 10 : 0, sonda: this.v12() ? 115 : 0, radio: this.rak.tx ? 90 : this.rak.rx ? 6 : 0 }; }
  gasta() {
    const dt = (this.c.t - this.tE) / HORA; if (dt <= 0) return; const i = this.corrente(), sol = this.falha.painel ? 0 : 160 * this.rede.sol(this.tE + dt * HORA / 2); const ini = this.tE; this.tE = this.c.t; if (this.c.on || this.partindo) { const T = i.base + i.sens + i.sonda + i.radio, u = this.ciclo[this.ciclo.length - 1]; if (u && u[2] === T && u[1] === ini) u[1] = this.tE; else this.ciclo.push([ini, this.tE, T, i.radio ? (i.radio > 50 ? 'transmitindo' : 'escutando a resposta') : i.sonda ? 'sonda de solo ligada' : i.sens ? 'sensores ligados' : 'só o processador']); if (this.ciclo.length > 400) this.ciclo.shift(); }
    if (this.c.on || this.partindo) this.mAh.acordado += i.base * dt; else this.mAh.sono += i.base * dt; this.mAh.sonda += (i.sens + i.sonda) * dt; this.mAh.radio += i.radio * dt;
    const g = this.soc < 0.999 ? sol * dt : 0; this.mAh.solar += g; this.soc = Math.max(0, Math.min(1, this.soc + (g - (i.base + i.sens + i.sonda + i.radio) * dt) / 2600));
    if (this.soc <= 0.005 && this.estado !== 'sem bateria') { this.c.on = false; this.estado = 'sem bateria'; this.tDesp = INF; this.rak.junto = false; this.log('ruim', 'A bateria acabou'); } else if (this.estado === 'sem bateria' && this.soc > 0.05) this.liga(1);
  }
  sens() { const p = this.pin[10]; return !!p && p.dir && !p.v && this.c.on; } v12() { const p = this.pin[3]; return !!p && !!p.dir && !!p.v && this.c.on; }
  led() { const p = this.pin[9]; return this.botao || (!!p && !!p.dir && !p.v && this.c.on); }
  pino(p, q, v) { this.gasta(); const o = this.pin[p] = this.pin[p] || { dir: 0, v: 0 }, a = this.v12(), s = this.sens(); o[q] = v; if (this.v12() && !a) this.tSonda = this.c.t; if (this.sens() && !s) this.tSens = this.c.t; this.estado = this.c.on && (this.v12() || this.sens()) ? 'medindo' : this.estado === 'medindo' ? 'acordado' : this.estado; }
  le(p) { return p === 9 ? this.botao ? 0 : 1 : p === 2 ? this.contato : p === 10 ? 1 : 0; }
  analogico(c) { if (c === 0) return this.vbat / 2 + Math.random() * 4 - 2; return !this.sens() || this.falha.solo ? 3 : (2400 - 14 * this.soloReal) * Math.min(1, (this.c.t - this.tSens) / 2e5) + Math.random() * 6 - 3; }
  i2c(a) { if (a !== 0x44 || this.falha.sht) return null; const n = this; return { escreve(b) { n.shtCmd = b[0]; }, le() { const s = Math.round((n.rede.temp(n.k) + 45) / 175 * 65535), h = Math.round((n.rede.umid(n.k) + 6) / 125 * 65535), x = [s >> 8, s & 255], y = [h >> 8, h & 255]; return [...x, crc8(x), ...y, crc8(y)]; } }; }
  texto(s) { this.onTexto(s); }
  /* ---- liga, dorme, acorda ---- */
  liga(motivo = 1, causa = 1) { this.gasta(); this.c.on = false; this.partindo = true; this.ciclo = []; this.pin = {}; this.ble = false; this.despG = false; this.tDesp = INF; this.uso = 0; const id = this.idP = (this.idP || 0) + 1, frio = motivo !== 8; this.estado = 'acordado'; this.acordou.push({ t: this.t, fim: null, chuva: !!(causa & 128) }); if (this.acordou.length > 400) this.acordou.shift();
    this.em(this.t + (frio ? PARTIDA_FRIA : PARTIDA_SONO), () => { if (id !== this.idP || this.estado === 'sem bateria') return; this.gasta(); this.partindo = false; this.c.boot(causa, motivo); }); }
  reset() { this.fecha(); this.log('', 'Botão RESET: partida a frio, janela de configuração aberta'); this.liga(1); }
  fecha() { if (this.ciclo.length > 8) this.ultimo = this.ciclo; const a = this.acordou[this.acordou.length - 1]; if (a && a.fim == null) a.fim = this.t; }
  dormiu(t, g) { this.gasta(); this.fecha(); this.pin = {}; this.ble = false; this.estado = 'dormindo'; this.tDesp = t + (t - this.t) * 0.002 * (this.k - 1); /* o relógio de baixo consumo de cada nó erra um pouco */ this.despG = g; if (g && !this.contato) this.acorda(128); }
  reiniciou() { this.fecha(); this.log('', 'Reinício pedido pelo firmware'); this.em(this.t, () => this.liga(3)); }
  acorda(causa) { this.gasta(); this.liga(8, causa); }
  toque(ms) { this.botao = true; this.em(this.t + ms * 1000, () => { this.botao = false; }); }
  digita(s) { this.c.entrada.push(...new TextEncoder().encode(s + '\n')); }
  run(ate) {
    while (this.c.t < ate) {
      if (this.c.on) { this.c.run(ate); continue; }
      const t = Math.min(ate, this.proximo(), this.tDesp); if (t > this.c.t) this.c.t = t; this.passo(); if (this.estado === 'dormindo' && this.c.t >= this.tDesp) this.acorda(16);
    }
    this.gasta();
  }
  /* ---- pluviômetro: um contato que fecha a cada basculada e repica ---- */
  bascula(ms = 100, rep = 0.4) { /* rep: maior abertura durante o repique, em ms */
    this.tips++; const t = this.t + (rep ? Math.random() * 1e4 : 0), f = t + ms * 1000 * (rep ? 0.9 + 0.2 * Math.random() : 1), r = rep * 1000, b = (q, v) => this.em(q, () => this.fio(this.falha.chuva ? 0 : v));
    b(t, 0); if (rep) { b(t + 600, 1); b(t + 600 + r, 0); b(f + r, 0); b(f + r + 400, 1); } b(f, 1); this.passo();
  }
  /* filtro da placa: 10 kΩ + 1 kΩ e 100 nF. Sobe em ~1,5 ms e desce em ~0,2 ms até o nível que o ESP32-C3 reconhece */
  fio(v) {
    const alvo = (f) => f ? [3.3, 1100] : [0.3, 91], q = (this.rc = this.rc || { u: 3.3, t: 0, f: 1 }), [a, k] = alvo(q.f); q.u = a + (q.u - a) * Math.exp(-(this.t - q.t) / k); q.t = this.t; q.f = v; const id = q.id = (q.id || 0) + 1, [A, K] = alvo(v), lim = v ? 2.475 : 0.825;
    const falta = v ? q.u >= lim ? 0 : K * Math.log((A - q.u) / (A - lim)) : q.u <= lim ? 0 : K * Math.log((q.u - A) / (lim - A)); this.em(this.t + falta, () => { if (q.id !== id) return; const antes = this.contato; this.contato = v; if (antes === v) return; if (this.c.on) this.c.interrompe(v); else if (!v && this.estado === 'dormindo' && this.despG) this.acorda(128); });
  }
  /* ---- seriais ---- */
  serial(p, b, u) {
    const us = 10 * S / (u.baud || 115200), ini = Math.max(this.t, u.livre || 0), fim = u.livre = ini + b.length * us;
    if (p === 1) { if (this.sonda && this.sonda.t > this.t - 5e4) this.sonda.b.push(...b); else this.sonda = { b: [...b], t: this.t }; const q = this.sonda; this.em(fim, () => this.modbus(q.b, us)); return; }
    this.em(fim, () => { const r = this.rak; for (const v of b) if (v === 10) { const l = r.linha.replace('\r', ''); r.linha = ''; this.comando(l); } else r.linha += String.fromCharCode(v); });
  }
  recebe(p, b, us, t) { this.em(t + b.length * us, () => { const u = this.c.uart && this.c.uart[p]; if (this.c.on && u) { for (const v of b) if (u.rx.length < 1024) u.rx.push(v); } }); }
  modbus(b, us) {
    if (this.falha.sonda || !this.v12() || this.t - this.tSonda < 1.0 * S || b.length < 8) return; const [a, f] = b; if (a !== 1 || f !== 3 || crc16(b.slice(0, 6)) !== (b[6] | b[7] << 8)) return;
    const u = this.soloReal, R = [u * 10, (this.rede.temp(this.k, 3) - 2) * 10, 280 + u * 9, [62, 58, 66][this.k - 1], [48, 35, 61][this.k - 1], [22, 17, 30][this.k - 1], [120, 95, 150][this.k - 1], 0].map((v) => Math.round(v) & 0xffff), s = b[2] << 8 | b[3], n = b[4] << 8 | b[5], o = [a, 3, 2 * n];
    for (let i = 0; i < n; i++) { const v = R[s + i] || 0; o.push(v >> 8, v & 255); } const c = crc16(o); o.push(c & 255, c >> 8); this.recebe(1, o, us, this.t + 40000);
  }
  /* ---- módulo LoRa RAK3172: comandos AT ---- */
  diz(s, atraso = 0) { const t = this.t + atraso; this.em(t, () => { this.onAT(this.t, this.k, '<', s); }); this.recebe(0, [...s + '\r\n'].map((c) => c.charCodeAt(0)), 86.8, t); this.rak.uso = t; }
  comando(l) {
    const r = this.rak; if (!l) return; if (r.lpm && this.t - r.uso > 5 * S) { r.uso = this.t; this.onAT(this.t, this.k, '>', l + '  (perdido: o módulo estava dormindo)'); return; } r.uso = this.t; this.onAT(this.t, this.k, '>', l);
    const m = l.match(/^AT(?:\+(\w+))?(?:=(.*))?$/), ok = () => this.diz('OK', 9000); if (!m) return this.diz('AT_ERROR', 5000); const [, c, v] = m, val = (x) => { this.diz('AT+' + c + '=' + x, 6000); ok(); };
    if (!c) return ok();
    switch (c) {
      case 'VER': return val('RUI_4.1.0_RAK3172-E'); case 'DEVEUI': if (v === '?') return val(r.eui); r.eui = v; return ok(); case 'NJS': return val(r.junto ? 1 : 0);
      case 'APPKEY': if (v !== r.key) r.junto = false; r.key = v; this.rede.cadastra(this); return ok(); case 'APPEUI': r.join = v; return ok(); case 'MASK': r.mask = parseInt(v, 16); return ok(); case 'ADR': r.adr = +v; return ok(); case 'DR': r.dr = +v; return ok(); case 'CFM': r.cfm = +v; return ok(); case 'LPM': r.lpm = +v; return ok(); case 'NWM': case 'BAND': case 'NJM': case 'CLASS': return ok();
      case 'JOIN': r.junto = false; ok(); return this.transmite({ tipo: 'join', bytes: 23 }, 12000);
      case 'SEND': { if (!r.junto) return this.diz('AT_NO_NETWORK_JOINED', 5000); if (r.ocupado) return this.diz('AT_BUSY_ERROR', 5000); const i = v.indexOf(':'), d = deHexa(v.slice(i + 1)); ok(); return this.transmite({ tipo: 'dados', porta: +v.slice(0, i), d, bytes: 13 + d.length, cfm: r.cfm }, 12000); }
    }
    this.diz('AT_ERROR', 5000);
  }
  transmite(q, atraso) {
    const r = this.rak; r.ocupado = true; const sf = 12 - r.dr;
    this.em(this.t + atraso, () => {
      this.gasta(); r.tx = true; const x = this.rede.envia(this, { ...q, sf, t: this.t, fim: this.t + noAr(sf, q.bytes) });
      this.em(x.fim, () => {
        this.gasta(); r.tx = false; const D = this.rede.semResposta ? (this.rede.recebeu(x), null) : this.rede.recebeu(x), jan = q.tipo === 'join' ? 5 : 1, abre = (t, dur) => { this.em(t, () => { this.gasta(); r.rx = true; }); this.em(t + dur, () => { this.gasta(); r.rx = false; }); };
        if (D) { const t1 = x.fim + jan * S, dur = noAr(sf, D.bytes, 500000); abre(t1, dur); this.em(t1, () => this.rede.desce(this, D, dur)); this.em(t1 + dur, () => { r.ocupado = false; if (D.dr != null) r.dr = D.dr; if (q.tipo === 'join') { r.junto = true; this.diz('+EVT:JOINED'); return; } if (D.d) this.diz('+EVT:RX_1:' + Math.round(x.rssi) + ':' + Math.round(x.snr) + ':UNICAST:' + D.porta + ':' + hexa(D.d)); this.diz(q.cfm ? '+EVT:SEND_CONFIRMED_OK' : '+EVT:TX_DONE', 3000); }); } else { abre(x.fim + jan * S, 40000); abre(x.fim + (jan + 1) * S, 60000); this.em(x.fim + (jan + 1) * S + 80000, () => { r.ocupado = false; this.diz(q.tipo === 'join' ? '+EVT:JOIN_FAILED_RX_TIMEOUT' : q.cfm ? '+EVT:SEND_CONFIRMED_FAILED(0)' : '+EVT:TX_DONE'); }); }
      });
    });
  }
}

class Rede {
  constructor(prog, n = 3) {
    this.t = 0; this.chuva = 0; this.nuvem = 0; this.gateway = true; this.aberto = true; this.ar = []; this.ondas = []; this.onLog = () => {}; this.onRede = () => {}; this.chaves = {};
    this.srv = {}; for (let k = 1; k <= n; k++) this.srv[k] = { dados: null, status: null, hist: [], chuva: 0, ult: null, seq: 0, fila: [], ok: 0, perdidos: 0 };
    this.no = []; for (let k = 1; k <= n; k++) { const x = new No(this, prog, k); x.onLog = (...a) => this.onLog(...a); this.no.push(x); }
    this.no.forEach((x, i) => x.em(i * 4 * S + 1000, () => x.liga(1)));
  }
  hora(t = this.t) { return (6 + t / HORA) % 24; }
  sol(t) { const h = this.hora(t); return h > 6 && h < 18 ? Math.sin((h - 6) / 12 * Math.PI) ** 1.3 * (1 - 0.85 * this.nuvem) : 0; }
  temp(k, atraso = 0) { return 23 + 6 * Math.sin((this.hora() - 9 - atraso) / 24 * 2 * Math.PI) - 4 * this.nuvem + (k - 2) * 0.8; }
  umid(k) { return Math.max(20, Math.min(99, 95 - (this.temp(k) - 15) * 3.2 + this.nuvem * 18)); }
  setChuva(mmh) { this.chuva = mmh; this.nuvem = mmh > 0 ? 1 : 0; for (const x of this.no) x.tipT = mmh > 0 ? this.t + (0.3 + 0.7 * Math.random()) * 0.2 / mmh * HORA : INF; }
  cadastra(x) { if (this.aberto) this.chaves[x.k] = x.rak.key; }
  run(ate) {
    while (this.t < ate) {
      const vivo = this.ar.length || this.no.some((x) => x.c.on || x.partindo || x.rak.ocupado || x.ev.length && x.ev[0].t - this.t < 10000); let t = vivo ? Math.min(ate, this.t + 10000) : ate;
      if (!vivo) for (const x of this.no) t = Math.min(t, Math.max(this.t + 1, Math.min(x.tDesp, x.proximo(), x.tipT)));
      t = Math.min(t, this.t + 300 * S); const dt = (t - this.t) / HORA; for (const x of this.no) { if (x.tipT <= t) { x.tipT = Math.max(t, x.tipT) + (0.9 + 0.2 * Math.random()) * 0.2 / this.chuva * HORA; x.em(Math.max(x.t, this.t), () => x.bascula(90 + Math.random() * 30)); } x.soloReal = Math.max(8, Math.min(55, x.soloReal + this.chuva * dt * 0.5 - dt * 0.12 * (0.3 + this.sol(this.t)))); }
      for (const x of this.no) x.run(t); this.t = t; this.ar = this.ar.filter((a) => a.fim > t - S);
      if (t >= (this.tH || 0)) { this.tH = t + 300 * S; for (const x of this.no) { x.hist.push({ t: t / HORA, v: x.vbat, soc: x.soc, solo: x.soloReal }); if (x.hist.length > 2100) x.hist.shift(); } }
    }
  }
  sinal(x) { const rssi = 24 - (120 + 32 * Math.log10(Math.max(0.05, x.km))) - (x.falha.antena ? 38 : 0) + Math.random() * 3 - 1.5; return { rssi, snr: Math.min(10, rssi + 117) }; }
  envia(x, q) { const canais = []; for (let b = 0; b < 8; b++) if (x.rak.mask >> b & 1) for (let c = 0; c < 8; c++) canais.push(b * 8 + c); const a = { no: x, canal: canais[Math.floor(Math.random() * canais.length)], ...this.sinal(x), ...q }; this.ar.push(a); this.ondas.push(a); if (this.ondas.length > 30) this.ondas.shift(); return a; }
  recebeu(a) { /* fim da transmissão: o gateway ouviu? o que o servidor responde? */
    const x = a.no, s = this.srv[x.k], nome = 'Nó ' + x.k; const choca = this.ar.find((b) => b !== a && b.canal === a.canal && b.sf === a.sf && b.t < a.fim && b.fim > a.t && b.rssi > a.rssi - 6);
    a.motivo = !this.gateway ? 'gateway desligado' : a.snr < SNRMIN[a.sf] ? 'sinal fraco demais' : choca ? 'colidiu com o nó ' + choca.no.k : ''; a.ok = !a.motivo; if (!a.ok) { s.perdidos++; this.onRede(this.no[x.k - 1].t, x.k, 'ruim', nome + ': mensagem perdida, ' + a.motivo); return null; }
    if (a.tipo === 'join') { if (this.chaves[x.k] !== x.rak.key) { a.ok = false; a.motivo = 'nó não cadastrado'; this.onRede(x.t, x.k, 'ruim', nome + ' pediu para entrar, mas não está cadastrado'); return null; } s.sessao = true; this.onRede(x.t, x.k, 'sobe', nome + ' pediu para entrar na rede'); return { bytes: 33, texto: 'pode entrar' }; }
    if (!s.sessao) return null; s.ok++; const r = decodeUplink({ fPort: a.porta, bytes: a.d }); a.dec = r; s.ult = this.t; s.rssi = a.rssi; s.snr = a.snr; s.sf = a.sf; s.hex = hexa(a.d); s.avisos = r.warnings || [];
    if (a.porta === 3) { s.status = r.data; this.onRede(x.t, x.k, 'sobe', nome + ': status, firmware ' + r.data.firmware + ', intervalo ' + r.data.interval_min + ' min'); } else { s.dados = r.data; s.chuva += r.data.rain_mm || 0; s.hist.push({ t: this.t / HORA, ...r.data }); if (s.hist.length > 2100) s.hist.shift(); this.onRede(x.t, x.k, 'sobe', nome + ': ' + this.resumo(r.data) + (s.avisos.length ? '. Aviso: ' + s.avisos.join(', ') : '')); }
    let D = null; if (s.fila.length) { const f = s.fila.shift(); D = { d: f.bytes, porta: f.fPort, bytes: 13 + f.bytes.length, texto: f.texto }; } else if (a.cfm) D = { bytes: 12, texto: 'recebido' };
    if (x.rak.adr) { const folga = a.snr - SNRMIN[a.sf] - 8, sf = Math.max(7, a.sf - Math.max(0, Math.floor(folga / 3))); if (sf < a.sf) { D = D || { bytes: 18, texto: 'pode falar mais rápido (SF' + sf + ')' }; D.dr = 12 - sf; } } return D;
  }
  resumo(d) { const f = (v, n) => v.toFixed(n).replace('.', ','), o = ['bateria ' + f(d.battery_v, 2) + ' V']; if (d.air_temp_c != null) o.push(f(d.air_temp_c, 1) + ' °C'); if (d.soil_moisture_pct != null) o.push('solo ' + f(d.soil_moisture_pct, 1) + ' %'); else if (d.soil_cap_moisture_pct != null) o.push('solo ' + f(d.soil_cap_moisture_pct, 1) + ' %'); if (d.rain_mm != null) o.push('chuva ' + f(d.rain_mm, 1) + ' mm'); return o.join(', '); }
  desce(x, D, dur) { const o = { no: x, desce: true, t: x.t, fim: x.t + dur, ok: true, texto: D.texto, sf: 12 - x.rak.dr }; this.ondas.push(o); if (this.ondas.length > 30) this.ondas.shift(); this.onRede(x.t, x.k, 'desce', 'Servidor ao nó ' + x.k + ': ' + D.texto); }
  pede(k, data, texto) { const e = encodeDownlink({ data }); this.srv[k].fila.push({ ...e, texto }); }
}
