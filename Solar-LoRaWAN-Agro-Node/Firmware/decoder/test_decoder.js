// node decoder/test_decoder.js  -> confere o decoder com o mesmo vetor do teste em C
const assert = require("assert");
const { decodeUplink, encodeDownlink } = require("./camponode_decoder.js");

const full = [1, 0x0f, 0x0f, 0x48, 0xfe, 0x00, 0x19, 0x8f, 0x01, 0x77, 0x07, 0xda, 0x00, 0x8c,
              1, 2, 0x01, 0x2c, 0xff, 0x9c];
let r = decodeUplink({ fPort: 2, bytes: full });
assert.strictEqual(r.data.battery_v, 3.912);
assert.strictEqual(r.data.air_temp_c, -5.12);
assert.strictEqual(r.data.air_humidity_pct, 65.43);
assert.strictEqual(r.data.soil_cap_moisture_pct, 37.5);
assert.strictEqual(r.data.soil_cap_mv, 2010);
assert.strictEqual(r.data.rain_mm, 1.4);
assert.strictEqual(r.data.soil_moisture_pct, 30);
assert.strictEqual(r.data.soil_temp_c, -10);
assert.deepStrictEqual(r.warnings, []);

r = decodeUplink({ fPort: 2, bytes: [1, 0x70, 0x0c, 0x1c] });
assert.strictEqual(r.data.battery_v, 3.1);
assert.strictEqual(r.data.battery_critical, true);
assert.strictEqual(r.warnings.length, 2);

r = decodeUplink({ fPort: 3, bytes: [1, 0, 0, 1, 0, 15, 2, 0x0b, 1] });
assert.strictEqual(r.data.firmware, "1.0.0");
assert.strictEqual(r.data.reset_reason, "power-on");
assert.strictEqual(r.data.interval_min, 15);
assert.strictEqual(r.data.adr, true);

r = encodeDownlink({ data: { interval_min: 30, modbus_enabled: false, status: true } });
assert.deepStrictEqual(r, { fPort: 10, bytes: [0x01, 0x00, 0x1e, 0x03, 0x00, 0x05] });
r = encodeDownlink({ data: { modbus: { addr: 5, preset: 0, start: 16, count: 3 } } });
assert.deepStrictEqual(r.bytes, [0x09, 5, 0, 0x00, 0x10, 3]);
assert.ok(encodeDownlink({ data: {} }).errors);
console.log("decoder: todos os testes passaram");
