// Chay: node tests/test_flows.js   (khong can cai them goi nao)
const assert = require("assert");
const path = require("path");
const flows = require(path.join(__dirname, "../node-red/flows.json"));

function load(name, env = {}, flow = {}) {
    const node = flows.find((n) => n.type === "function" && n.name === name);
    assert(node, "Khong thay function: " + name);
    const run = new Function("msg", "flow", "context", "env", "node", node.func);
    const store = (o) => ({ get: (k) => o[k], set: (k, v) => { o[k] = v; } });
    const api = { status() {}, warn() {}, error() {} };
    const ctx = store({});
    return (msg) => run(msg, store(flow), ctx, { get: (k) => env[k] }, api);
}
const frame = (o = {}) => ({
    temperature: 31.6, humidity: 80, gas_adc: 559, smoke: "NORMAL", status: "NORMAL",
    alert: false, led_temp: false, led_gas: false, buzzer: false, fan: false, uptime_ms: 1, ...o
});

// Moi day noi phai tro toi node co that
const ids = new Set(flows.map((n) => n.id));
flows.forEach((n) => (n.wires || []).flat().forEach((id) => assert(ids.has(id), id)));

// Bridge
const parse = load("Parse frame → MQTT topics");
assert.strictEqual(parse({ payload: "ACK:FAN_ON" }), null);
assert.strictEqual(parse({ payload: '{"gas_adc":12' }), null);
let out = parse({ payload: JSON.stringify(frame({ temperature: null, humidity: null })) + "\r" })[0];
assert(!out.some((m) => m.topic === "esp32/temp"));
assert.strictEqual(parse({ payload: JSON.stringify(frame()) })[0].length, 7);

const cmd = load("Format Zigbee command");
assert.strictEqual(cmd({ payload: " fan_on " }).payload, "CMD:FAN_ON\n");
assert.strictEqual(cmd({ payload: "REBOOT" }), null);

// Trang thai
const flow = {};
const state = load("System state", {}, flow);
const sensors = (o, retain) => ({ topic: "esp32/sensors", retain, payload: frame(o) });
let r = state(sensors({}, true));
assert.strictEqual(r[0].payload.level, "OFFLINE");
assert.strictEqual(r[1], null);
r = state(sensors({ fan: true, status: "WARNING", temperature: 40 }));
assert.strictEqual(r[0].payload.level, "WARNING");
assert.strictEqual(r[1].payload, 40);
assert.strictEqual(r[5].payload, "FAN_ON");
r = state({ topic: "__tick__" });
assert.strictEqual(r[0].payload.online, true);
assert.strictEqual(r[1], null);
r = state(sensors({ temperature: null, humidity: null }));
assert.strictEqual(r[0].payload.temp, "--");
assert.match(r[0].payload.message, /SHT31/);
flow.state.lastData -= 16000;
assert.strictEqual(state({ topic: "__tick__" })[0].payload.level, "OFFLINE");

// Firebase
assert.strictEqual(load("Build Firebase request", {}, flow)({ topic: "latest" }), null);
const fb = load("Build Firebase request", { FIREBASE_DB_URL: "https://x/", FIREBASE_AUTH: "a b" }, flow);
r = fb({ topic: "latest" });
assert.strictEqual(r.method + " " + r.url, "PUT https://x/factory/latest.json?auth=a%20b&print=silent");
assert.strictEqual(JSON.parse(r.payload).temperature, null);
assert.strictEqual(fb({ topic: "history" }).method, "POST");

const gate = load("New warning/danger event");
const lvl = (level) => gate({ payload: { level } });
assert.strictEqual(lvl("NORMAL"), null);
assert(lvl("WARNING"));
assert.strictEqual(lvl("WARNING"), null);
assert(lvl("DANGER"));
lvl("NORMAL");
assert(lvl("DANGER"));

console.log("OK");
