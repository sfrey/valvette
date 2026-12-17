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
if (!e.wasm_get(45)) fail('the engine did not rest after the song stopped');
// the studio's keyboard, with the hands
e.wasm_note(1, 67);
audio(44100);
if (e.wasm_get(45)) fail('a key did not wake the engine');
e.wasm_press(110); e.wasm_wobble_hold(-80); e.wasm_wobble_kick(3);
const k = audio(44100);
e.wasm_press(255); e.wasm_wobble_hold(0);
e.wasm_note(0, 67);
if (k.db < -40) fail(`the keyboard's note is too quiet: ${k.db.toFixed(1)} dBFS`);
if (k.peak >= 32767) fail('the keyboard clipped');
// HOLD: a key let go keeps sounding; HOLD off lets it go
audio(44100 * 3);
e.wasm_hold(1);
e.wasm_note(1, 64); audio(44100 / 2); e.wasm_note(0, 64);
const h = audio(44100);
if (!e.wasm_get(33) || h.db < -40) fail(`HOLD did not hold the note (${h.db.toFixed(1)} dBFS)`);
e.wasm_hold(0);
audio(44100 * 4);
const ho = audio(44100);
if (ho.db > -60) fail(`HOLD off left the note sounding (${ho.db.toFixed(1)} dBFS)`);
// the ribbon: a slide from G4 to C5 sounds, then lets go
e.wasm_ribbon(1, 67 * 1024);
let r = audio(44100 / 4);
for (let i = 1; i <= 20; i++) { e.wasm_ribbon(1, 67 * 1024 + i * 256); r = audio(2048); }
if (e.wasm_get(24) === 0) fail('the ribbon did not sound the lead');
e.wasm_ribbon(0, 0);
audio(44100 * 4);
if (audio(44100).db > -60) fail('the ribbon left the note sounding');
// TAP: four taps half a second apart set 120 BPM
for (let i = 0; i < 5; i++) { e.wasm_step(t += 500); e.wasm_tap(); }
e.wasm_step(t += 12);
if (e.wasm_knob_get(6, 2) !== 120) fail(`tapped 120 BPM, got ${e.wasm_knob_get(6, 2)}`);
// tab combinations: keep, change, recall
const tabs0 = e.wasm_get(8);
e.wasm_tabset_keep(2);
e.wasm_toggle_tab(tabs0 & 1 ? 0 : 1);
if (e.wasm_get(8) === tabs0) fail('the tab did not change');
e.wasm_tabset_use(2);
if (e.wasm_get(8) !== tabs0) fail('tab slot 3 did not bring the tabs back');
// COUNT-IN and a THEME: from stopped, a bar of clicks, then two bars played become the theme
e.wasm_knob_set(10, 2, 1);
e.wasm_step(t += 12);
e.wasm_theme_rec();
let saw_count = 0, n = 0;
for (let i = 0; i < 400 && e.wasm_get(34) !== 2; i++) { if (e.wasm_get(42)) saw_count = 1; audio(512); }
if (!saw_count) fail('no count-in before the band');
if (e.wasm_get(34) !== 2) fail('the theme recording never started');
for (const note of [62, 65, 69, 72, 69, 65]) { e.wasm_note(1, note); audio(8192); e.wasm_note(0, note); audio(2048); n++; }
for (let i = 0; i < 600 && e.wasm_get(34) !== 0; i++) audio(512);
audio(2048);
if (!e.wasm_get(36) || !e.wasm_get(37)) fail('the theme was not kept');
e.wasm_knob_set(10, 3, 0);
e.wasm_step(t += 12);
if (e.wasm_get(37)) fail('THEME did not turn off');
e.wasm_knob_set(10, 2, 0);
e.wasm_play(0);
audio(44100 * 2);
for (let p = 0; p < e.wasm_get(27); p++) e.wasm_select_preset(p);
console.log(`browser build ok: rests when silent and wakes on a key; hold, ribbon, tap, tab slots, count-in and theme work; plays at ${a.db.toFixed(1)} dBFS RMS, peak ${a.peak}; the keyboard at ${k.db.toFixed(1)} dBFS`);
