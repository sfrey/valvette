/* Valvette studio: the FM-1 firmware (web/valvette.wasm, the same C) runs here on the page's thread; its audio goes to an
 * AudioWorklet through a short queue. Nothing here composes or synthesises: the firmware does it all. The page adds
 * hands: a keyboard you press into and push sideways, a knee lever, and the tabs and moves as buttons. */
'use strict';
(() => {
  const SR = 44100, CHUNK = 512;
  const $ = (id) => document.getElementById(id);
  const PG = { PLAY: 0, TABS: 1, VOICE: 2, TOUCH: 3, VIB: 4, CAB: 5, BAND: 6, MIX: 7, BOOK: 8, CODE: 9, MORE: 10, GLOBAL: 11, OCTAVES: 12 };
  const BTN = { OCT_DOWN: 0, OCT_UP: 1 };
  const STORE_KEY = 'valvette-store-v2';
  const ART = !!window.VALVETTE_ARTIFACT;

  let ex = null;            // the wasm exports
  const mem8 = () => new Uint8Array(ex.memory.buffer);
  const cstr = (p) => { const m = mem8(); let e = p; while (m[e]) e++; return new TextDecoder().decode(m.subarray(p, e)); };
  const get = (id) => ex.wasm_get(id) >>> 0;
  const text = (id, arg = 0) => cstr(ex.wasm_text(id, arg >>> 0));
  const knob = (pg, k) => ex.wasm_knob_get(pg, k);
  const knobSet = (pg, k, v) => ex.wasm_knob_set(pg, k, v | 0);
  const knobText = (pg, k) => cstr(ex.wasm_knob_text(pg, k));
  const codeText = (c) => cstr(ex.wasm_code_text(c));   // codes are plain numbers here (35 bits)
  const curCode = () => ex.wasm_code(0);
  const title = (s) => s.toLowerCase().replace(/(^|[\s-])\w/g, (c) => c.toUpperCase());
  function parseCode(s) {
    const p = ex.wasm_buf(), b = new TextEncoder().encode(String(s).slice(0, 20) + '\0');
    mem8().set(b.subarray(0, 32), p);
    return ex.wasm_parse_code(p);
  }
  function announce(t) { const r = $('sr'); r.textContent = ''; setTimeout(() => { r.textContent = t; }, 50); }

  /* ------------------------------------------------------------------ settings in localStorage */
  let lastStore = '';
  function storeLoad() {
    try {
      const s = localStorage.getItem(STORE_KEY);
      if (!s) return false;
      const bytes = Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
      if (bytes.length !== ex.wasm_store_size()) return false;
      mem8().set(bytes, ex.wasm_store_ptr());
      ex.wasm_store_loaded();
      lastStore = s;
      return true;
    } catch (e) { return false; }
  }
  function storeSave() {
    const b = mem8().subarray(ex.wasm_store_ptr(), ex.wasm_store_ptr() + ex.wasm_store_size());
    let s = '';
    for (const x of b) s += String.fromCharCode(x);
    s = btoa(s);
    if (s !== lastStore) { try { localStorage.setItem(STORE_KEY, s); lastStore = s; } catch (e) { /* private mode */ } }
  }

  /* ------------------------------------------------------------------ audio */
  const WORKLET = `
class ValvetteOut extends AudioWorkletProcessor {
  constructor() { super(); this.q = []; this.c = null; this.pos = 0; this.used = 0; this.n = 0;
    this.step = 44100 / sampleRate; this.port.onmessage = (e) => this.q.push(e.data); }
  process(_, outs) {
    const L = outs[0][0], R = outs[0][1] || outs[0][0];
    for (let i = 0; i < L.length; i++) {
      if (!this.c || this.pos >= this.c.length / 2) {
        if (this.c) { this.pos -= this.c.length / 2; this.used += this.c.length / 2; }
        this.c = this.q.shift() || null;
        if (!this.c) { L[i] = R[i] = 0; this.pos = 0; continue; }
      }
      const j = Math.floor(this.pos), f = this.pos - j, c = this.c, n = c.length / 2, k = j + 1 < n ? j + 1 : j;
      L[i] = c[2 * j] + (c[2 * k] - c[2 * j]) * f;
      R[i] = c[2 * j + 1] + (c[2 * k + 1] - c[2 * j + 1]) * f;
      this.pos += this.step;
    }
    if (++this.n % 8 === 0) this.port.postMessage(this.used + Math.floor(this.pos));
    return true;
  }
}
registerProcessor('valvette-out', ValvetteOut);`;
  let ctx = null, node = null, spNode = null, spQueue = [], sent = 0, used = 0;
  let master = 100, masterGain = null;           // the MASTER knob, after everything (0..100, squared: an even turn)
  function outGain() {
    if (!masterGain) { masterGain = ctx.createGain(); masterGain.gain.value = (master / 100) ** 2; masterGain.connect(ctx.destination); }
    return masterGain;
  }
  const vol = 0.85;
  let idleT0 = performance.now(), idleSent = 0, rec = null;

  async function startAudio() {
    if (ctx) { if (ctx.state !== 'running') await ctx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext;
    try { ctx = new AC({ sampleRate: SR, latencyHint: 'interactive' }); } catch (e) { ctx = new AC(); }
    try {
      const url = URL.createObjectURL(new Blob([WORKLET], { type: 'application/javascript' }));
      await ctx.audioWorklet.addModule(url);
      node = new AudioWorkletNode(ctx, 'valvette-out', { numberOfInputs: 0, outputChannelCount: [2] });
      node.port.onmessage = (e) => { used = e.data; };
      node.connect(outGain());
    } catch (e) {                                  // no AudioWorklet: a ScriptProcessor pulls the same queue
      spNode = ctx.createScriptProcessor(4096, 0, 2);
      const step = SR / ctx.sampleRate; let c = null, pos = 0;
      spNode.onaudioprocess = (ev) => {
        const L = ev.outputBuffer.getChannelData(0), R = ev.outputBuffer.getChannelData(1);
        for (let i = 0; i < L.length; i++) {
          if (!c || pos >= c.length / 2) { if (c) { pos -= c.length / 2; used += c.length / 2; } c = spQueue.shift() || null; if (!c) { L[i] = R[i] = 0; pos = 0; continue; } }
          const j = Math.floor(pos); L[i] = c[2 * j]; R[i] = c[2 * j + 1]; pos += step;
        }
      };
      spNode.connect(outGain());
    }
    sent = used = 0;
    if (ctx.state !== 'running') await ctx.resume();
  }
  function renderChunk(send) {
    ex.wasm_step(Math.floor(performance.now()) >>> 0);
    const p = ex.wasm_audio_process(CHUNK);
    const pcm = new Int16Array(ex.memory.buffer, p, CHUNK * 2);
    if (!send) return;
    const f = new Float32Array(CHUNK * 2), g = vol / 32768;
    for (let i = 0; i < f.length; i++) f[i] = pcm[i] * g;
    if (rec) rec.push(Int16Array.from(pcm));
    if (node) node.port.postMessage(f, [f.buffer]); else spQueue.push(f);
    sent += CHUNK;
  }
  function pump() {
    if (!ex) return;
    if (ctx && ctx.state === 'running') {
      const target = (document.hidden ? 1.5 : spNode ? 0.25 : 0.08) * SR;
      let n = 0;
      while (sent - used < target && n++ < 64) renderChunk(true);
      if (n === 0) ex.wasm_step(Math.floor(performance.now()) >>> 0);
    } else {                                       // no sound yet: the firmware still runs in real time, silently
      const want = Math.floor((performance.now() - idleT0) / 1000 * SR);
      let n = 0;
      while (idleSent < want && n++ < 16) { renderChunk(false); idleSent += CHUNK; }
      if (idleSent < want) idleSent = want;
      if (n === 0) ex.wasm_step(Math.floor(performance.now()) >>> 0);
    }
  }
  let started = false;
  async function ensureAudio() {
    if (started && ctx && ctx.state === 'running') return;
    started = true;
    await startAudio();
    $('start-card').classList.add('done');
  }

  /* ------------------------------------------------------------------ sliders */
  const sliders = [];
  function slider(parent, pg, k, note, name) {
    const lbl = name || cstr(ex.wasm_knob_label(pg, k)), kind = ex.wasm_knob_kind(pg, k);
    if (!lbl) return;
    const id = `k${pg}-${k}`, d = document.createElement('div');
    d.className = 'sl';
    const max = ex.wasm_knob_max(pg, k), min = kind === 4 ? 39 : 0;   // (BPM: 39 is AUTO)
    d.innerHTML = `<label for="${id}"><span>${title(lbl)}</span><output id="${id}o"></output></label>` +
      `<input type="range" id="${id}" min="${min}" max="${max}" step="1">` + (note ? `<small>${note}</small>` : '');
    parent.appendChild(d);
    const inp = d.querySelector('input'), out = d.querySelector('output');
    const show = () => { const t = knobText(pg, k); out.textContent = t; inp.setAttribute('aria-valuetext', t); };
    inp.addEventListener('input', () => { knobSet(pg, k, +inp.value); show(); });
    sliders.push({ inp, pg, k, show, kind });
  }
  function syncSliders() {
    for (const s of sliders) {
      if (document.activeElement === s.inp) continue;
      let v = knob(s.pg, s.k);
      if (s.kind === 4 && v < 40) v = 39;
      if (+s.inp.value !== v) s.inp.value = v;
      s.show();
    }
  }
  const NOTES = {
    [`${PG.VOICE}-0`]: 'the shape of the valve\'s wave, round to sharp', [`${PG.VOICE}-1`]: 'an octave below, under the tone',
    [`${PG.VOICE}-2`]: 'two octaves below', [`${PG.VOICE}-3`]: 'a tube never sits quite still',
    [`${PG.TOUCH}-1`]: 'the percussion wire: the note dies away while held (banjo, mandolin)', [`${PG.TOUCH}-3`]: 'slide from note to note',
    [`${PG.VIB}-0`]: 'the hand vibrato: it starts after a moment, as a player\'s hand does', [`${PG.VIB}-2`]: 'the later models\' steady machine vibrato',
    [`${PG.CAB}-2`]: 'louder is warmer', [`${PG.CAB}-3`]: 'the small cabinet speaker',
    [`${PG.TABS}-0`]: 'the BRIGHT tab\'s edge, and the whole tone\'s', [`${PG.TABS}-1`]: 'the wooden box\'s warmth', [`${PG.TABS}-2`]: 'breath in the tone',
    [`${PG.TABS}-3`]: 'a vowel that opens as you press', [`${PG.PLAY}-1`]: 'how much a fresh note swells in by itself',
    [`${PG.OCTAVES}-0`]: 'fine tuning, ±50 cents from A440, for playing along with a record or a piano', [`${PG.OCTAVES}-2`]: 'the octave above sounds with every note, as the coupler stops on some Ondiolines did', [`${PG.OCTAVES}-3`]: 'two octaves above',
    [`${PG.MORE}-0`]: 'a held note strums again and again (mandolin)', [`${PG.GLOBAL}-1`]: 'how the sprung key wobbles: loose to tight',
    [`${PG.GLOBAL}-0`]: 'the MIDI channel Valvette listens on and plays on',
  };
  function buildSound() {
    const GROUPS = [
      [PG.VOICE, 'Voice (EDIT)', [0, 1, 2, 3]], [PG.OCTAVES, 'Tune and octave couplers (EDIT twice)', [0, 2, 3]], [PG.TABS, 'Tone (HOME twice)', [0, 1, 2, 3]],
      [PG.TOUCH, 'Touch (ENV)', [0, 1, 2, 3]], [PG.VIB, 'Vibrato (LFO)', [0, 1, 2, 3]],
      [PG.CAB, 'Cabinet (FX)', [0, 1, 2, 3]], [PG.PLAY, 'Press (HOME)', [1]],
      [PG.MORE, 'Repeat (ARP)', [0, 1]], [PG.GLOBAL, 'Global (GLO)', [0, 1]],
    ];
    const box = $('sound');
    for (const [pg, name, ks] of GROUPS) {
      const g = document.createElement('div'); g.className = 'group';
      g.innerHTML = `<h3>${name}</h3>`;
      const s = document.createElement('div'); s.className = 'sliders'; g.appendChild(s);
      for (const k of ks) slider(s, pg, k, NOTES[`${pg}-${k}`]);
      box.appendChild(g);
    }
    slider($('band'), PG.BAND, 1, 'AUTO: the tune\'s own key');
    slider($('band'), PG.BAND, 2, 'AUTO: the tune\'s own tempo');
    slider($('band'), PG.BAND, 3, 'TUNE: Valvette plays the tune. SOLO: the band plays and you play the tune. CALL: Valvette plays two bars, you answer with two.');
    for (let k = 0; k < 4; k++) slider($('mix'), PG.MIX, k);
    slider($('mix'), PG.PLAY, 3);
  }

  /* ------------------------------------------------------------------ models, presets, styles */
  function buildChoices() {
    const models = $('models');
    for (let m = 0; m < 6; m++) {
      const l = document.createElement('label');
      l.innerHTML = `<input type="radio" name="model" value="${m}"><span>${title(text(4, m))}</span>`;
      models.appendChild(l);
    }
    models.addEventListener('change', (e) => { ex.wasm_select_preset(+e.target.value * 4 + (get(11) % 4)); afterPreset(); });
    const ps = $('preset');
    for (let m = 0; m < 6; m++) {
      const og = document.createElement('optgroup'); og.label = title(text(4, m));
      for (let i = m * 4; i < m * 4 + 4; i++) og.appendChild(new Option(title(text(8, i)), String(i)));
      ps.appendChild(og);
    }
    ps.addEventListener('change', () => { ex.wasm_select_preset(+ps.value); afterPreset(); });
    const styles = $('styles');
    for (let s = 0; s < 6; s++) {
      const l = document.createElement('label');
      l.innerHTML = `<input type="radio" name="style" value="${s}"><span>${title(text(1, s))}</span>`;
      styles.appendChild(l);
    }
    styles.addEventListener('change', (e) => { knobSet(PG.BAND, 0, +e.target.value); setTimeout(() => facts(true), 150); });
    $('next').addEventListener('change', (e) => knobSet(PG.GLOBAL, 3, e.target.checked ? 1 : 0));
    $('autoplay').addEventListener('change', (e) => knobSet(PG.GLOBAL, 2, e.target.checked ? 0 : 1));   // START: PLAY or QUIET
    const kn = $('knee');
    kn.addEventListener('input', () => { ex.wasm_knee(+kn.value); kn.setAttribute('aria-valuetext', `${Math.round(+kn.value * 100 / 127)} percent`); });
  }
  function afterPreset() { syncSliders(); syncTabs(); facts(true); buildKeys(); }

  /* ------------------------------------------------------------------ tabs and moves */
  const tabEls = [], tabAmt = [];
  function buildTabs() {
    const box = $('tabs');
    for (let t = 0; t < get(30); t++) {
      const b = document.createElement('button');
      b.type = 'button'; b.className = 'tab'; b.setAttribute('aria-pressed', 'false');
      b.innerHTML = `<span class="rk" aria-hidden="true"></span><span>${title(text(3, t))}</span>`;
      b.addEventListener('click', () => { ensureAudio(); if (!(get(8) >> t & 1)) ex.wasm_tabcut_set(t, 0); ex.wasm_toggle_tab(t); syncTabs(); setTimeout(() => { const tt = text(11); if (/SIX|6/.test(tt)) announce('Six tabs are already down: lift one first.'); }, 30); });
      const w = document.createElement('div'); w.className = 'tabw';
      const r = document.createElement('input');
      r.type = 'range'; r.min = 10; r.max = 100; r.step = 5; r.className = 'tabamt';
      r.setAttribute('aria-label', `${title(text(3, t))}: how far it is pulled`);
      r.addEventListener('input', () => { ex.wasm_tabcut_set(t, Math.round(127 - +r.value * 127 / 100)); r.setAttribute('aria-valuetext', `${r.value} percent`); });
      w.appendChild(b); w.appendChild(r); box.appendChild(w); tabEls.push(b); tabAmt.push(r);
    }
  }
  function syncTabs() {
    const m = get(8); let n = 0;
    tabEls.forEach((b, t) => {
      const on = !!(m >> t & 1); if (on) n++; b.setAttribute('aria-pressed', on ? 'true' : 'false');
      const r = tabAmt[t], pct = Math.round((127 - ex.wasm_tabcut(t)) * 100 / 127 / 5) * 5;
      r.disabled = !on;
      if (document.activeElement !== r && +r.value !== pct) { r.value = pct; r.setAttribute('aria-valuetext', `${pct} percent`); }
    });
    $('tabs-count').textContent = `${n} of 6 down`;
  }
  const MOVES = [
    ['Swell', 'the knee, all the way'], ['Shake', 'a wide, fast vibrato'], ['Fall', 'the note falls away'],
    ['Scoop', 'every note slides up into place (toggle)', true], ['Echoes', 'the echo keeps going'], ['Hush', 'the band steps back'],
    ['Strike', 'every note struck on the wire, any preset (FM-1: SEL + OCT−)']];
  const moveEls = [];
  function buildMoves() {
    const box = $('moves');
    MOVES.forEach(([name, what, toggle], i) => {
      const b = document.createElement('button');
      b.type = 'button'; b.setAttribute('aria-pressed', 'false');
      b.innerHTML = `<b>${name}</b><small><span class="vh">: </span>${what}</small>`;
      const down = () => { ensureAudio(); if (toggle) { ex.wasm_perf(i, 1); ex.wasm_perf(i, 0); return; } ex.wasm_perf(i, 1); b.setAttribute('aria-pressed', 'true'); };
      const up = () => { if (toggle) return; ex.wasm_perf(i, 0); b.setAttribute('aria-pressed', 'false'); };
      b.addEventListener('pointerdown', (e) => { e.preventDefault(); b.setPointerCapture(e.pointerId); down(); });
      for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, up);
      b.addEventListener('keydown', (e) => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); down(); } });
      b.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') up(); });
      if (toggle) b.dataset.toggle = '1';
      box.appendChild(b); moveEls.push(b);
    });
    $('btn-wobble').addEventListener('click', () => { ensureAudio(); ex.wasm_wobble_kick(3); });
    $('btn-hold').addEventListener('click', () => { ensureAudio(); ex.wasm_hold(get(33) ? 0 : 1); syncExtras(); announce(get(33) ? 'Hold on: notes keep sounding until the next one.' : 'Hold off.'); });
  }

  /* ------------------------------------------------------------------ tab sets, tempo, the theme */
  function buildExtras() {
    const box = $('sets');
    for (let i = 0; i < 4; i++) {
      const d = document.createElement('div'); d.className = 'set';
      d.innerHTML = `<b>Set ${i + 1}</b><span class="what"></span><div><button type="button" data-a="use" aria-label="Use tab set ${i + 1}">Use</button><button type="button" data-a="keep" aria-label="Keep the tabs now as set ${i + 1}">Keep the tabs now</button></div>`;
      const [use, keep] = d.querySelectorAll('button');
      use.addEventListener('click', () => { ensureAudio(); ex.wasm_tabset_use(i); syncTabs(); syncExtras(); announce(get(38 + i) ? `Tab set ${i + 1}.` : `Tab set ${i + 1} is empty: keep one first.`); });
      keep.addEventListener('click', () => { ex.wasm_tabset_keep(i); syncExtras(); storeSave(); announce(`The tabs now are kept as set ${i + 1}.`); });
      box.appendChild(d);
    }
    $('btn-tap').addEventListener('click', () => { ensureAudio(); ex.wasm_tap(); setTimeout(() => { syncSliders(); facts(true); const t = text(11); if (/TEMPO/.test(t)) announce(title(t)); }, 30); });
    $('btn-auto').addEventListener('click', () => { knobSet(PG.BAND, 2, 0); syncSliders(); facts(true); announce('The tune\'s own tempo.'); });
    $('countin').addEventListener('change', (e) => knobSet(PG.MORE, 2, e.target.checked ? 1 : 0));
    $('theme-on').addEventListener('change', (e) => { settle(); knobSet(PG.MORE, 3, e.target.checked ? 1 : 0); syncExtras(); });
    $('btn-theme').addEventListener('click', async () => { await ensureAudio(); settle(); ex.wasm_theme_rec(); syncExtras(); });
    $('btn-theme-forget').addEventListener('click', () => { settle(); ex.wasm_theme_forget(); syncExtras(); storeSave(); announce('The theme is forgotten.'); });
  }
  let lastRec = 0;
  function syncExtras() {
    const hold = !!get(33);
    $('btn-hold').setAttribute('aria-pressed', hold ? 'true' : 'false');
    for (let i = 0; i < 4; i++) {
      const v = get(38 + i), el = $('sets').children[i];
      if (!el) continue;
      const names = []; for (let t = 0; t < 12; t++) if (v & (1 << t)) names.push(title(text(3, t)));
      el.querySelector('.what').textContent = !v ? 'empty' : names.length ? names.join(', ') : 'no tabs (the plain tone)';
      el.querySelector('button[data-a="use"]').disabled = !v;
    }
    if (document.activeElement !== $('countin')) $('countin').checked = !!knob(PG.MORE, 2);
    const rs = get(34), has = !!get(36), b = $('btn-theme'), st = $('theme-state');
    $('theme-on').checked = has && !!get(37); $('theme-on').disabled = !has;
    $('btn-theme-forget').disabled = !has;
    b.setAttribute('aria-pressed', rs === 1 || rs === 2 ? 'true' : 'false');
    b.textContent = rs === 1 ? 'Waiting for the bar line (cancel)' : rs === 2 ? 'Recording two bars (cancel)' : has ? 'Record a new theme' : 'Record a theme';
    if (rs !== lastRec) {
      if (rs === 1) st.textContent = 'Get ready: the two bars start on the next bar line.';
      else if (rs === 2) st.textContent = 'Recording: play your two bars now.';
      else if (/NOT KEPT/.test(text(11))) st.textContent = 'Stopped: nothing changed.';
      else if (/NO THEME/.test(text(11))) st.textContent = 'No notes were heard, so nothing changed.';
      else if (lastRec === 2 || lastRec === 3) st.textContent = has ? 'Kept. Every A section of the tune now begins with your theme, in the tune\'s key (on this FM-1 or in this browser; the tune code does not carry it).' : 'No notes were heard, so nothing changed.';
      if (rs === 2 || (rs === 0 && lastRec)) announce(st.textContent);
      lastRec = rs;
    }
  }

  /* ------------------------------------------------------------------ the keyboard: press into it, push it sideways */
  const kbd = $('kbd'), keyEls = [];
  const BLACK = [1, 3, 6, 8, 10];                  // semitones above F: F# G# A# C# D#
  const portrait = matchMedia('(orientation: portrait)');
  let quarter = false, oct = 0;
  // a key's pitch in quarter tones (MIDI x 2); the quarter-tone model steps a quarter tone a key, C4 stays C4
  const keyQ = (k) => (quarter ? 120 + (k - 7) : (53 + k) * 2) + oct * 24;
  function buildKeys() {                         // portrait: C4 to C5, 13 wide keys; landscape: F3 to F5, 25
    quarter = !!get(23);
    kbd.textContent = ''; keyEls.length = 0;
    const lo = portrait.matches ? 7 : 0, hi = portrait.matches ? 19 : 24, whites = [];
    for (let k = lo; k <= hi; k++) if (!BLACK.includes(k % 12)) whites.push(k);
    const ww = 100 / whites.length;
    for (let k = lo, wi = 0; k <= hi; k++) {
      const el = document.createElement('div');
      const at = (f) => `calc(6px + (100% - 12px) * ${f / 100})`;   // (inside the 6 px walnut cheek)
      if (BLACK.includes(k % 12)) { el.className = 'b'; el.style.left = at((wi - 0.32) * ww); el.style.width = `calc((100% - 12px) * ${ww * 0.64 / 100})`; }
      else { el.className = 'w'; el.style.left = at(wi * ww); el.style.width = `calc((100% - 12px) * ${ww / 100} - 2px)`; wi++; }
      el.dataset.k = k;
      if (quarter) el.title = `${(k - 7) >= 0 ? '+' : '−'}${Math.abs(k - 7) / 2} steps from C4`;
      kbd.appendChild(el); keyEls[k] = el;
    }
    kbd.classList.toggle('quarter', quarter);
    ribLo = 53 + lo; ribN = hi - lo + 1;
    ribbon.textContent = '';
    for (let i = 0; i < ribN; i++) {
      const n = ribLo + i, t = document.createElement('div');
      t.className = (n % 12 === 0 ? 't c' : 't') + (i > ribN * 0.85 ? ' end' : '');
      t.style.left = `${(i + 0.5) * 100 / ribN}%`;
      if (n % 12 === 0) t.innerHTML = `<span>C${Math.floor(n / 12) - 1 + oct}</span>`;
      ribbon.appendChild(t);
    }
    ribbon.appendChild(ribF);
    kbd.setAttribute('aria-label', `Keyboard, ${portrait.matches ? 'C4 to C5' : 'F3 to F5'}${quarter ? ', in quarter tones: each key is a quarter tone above the last' : ''}. Focus it and use your computer keys.`);
  }
  portrait.addEventListener('change', () => { allOff(); buildKeys(); });

  // the ribbon: one finger, one unbroken glide over the same notes as the keys below it
  const ribbon = $('ribbon'), ribF = document.createElement('div');
  ribF.className = 'f';
  let ribLo = 60, ribN = 13, ribId = null;
  const ribPitch = (x) => {
    const r = ribbon.getBoundingClientRect(), f = Math.max(0, Math.min(1, (x - r.left) / r.width));
    ribF.style.left = `${f * 100}%`;
    return Math.round((ribLo + oct * 12 - 0.5 + f * ribN) * 1024);
  };
  ribbon.addEventListener('pointerdown', (e) => {
    e.preventDefault(); ensureAudio();
    try { ribbon.setPointerCapture(e.pointerId); } catch (err) { /* (old browsers) */ }
    ribId = e.pointerId; ribbon.classList.add('on'); letGo();
    ex.wasm_ribbon(1, ribPitch(e.clientX));
  });
  ribbon.addEventListener('pointermove', (e) => { if (e.pointerId === ribId) ex.wasm_ribbon(1, ribPitch(e.clientX)); });
  const ribUp = (e) => { if (e.pointerId !== ribId) return; ribId = null; ribbon.classList.remove('on'); ex.wasm_ribbon(0, 0); };
  for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) ribbon.addEventListener(ev, ribUp);
  // with the keyboard: the arrows glide a semitone (Shift: an octave), Escape, Enter or leaving it lets go
  let ribKey = null;
  const ribKeyOff = () => { if (ribKey === null) return; ribKey = null; ribbon.classList.remove('on'); ex.wasm_ribbon(0, 0); };
  ribbon.addEventListener('keydown', (e) => {
    const d = { ArrowLeft: -1, ArrowRight: 1, ArrowDown: -1, ArrowUp: 1 }[e.key];
    if (d) {
      e.preventDefault(); ensureAudio();
      const first = ribKey === null;
      ribKey = first ? (ribLo + oct * 12 + Math.floor(ribN / 2)) * 1024 : ribKey + d * (e.shiftKey ? 12 : 1) * 1024;
      ribKey = Math.max((ribLo + oct * 12) * 1024, Math.min((ribLo + oct * 12 + ribN - 1) * 1024, ribKey));
      ribF.style.left = `${((ribKey / 1024 - ribLo - oct * 12 + 0.5) / ribN) * 100}%`;
      ribbon.classList.add('on'); ex.wasm_ribbon(1, ribKey);
    } else if (e.key === 'Escape' || e.key === 'Enter' || e.key === ' ') { e.preventDefault(); ribKeyOff(); }
  });
  ribbon.addEventListener('blur', ribKeyOff);

  // the lead is one voice (as the Ondioline's): the newest finger plays, and only its hand shapes the tone
  const fingers = new Map();                       // pointerId -> { k, q, x0, y0, h, pressed }
  let lastFinger = null;
  function noteOn(q) { ensureAudio(); ex.wasm_note_q(1, q); }
  function noteOff(q) { ex.wasm_note_q(0, q); }
  function keyLit() { keyEls.forEach((el, k) => { if (!el) return; let on = false; for (const f of fingers.values()) if (f.k === k) on = true; if (kbdKeys.has(k)) on = true; el.classList.toggle('on', on); }); }
  function handFrom(f, x, y) {
    const dy = f.y0 - y, dx = x - f.x0;
    if (!f.pressed && Math.abs(dy) > 6) f.pressed = true;
    if (f.pressed) ex.wasm_press(Math.max(0, Math.min(127, Math.round(80 + dy * 127 / Math.max(50, f.h * 0.6)))));
    ex.wasm_wobble_hold(Math.max(-100, Math.min(100, Math.round(dx * 1.6))));
  }
  function letGo() { ex.wasm_press(255); ex.wasm_wobble_hold(0); }   // (the spring takes it home)
  kbd.addEventListener('pointerdown', (e) => {
    const k = +e.target.dataset.k; if (isNaN(k)) return;
    e.preventDefault(); kbd.focus({ preventScroll: true });
    try { kbd.setPointerCapture(e.pointerId); } catch (err) { /* (an old browser: the move events still come) */ }
    const f = { k, q: keyQ(k), x0: e.clientX, y0: e.clientY, h: e.target.getBoundingClientRect().height, pressed: false };
    fingers.set(e.pointerId, f); lastFinger = e.pointerId;
    letGo(); noteOn(f.q); keyLit();
  });
  kbd.addEventListener('pointermove', (e) => { const f = fingers.get(e.pointerId); if (f && e.pointerId === lastFinger) handFrom(f, e.clientX, e.clientY); });
  const ptrUp = (e) => {
    const f = fingers.get(e.pointerId); if (!f) return;
    fingers.delete(e.pointerId); noteOff(f.q);
    if (e.pointerId === lastFinger) { letGo(); lastFinger = fingers.size ? [...fingers.keys()].pop() : null; }
    keyLit();
  };
  for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) kbd.addEventListener(ev, ptrUp);
  document.addEventListener('contextmenu', (e) => { if (e.target.closest('button, .kbd, .ribbon, .knob, #screen')) e.preventDefault(); });
  // the computer keys: A..K play, the arrows press and bend while a key is down
  const KEYMAP = { a: 7, w: 8, s: 9, e: 10, d: 11, f: 12, t: 13, g: 14, y: 15, h: 16, u: 17, j: 18, k: 19, o: 20, l: 21, p: 22, ';': 23 };
  const kbdKeys = new Map(); let kPress = 80, kBend = 0;
  kbd.addEventListener('keydown', (e) => {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    const key = e.key.toLowerCase();
    if (key === 'z' || key === 'x') { e.preventDefault(); if (!e.repeat) { oct = Math.max(-3, Math.min(3, oct + (key === 'z' ? -1 : 1))); announce(oct ? `Octave ${oct > 0 ? '+' : ''}${oct}` : 'Octave 0'); } return; }
    const arrow = { ArrowUp: [8, 0], ArrowDown: [-8, 0], ArrowLeft: [0, -20], ArrowRight: [0, 20] }[e.key];
    if (arrow) {
      if (!kbdKeys.size) return;
      e.preventDefault();
      kPress = Math.max(0, Math.min(127, kPress + arrow[0])); kBend = Math.max(-100, Math.min(100, kBend + arrow[1]));
      if (arrow[0]) ex.wasm_press(kPress); if (arrow[1]) ex.wasm_wobble_hold(kBend);
      return;
    }
    const k = KEYMAP[key];
    if (k === undefined) return;
    e.preventDefault();
    if (e.repeat || kbdKeys.has(k)) return;
    const q = keyQ(k); kbdKeys.set(k, q); kPress = 80; kBend = 0; letGo(); noteOn(q); keyLit();
  });
  kbd.addEventListener('keyup', (e) => {
    const k = KEYMAP[e.key.toLowerCase()]; if (k === undefined || !kbdKeys.has(k)) return;
    noteOff(kbdKeys.get(k)); kbdKeys.delete(k); if (!kbdKeys.size) letGo(); keyLit();
  });
  function allOff() { if (ribId !== null) { ribId = null; ribbon.classList.remove('on'); ex.wasm_ribbon(0, 0); } for (const f of fingers.values()) noteOff(f.q); for (const q of kbdKeys.values()) noteOff(q); fingers.clear(); kbdKeys.clear(); letGo(); keyLit(); }
  kbd.addEventListener('blur', () => { for (const q of kbdKeys.values()) noteOff(q); kbdKeys.clear(); if (!fingers.size) letGo(); keyLit(); });

  /* ------------------------------------------------------------------ the FM-1's own controls */
  /* the MASTER knob: the studio's loudness only (recordings are taken before it) */
  function setMaster(v) {
    master = Math.max(0, Math.min(100, v));
    if (masterGain) masterGain.gain.setTargetAtTime((master / 100) ** 2, ctx.currentTime, 0.01);
  }
  /* laid out as on the FM-1: the octave pair left of the screen, the other twelve in two rows of six at the right */
  const FM_OCT = [['OCT−', 0], ['OCT+', 1]];
  const FM_BTN = [['FX', 2], ['SEL', 3], ['ENV', 4], ['LFO', 5], ['EDIT', 6], ['GLO', 7],
    ['HOME', 8], ['SAVE', 9], ['ARP', 10], ['SEQ', 11], ['PLAY', 12], ['REC', 13]];
  const ENC = { SELECT: 0, ALGORITHM: 1, KNOB1: 2, PRESETS: 6, MASTER: 'master' };
  const knobEls = [];
  function knobWidget(parent, enc, name, isEnc) {
    const d = document.createElement('div');
    d.className = 'knob' + (isEnc ? ' enc' : '');
    d.innerHTML = `<div class="name"></div><div class="dial" role="slider" tabindex="0"></div><div class="val"></div>` +
      `<div class="pm"><button type="button" aria-label="turn left">−</button><button type="button" aria-label="turn right">+</button></div>`;
    parent.appendChild(d);
    const dial = d.querySelector('.dial'), [minus, plus] = d.querySelectorAll('button');
    const turn = (n) => { ensureAudio(); if (enc === ENC.MASTER) setMaster(master + 4 * n); else ex.wasm_turn_enc(enc, n); };
    minus.addEventListener('click', () => turn(-1)); plus.addEventListener('click', () => turn(1));
    dial.addEventListener('keydown', (e) => {
      const n = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 5, PageDown: -5 }[e.key];
      if (n) { e.preventDefault(); turn(n); }
    });
    dial.addEventListener('wheel', (e) => { e.preventDefault(); turn(e.deltaY < 0 ? 1 : -1); }, { passive: false });
    let y0 = null;
    dial.addEventListener('pointerdown', (e) => { dial.setPointerCapture(e.pointerId); y0 = e.clientY; });
    dial.addEventListener('pointermove', (e) => { if (y0 === null) return; const n = Math.trunc((y0 - e.clientY) / 8); if (n) { turn(n); y0 -= n * 8; } });
    dial.addEventListener('pointerup', () => { y0 = null; });
    knobEls.push({ d, dial, enc, name, isEnc });
  }
  function buildFm() {
    for (let k = 0; k < 4; k++) knobWidget($('knobs'), ENC.KNOB1 + k, null, false);
    /* left of the screen, two by two: MASTER, SELECT / PRESETS, ALGORITHM */
    knobWidget($('encs'), ENC.MASTER, 'MASTER', true);
    knobWidget($('encs'), ENC.SELECT, 'MODEL', true);
    knobWidget($('encs'), ENC.PRESETS, 'PRESET', true);
    knobWidget($('encs'), ENC.ALGORITHM, 'WOBBLE', true);
    fmButtons($('octbtns'), FM_OCT);
    fmButtons($('fmbtns'), FM_BTN);
  }
  function fmButtons(parent, list) {
    for (const [lbl, id] of list) {
      const b = document.createElement('button');
      b.type = 'button'; b.textContent = lbl; b.dataset.id = id;
      const down = () => { ensureAudio(); ex.wasm_set_btn(id, 1); b.classList.add('held'); };
      const up = () => { ex.wasm_set_btn(id, 0); b.classList.remove('held'); };
      b.addEventListener('pointerdown', (e) => { e.preventDefault(); b.setPointerCapture(e.pointerId); down(); });
      for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, up);
      b.addEventListener('keydown', (e) => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); down(); } });
      b.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') up(); });
      b.addEventListener('blur', () => { if (b.classList.contains('held')) up(); });
      parent.appendChild(b);
    }
  }
  function updateFm() {
    const pg = get(9);
    for (const k of knobEls) {
      let name = k.name, val = '', ang = 0;
      if (!k.isEnc) {
        const i = k.enc - ENC.KNOB1;
        name = cstr(ex.wasm_knob_label(pg, i)) || '—';
        val = knobText(pg, i);
        const max = ex.wasm_knob_max(pg, i) || 1;
        ang = -135 + 270 * Math.min(1, knob(pg, i) / max);
      } else if (k.enc === ENC.MASTER) { val = String(master); ang = -135 + 2.7 * master; }
      else if (k.enc === ENC.SELECT && pg === PG.CODE) { name = 'PLACE'; val = ''; }
      else if (k.enc === ENC.ALGORITHM && pg === PG.CODE) { name = 'CHARACTER'; val = ''; }
      else if (k.enc === ENC.SELECT && pg === PG.BOOK) { name = 'SLOT'; val = knobText(pg, 0); ang = -135 + 270 * knob(pg, 0) / 7; }
      else if (k.enc === ENC.SELECT) { val = text(4, get(10)); ang = -135 + 54 * get(10); }
      else if (k.enc === ENC.ALGORITHM) { const w = get(43) - 128; val = Math.abs(w) > 3 ? 'wobbling' : 'flick the key'; ang = w * 1.2; }
      else { val = text(8, get(11)); ang = -135 + 270 * get(11) / 23; }
      if (k.d.dataset.v !== name + val) {
        k.d.dataset.v = name + val;
        k.d.querySelector('.name').textContent = name;
        k.d.querySelector('.val').textContent = val;
        k.d.classList.toggle('long', val.length > 10);
        k.dial.setAttribute('aria-label', name);
        k.dial.setAttribute('aria-valuetext', val || 'not used on this page');
        k.d.querySelectorAll('.pm button').forEach((b, j) => b.setAttribute('aria-label', `${name}: turn ${j ? 'right' : 'left'}`));
      }
      k.dial.style.setProperty('--a', `${ang}deg`);
      const range = !k.isEnc ? [0, ex.wasm_knob_max(pg, k.enc - ENC.KNOB1), knob(pg, k.enc - ENC.KNOB1)]
        : k.enc === ENC.MASTER ? [0, 100, master]
        : k.enc === ENC.SELECT ? (pg === PG.BOOK ? [0, 7, knob(pg, 0)] : [0, 5, get(10)])
        : k.enc === ENC.PRESETS ? [0, 23, get(11)] : [-128, 128, get(43) - 128];
      if (k.dial.getAttribute('aria-valuenow') !== String(range[2])) {
        k.dial.setAttribute('aria-valuemin', range[0]); k.dial.setAttribute('aria-valuemax', range[1]); k.dial.setAttribute('aria-valuenow', range[2]);
      }
    }
  }

  /* ------------------------------------------------------------------ the songbook */
  const book = $('book');
  let bookUndo = null, lastBook = '';
  function drawBook() {
    book.textContent = '';
    for (let i = 0; i < get(26); i++) {
      const code = ex.wasm_code(1 + i), li = document.createElement('li');
      const ct = code ? codeText(code) : '';
      const undo = !code && bookUndo && bookUndo.slot === i;
      li.innerHTML = undo
        ? `<span class="small">Tune ${i + 1} (${codeText(bookUndo.code)}) taken out</span><div class="btns"><button type="button" data-a="undo" aria-label="Undo: put ${codeText(bookUndo.code)} back in slot ${i + 1}">Undo</button>` +
          `<button type="button" data-a="keep" aria-label="Keep the current tune in slot ${i + 1}">Keep here</button></div>`
        : code
        ? `<span class="code">${ct}</span><span class="small">${title(text(1, ex.wasm_code_style(code)))}</span><div class="btns">` +
          `<button type="button" data-a="play" aria-label="Play tune ${i + 1}, ${ct}">Play</button>` +
          `<button type="button" data-a="keep" aria-label="Replace tune ${i + 1} with the current tune">Keep here</button>` +
          `<button type="button" data-a="empty" aria-label="Take tune ${i + 1} (${ct}) out">Take out</button></div>`
        : `<span class="small">Slot ${i + 1} is empty</span><div class="btns"><button type="button" data-a="keep" aria-label="Keep the current tune in slot ${i + 1}">Keep here</button></div>`;
      li.querySelectorAll('button').forEach((b) => b.addEventListener('click', () => {
        const focusAfter = (a) => { const n = book.children[i] && book.children[i].querySelector(`button[data-a="${a}"]`); if (n) n.focus(); };
        if (b.dataset.a === 'play') { ensureAudio(); loadCode(code, 1); }
        else if (b.dataset.a === 'empty') {
          if (bookUndo) clearTimeout(bookUndo.timer);
          bookUndo = { slot: i, code, timer: setTimeout(() => { bookUndo = null; drawBook(); }, 8000) };
          ex.wasm_book_set(i, 0); drawBook(); storeSave(); focusAfter('undo');
          announce(`Tune ${i + 1} taken out. Undo is there for a few seconds.`);
        } else if (b.dataset.a === 'undo') {
          clearTimeout(bookUndo.timer);
          ex.wasm_book_set(i, bookUndo.code); bookUndo = null; drawBook(); storeSave(); focusAfter('play');
          announce(`Tune ${i + 1} is back.`);
        } else {
          if (bookUndo && bookUndo.slot === i) { clearTimeout(bookUndo.timer); bookUndo = null; }
          ex.wasm_book_keep(i); drawBook(); storeSave(); announce(`Kept in slot ${i + 1}.`);
        }
      }));
      book.appendChild(li);
    }
    lastBook = bookSig();
  }
  const bookSig = () => { let s = ''; for (let i = 0; i < get(26); i++) s += ex.wasm_code(1 + i) + ','; return s; };

  /* ------------------------------------------------------------------ facts, caption, screen */
  let lastCap = '', lastFacts = '';
  function caption(force) {
    const t = text(11), s = t ? title(t) : text(10);
    if (force || s !== lastCap) { $('caption').textContent = s; lastCap = s; }
  }
  function facts(force) {
    const code = curCode(), playing = get(0), bar = get(6), sec = get(17), ch = get(32);
    const where = playing && bar ? `${title(text(2, sec))}, bar ${bar} of ${get(7)}` : 'stopped';
    const sig = [code, playing, bar, ch, get(10), get(11), get(14), get(12), get(13), get(4)].join(',');
    if (!force && sig === lastFacts) return;
    lastFacts = sig;
    $('f-style').textContent = title(text(1, get(14)));
    $('f-key').textContent = `${text(5, get(12))} ${get(13) ? 'minor' : 'major'}`;
    $('f-bpm').textContent = `${get(4)} bpm`;
    $('f-where').textContent = where;
    $('f-chord').textContent = playing && ch !== 255 ? text(7, ch) : '-';
    if (document.activeElement !== $('code') && code) $('code').value = codeText(code);
    const pb = $('btn-play');
    pb.textContent = playing ? 'Stop' : 'Play';
    pb.setAttribute('aria-pressed', playing ? 'true' : 'false');
    $('models').querySelectorAll('input').forEach((r) => { r.checked = +r.value === get(10); });
    $('styles').querySelectorAll('input').forEach((r) => { r.checked = +r.value === knob(PG.BAND, 0); });
    $('preset').value = String(get(11));
    $('next').checked = !!knob(PG.GLOBAL, 3);
    $('autoplay').checked = !knob(PG.GLOBAL, 2);
    if (document.activeElement !== $('knee')) { $('knee').value = knob(PG.PLAY, 0); $('knee').setAttribute('aria-valuetext', `${knobText(PG.PLAY, 0)} percent`); }
    const sc = moveEls[3]; if (sc) sc.setAttribute('aria-pressed', get(20) ? 'true' : 'false');
    if (!!get(23) !== quarter) buildKeys();
    $('screen').setAttribute('aria-label', `The FM-1 screen: ${title(text(4, get(10)))}, ${title(text(8, get(11)))}. ${playing ? `${title(text(1, get(14)))}, ${where}.` : 'The band is stopped.'} Tune code ${codeText(code)}.`);
    caption(true);
  }
  const scr = $('screen'), sx = scr.getContext('2d'), simg = sx.createImageData(240, 240);
  function drawScreen() {
    simg.data.set(new Uint8Array(ex.memory.buffer, ex.wasm_fb_rgba(), 240 * 240 * 4));
    sx.putImageData(simg, 0, 0);
  }

  /* ------------------------------------------------------------------ recording */
  function wavFile(parts) {
    const n = parts.reduce((a, p) => a + p.length, 0), buf = new ArrayBuffer(44 + n * 2), v = new DataView(buf);
    const w = (o, s) => { for (let i = 0; i < s.length; i++) v.setUint8(o + i, s.charCodeAt(i)); };
    w(0, 'RIFF'); v.setUint32(4, 36 + n * 2, true); w(8, 'WAVEfmt '); v.setUint32(16, 16, true); v.setUint16(20, 1, true);
    v.setUint16(22, 2, true); v.setUint32(24, SR, true); v.setUint32(28, SR * 4, true); v.setUint16(32, 4, true); v.setUint16(34, 16, true);
    w(36, 'data'); v.setUint32(40, n * 2, true);
    let o = 44; for (const p of parts) for (let i = 0; i < p.length; i++, o += 2) v.setInt16(o, Math.round(p[i] * vol), true);
    return new Blob([buf], { type: 'audio/wav' });
  }
  async function mp3File(parts, progress) {   // in slices, so the sound keeps playing while it encodes
    const enc = new window.lamejs.Mp3Encoder(2, SR, 192), out = [], F = 1152;
    const n = parts.reduce((a, p) => a + p.length, 0) / 2, L = new Int16Array(n), R = new Int16Array(n);
    let j = 0; for (const p of parts) for (let i = 0; i < p.length; i += 2, j++) { L[j] = Math.round(p[i] * vol); R[j] = Math.round(p[i + 1] * vol); }
    for (let i = 0; i < n; i += F) {
      const b = enc.encodeBuffer(L.subarray(i, i + F), R.subarray(i, i + F)); if (b.length) out.push(b);
      if ((i / F) % 20 === 19) { progress(i / n); await new Promise((r) => setTimeout(r, 0)); }
    }
    out.push(enc.flush());
    return new Blob(out, { type: 'audio/mpeg' });
  }
  async function saveFile(blob, name) {
    if (ART) {                               // the Claude viewer saves through its own downloads (MP3 only)
      const dl = window.claude && await window.claude.use('downloads');
      if (!dl) throw new Error('saving is not available here');
      await dl.save({ filename: name, data: blob });
      return;
    }
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob); a.download = name; a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 60000);
  }

  /* ------------------------------------------------------------------ wiring */
  // the audio takes a new tune between blocks: let it take any waiting one first, so this one is not dropped
  function settle() { for (let i = 0; i < 64 && ex.wasm_seq_busy(); i++) renderChunk(false); }
  function loadCode(c, play) { settle(); ex.wasm_load_code(c, play); }
  function loadFromHash() {
    const m = /tune[=-]([0-9A-Za-z]{3}-?[0-9A-Za-z]{4})/.exec(location.hash);
    if (!m) return false;
    const c = parseCode(m[1]);
    if (c) { loadCode(c, 0); return true; }
    return false;
  }
  function wire() {
    $('btn-start').addEventListener('click', async () => { await ensureAudio(); settle(); if (!get(0) && !get(29)) ex.wasm_play(1); $('btn-play').focus({ preventScroll: true }); });
    $('btn-play').addEventListener('click', async () => { await ensureAudio(); settle(); ex.wasm_play(get(0) ? 0 : 1); });
    $('btn-new').addEventListener('click', async () => { await ensureAudio(); settle(); ex.wasm_new_tune((Math.random() * 4294967295) >>> 0, 1); setTimeout(afterPreset, 120); });
    const load = async () => {
      const c = parseCode($('code').value);
      if (!c) { $('caption').textContent = 'That is not a Valvette code. Codes have seven characters from 0–9 and A–Z (without I, L, O and U), like C42-7ABQ.'; return; }
      await ensureAudio(); loadCode(c, 1);
    };
    $('btn-load').addEventListener('click', load);
    $('code').addEventListener('keydown', (e) => { if (e.key === 'Enter') load(); });
    $('btn-share').addEventListener('click', async () => {
      const url = `${location.origin}${location.pathname}#tune-${codeText(curCode())}`;
      try { history.replaceState(null, '', url); } catch (e) { location.hash = `tune-${codeText(curCode())}`; }
      try { await navigator.clipboard.writeText(url); $('caption').textContent = 'Link copied. Whoever opens it hears the same tune.'; }
      catch (e) { $('caption').textContent = `Share this link: ${url}`; }
    });
    const recFmt = () => $('recfmt').value;
    const recLabel = () => `Record ${recFmt() === 'wav' ? 'a WAV' : 'an MP3'}`;
    $('recfmt').addEventListener('change', () => { if (!rec) $('btn-rec').querySelector('.lbl').textContent = recLabel(); });
    $('btn-rec').addEventListener('click', async (e) => {
      const b = e.currentTarget, lbl = b.querySelector('.lbl');
      if (b.dataset.busy) return;
      if (!rec) {
        await ensureAudio(); rec = [];
        lbl.textContent = 'Stop and save'; b.setAttribute('aria-pressed', 'true'); b.classList.add('recording'); $('recfmt').disabled = true;
        announce('Recording.');
        return;
      }
      const parts = rec, fmt = recFmt(), name = `valvette-${codeText(curCode())}.${fmt}`;
      rec = null; b.setAttribute('aria-pressed', 'false'); b.classList.remove('recording');
      try {
        let blob;
        if (fmt === 'wav') blob = wavFile(parts);
        else { b.dataset.busy = '1'; blob = await mp3File(parts, (f) => { lbl.textContent = `Making the MP3 ${Math.round(f * 100)}%`; }); }
        lbl.textContent = recLabel();
        await saveFile(blob, name);
        $('caption').textContent = `Saved ${name}`; announce(`Saved ${name}`);
      } catch (err) {
        const why = err && err.code === 'declined' ? 'not saved' : `could not be saved (${(err && (err.message || err.code)) || 'unknown'})`;
        $('caption').textContent = `The recording ${why}.`; announce(`The recording ${why}.`);
      } finally {
        delete b.dataset.busy; lbl.textContent = recLabel(); $('recfmt').disabled = false;
      }
    });
    $('btn-midi').addEventListener('click', async () => {
      const st = $('midi-state');
      if (!navigator.requestMIDIAccess) { st.textContent = 'This browser has no Web MIDI.'; return; }
      try {
        await ensureAudio();
        const acc = await navigator.requestMIDIAccess();
        const hook = () => {
          const names = [];
          for (const inp of acc.inputs.values()) { inp.onmidimessage = (m) => { const d = m.data; if (d.length) ex.wasm_midi_in(d[0], d[1] || 0, d[2] || 0); }; names.push(inp.name); }
          st.textContent = names.length ? `Listening to ${names.join(', ')}. Aftertouch presses, pitch bend wobbles, the mod wheel is the knee.` : 'No MIDI input found yet. Plug one in.';
        };
        acc.onstatechange = hook; hook();
      } catch (err) { st.textContent = 'MIDI was not allowed.'; }
    });
    addEventListener('hashchange', () => { if (loadFromHash()) facts(true); });
    addEventListener('pagehide', storeSave);
  }

  /* ------------------------------------------------------------------ the loop */
  let lastDraw = 0, lastSlow = 0;
  function frame(now) {
    pump();
    if (now - lastDraw > 50) { lastDraw = now; drawScreen(); updateFm(); facts(false); }
    if (now - lastSlow > 400) {
      lastSlow = now;
      syncSliders(); syncTabs(); caption(false); syncExtras();
      if (bookSig() !== lastBook) drawBook();
      const pk = get(19); $('meter').firstChild.style.width = `${Math.min(100, pk / 327.67)}%`;
      storeSave();
    }
    requestAnimationFrame(frame);
  }
  setInterval(pump, 20);                           // keeps the queue fed when frames are slow

  async function boot() {
    const src = window.VALVETTE_WASM_B64
      ? Uint8Array.from(atob(window.VALVETTE_WASM_B64), (c) => c.charCodeAt(0))
      : await (await fetch('valvette.wasm', { cache: 'no-cache' })).arrayBuffer();
    const { instance } = await WebAssembly.instantiate(src, {});
    ex = instance.exports;
    ex.wasm_init();
    storeLoad();
    if (!loadFromHash()) ex.wasm_new_tune((Math.random() * 4294967295) >>> 0, 0);   // a new tune each visit
    buildChoices(); buildSound(); buildTabs(); buildMoves(); buildExtras(); buildKeys(); buildFm(); wire(); drawBook();
    syncSliders(); syncTabs(); syncExtras(); facts(true);
    requestAnimationFrame(frame);
    if (ART) {   // here only MP3 can be saved, and only where the viewer allows it
      $('recfmt').value = 'mp3'; $('recfmt').hidden = true; $('btn-rec').hidden = true;
      if (window.claude && window.claude.use) window.claude.use('downloads').then((d) => { if (d) $('btn-rec').hidden = false; }).catch(() => {});
    } else if ('serviceWorker' in navigator && location.protocol === 'https:') navigator.serviceWorker.register('sw.js').catch(() => {});
  }
  boot().catch((e) => { $('caption').textContent = `The studio could not start: ${e.message}`; console.error(e); });
})();
