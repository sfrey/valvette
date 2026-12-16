// The browser build (web/valvette.wasm): imports nothing, boots, plays a tune audibly without clipping, a tune code
// survives a round trip, the studio's keyboard sounds the lead, and the hands (press, wobble) do not break it.
//   node tests/wasm_smoke.mjs web/valvette.wasm
import fs from 'fs';
const m = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const imports = WebAssembly.Module.imports(m);
if (imports.length) { console.error('imports:', imports.map((i) => i.name).join(' ')); process.exit(1); }
const e = (await WebAssembly.instantiate(m, {})).exports;
const fail = (s) => { console.error('FAIL:', s); process.exit(1); };
e.wasm_init();
let t = 0;
const audio = (frames) => {
  let peak = 0, ss = 0;
  for (let i = 0; i < frames / 512; i++) {
    e.wasm_step(t += 12);
    const a = new Int16Array(e.memory.buffer, e.wasm_audio_process(512), 1024);
    for (const v of a) { peak = Math.max(peak, Math.abs(v)); ss += v * v; }
  }
  return { peak, db: 10 * Math.log10(ss / frames / 2 / 32768 / 32768 + 1e-12) };
};
audio(44100 * 4);
const buf = e.wasm_buf();
new Uint8Array(e.memory.buffer, buf, 16).set(new TextEncoder().encode('C42-7ABQ\0'));
const code = e.wasm_parse_code(buf);
if (!code) fail('could not parse C42-7ABQ');
const txt = new TextDecoder().decode(new Uint8Array(e.memory.buffer, e.wasm_code_text(code), 8)).split('\0')[0];
if (txt !== 'C42-7ABQ') fail(`the code came back as ${txt}`);
e.wasm_load_code(code, 1);
audio(44100 * 3);
if (e.wasm_code(0) !== code) fail('the loaded code is not the current one');
if (!e.wasm_get(0)) fail('not playing after loading a code with play');
const a = audio(44100 * 20);
if (a.peak >= 32767) fail(`clipped (peak ${a.peak})`);
if (a.db < -45) fail(`too quiet: ${a.db.toFixed(1)} dBFS`);
e.wasm_play(0);
audio(44100 * 12);
const q = audio(44100 * 2);
if (q.db > -60) fail(`still sounding 12 s after stop: ${q.db.toFixed(1)} dBFS`);
// the studio's keyboard, with the hands
e.wasm_note(1, 67);
audio(44100);
e.wasm_press(110); e.wasm_wobble_hold(-80); e.wasm_wobble_kick(3);
const k = audio(44100);
e.wasm_press(255); e.wasm_wobble_hold(0);
e.wasm_note(0, 67);
if (k.db < -40) fail(`the keyboard's note is too quiet: ${k.db.toFixed(1)} dBFS`);
if (k.peak >= 32767) fail('the keyboard clipped');
for (let p = 0; p < e.wasm_get(27); p++) e.wasm_select_preset(p);
console.log(`browser build ok: plays at ${a.db.toFixed(1)} dBFS RMS, peak ${a.peak}; the keyboard at ${k.db.toFixed(1)} dBFS`);
