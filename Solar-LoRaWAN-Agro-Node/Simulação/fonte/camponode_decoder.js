// CampoNode v3 - payload formatter (The Things Stack v3 e ChirpStack v4)
// TTN: Application > Payload formatters > Uplink/Downlink > "Custom Javascript formatter" e cole este arquivo.
// ChirpStack v4: Device profile > Codec > JavaScript functions.

function u16(b, i) { return (b[i] << 8) | b[i + 1]; }
function i16(b, i) { var v = u16(b, i); return v & 0x8000 ? v - 0x10000 : v; }

// sonda de solo 7 em 1 (preset 1): ordem e escala dos registradores 0x0000..0x0006
// [CONFIRMAR com o manual da sua sonda; ha modelos com outra ordem]
var SOIL7 = [
  { k: "soil_moisture_pct", s: 0.1 },
  { k: "soil_temp_c", s: 0.1, signed: true },
  { k: "soil_ec_us_cm", s: 1 },
  { k: "soil_ph", s: 0.1 },
  { k: "soil_n_mg_kg", s: 1 },
  { k: "soil_p_mg_kg", s: 1 },
  { k: "soil_k_mg_kg", s: 1 },
];

function round(v, d) { var f = Math.pow(10, d); return Math.round(v * f) / f; }

function decodeData(b) {
  var d = {}, w = [];
  if (b.length < 4) return { errors: ["payload curto"] };
  if (b[0] !== 1) w.push("versao de payload desconhecida: " + b[0]);
  var f = b[1], i = 4;
  d.battery_v = round(u16(b, 2) / 1000, 3);
  d.battery_low = !!(f & 0x20);
  d.battery_critical = !!(f & 0x40);
  if (f & 0x01) {
    d.air_temp_c = round(i16(b, i) / 100, 2);
    d.air_humidity_pct = round(u16(b, i + 2) / 100, 2);
    i += 4;
  }
  if (f & 0x02) {
    d.soil_cap_moisture_pct = round(u16(b, i) / 10, 1);
    d.soil_cap_mv = u16(b, i + 2);
    i += 4;
  }
  if (f & 0x04) {
    d.rain_mm = round(u16(b, i) / 100, 2);
    i += 2;
  }
  if (f & 0x08) {
    var preset = b[i], n = b[i + 1];
    i += 2;
    var regs = [];
    for (var k = 0; k < n; k++) regs.push(u16(b, i + 2 * k));
    i += 2 * n;
    if (preset === 1) {
      for (var j = 0; j < n && j < SOIL7.length; j++) {
        var r = regs[j];
        if (SOIL7[j].signed && r & 0x8000) r -= 0x10000;
        d[SOIL7[j].k] = round(r * SOIL7[j].s, 1);
      }
    } else {
      d.modbus_regs = regs;
    }
  }
  if (f & 0x10) w.push("sonda RS-485 sem resposta");
  if (f & 0x20) w.push("bateria baixa: sonda 12 V desligada");
  return { data: d, warnings: w };
}

var RESET = ["?", "power-on", "externo", "software", "panic", "watchdog int", "watchdog task",
             "watchdog", "deep-sleep", "brownout", "sdio", "usb", "jtag", "efuse", "power glitch", "cpu lockup"];

function decodeStatus(b) {
  if (b.length < 9) return { errors: ["status curto"] };
  return {
    data: {
      firmware: b[0] + "." + b[1] + "." + b[2],
      reset_reason: RESET[b[3]] || b[3],
      interval_min: u16(b, 4),
      subband: b[6],
      modbus_enabled: !!(b[7] & 1),
      rain_enabled: !!(b[7] & 2),
      soil_cap_enabled: !!(b[7] & 4),
      adr: !!(b[7] & 8),
      confirmed: !!(b[7] & 16),
      payload_version: b[8],
    },
  };
}

function decodeUplink(input) {
  if (input.fPort === 3) return decodeStatus(input.bytes);
  return decodeData(input.bytes);
}

// downlink na porta 10. Ex.: { "interval_min": 30 } | { "reboot": true } | { "status": true }
// { "modbus_enabled": false } | { "rain_mm_per_tip": 0.2 } | { "rejoin": true } | { "confirmed": true }
// { "adr": true } | { "modbus": { "addr": 1, "preset": 1, "start": 0, "count": 7 } } | { "probe_warmup_ms": 2000 }
function encodeDownlink(input) {
  var d = input.data, b = [];
  function p16(v) { b.push((v >> 8) & 0xff, v & 0xff); }
  if (d.interval_min !== undefined) { b.push(0x01); p16(d.interval_min); }
  if (d.modbus_enabled !== undefined) b.push(0x03, d.modbus_enabled ? 1 : 0);
  if (d.rain_mm_per_tip !== undefined) { b.push(0x04); p16(Math.round(d.rain_mm_per_tip * 1000)); }
  if (d.confirmed !== undefined) b.push(0x07, d.confirmed ? 1 : 0);
  if (d.adr !== undefined) b.push(0x08, d.adr ? 1 : 0);
  if (d.modbus) {
    b.push(0x09, d.modbus.addr, d.modbus.preset);
    p16(d.modbus.start);
    b.push(d.modbus.count);
  }
  if (d.probe_warmup_ms !== undefined) { b.push(0x0a); p16(d.probe_warmup_ms); }
  if (d.status) b.push(0x05);
  if (d.rejoin) b.push(0x06);
  if (d.reboot) b.push(0x02);
  if (!b.length) return { errors: ["nenhum comando reconhecido"] };
  return { fPort: 10, bytes: b };
}

// ChirpStack v3 (legado)
function Decode(fPort, bytes) { return decodeUplink({ fPort: fPort, bytes: bytes }).data; }

if (typeof module !== "undefined") module.exports = { decodeUplink: decodeUplink, encodeDownlink: encodeDownlink };
