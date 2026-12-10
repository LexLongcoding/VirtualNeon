/* =====================================================================
   Virtual Neon - user interface
   Runs in three hosts:
     - Browser:        audio via AudioWorklet + WebAssembly engine, Web MIDI
     - VST3 / Standalone (JUCE WebView): audio + MIDI in C++, UI talks over
       the JUCE native-function bridge (window.__JUCE__)
   ===================================================================== */
(() => {
'use strict';
const P = window.VN_PARAMS;
const PI = {}; P.forEach(p => PI[p.id] = p);
const state = new Float32Array(P.length);
P.forEach(p => state[p.index] = p.def);
const IS_JUCE = !!(window.__JUCE__ && window.__JUCE__.backend);
const $ = s => document.querySelector(s);
const el = (tag, cls, html) => { const e = document.createElement(tag); if (cls) e.className = cls; if (html != null) e.innerHTML = html; return e; };
const clamp = (x, a, b) => x < a ? a : x > b ? b : x;
const store = {
  get(k, d) { try { const v = localStorage.getItem(k); return v ? JSON.parse(v) : d; } catch (e) { return d; } },
  set(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) {} }
};

// ------------------------------------------------------------------ labels & formatting
const WAVES = ['Saw', 'Square', 'Triangle', 'Sine', 'Digi Pulse', 'Formant', 'Organ', 'Bell', 'Metal', 'Sync Sweep', 'Fold', 'Saw > Square',
  'Harmonics', 'Vox', 'Bit Crush', 'Grit', 'Glass', 'Reso CZ', 'Pulse Train', 'Comb'];
const DIVS = ['1/1', '1/2', '1/4', '1/8', '1/16', '1/32', '1/4T', '1/8T', '1/16T'];
const SRCS = ['Off', 'LFO 1', 'LFO 2', 'Filter EG', 'Amp EG', 'Velocity', 'Mod Wheel', 'Key Track'];
const DSTS = ['Off', 'Pitch (all)', 'Osc1 Pitch', 'Osc2 Pitch', 'Osc3 Pitch', 'Osc1 Shape', 'Osc2 Shape', 'Osc3 Shape', 'Osc2 Level',
  'Cutoff', 'Resonance', 'Amp', 'Pan', 'LFO1 Rate', 'LFO2 Rate', 'FX Mod Depth', 'Delay Time'];
const SRC_COL = ['#666', '#3dff8b', '#c86bff', '#ffb02e', '#ffd84a', '#ffffff', '#ff2bd6', '#22e8ff'];
const CHOICES = [
  [/^osc\d_wave$/, WAVES], [/^osc\d_mod$/, ['Off', 'Ring', 'Sync']], [/^voice_mode$/, ['Poly', 'Mono', 'Legato']],
  [/^flt_type$/, ['-24 LPF', '-12 LPF', '-12 BPF', '-12 HPF']], [/^lfo\d_wave$/, ['Triangle', 'Saw', 'Square', 'S & H', 'Sine']],
  [/^(lfo\d|dly)_div$/, DIVS], [/^p\d_src$/, SRCS], [/^p\d_dst$/, DSTS], [/^mfx_type$/, ['Chorus', 'Ensemble', 'Flanger', 'Phaser']],
  [/^dly_type$/, ['Stereo', 'Ping-Pong']], [/^arp_type$/, ['Up', 'Down', 'Alt 1', 'Alt 2', 'Random', 'Trigger']],
  [/^arp_res$/, ['1/24', '1/16', '1/12', '1/8', '1/6', '1/4']]];
const choicesFor = id => { for (const [re, l] of CHOICES) if (re.test(id)) return l; return null; };
const envTime = (v, tmin) => tmin * Math.pow(2, v * (tmin < 0.0009 ? 14.29 : 13.29));
const fmtTime = s => s < 1 ? (s * 1000).toFixed(s < 0.01 ? 1 : 0) + ' ms' : s.toFixed(2) + ' s';
const fmtHz = f => f >= 1000 ? (f / 1000).toFixed(2) + ' kHz' : f >= 10 ? f.toFixed(0) + ' Hz' : f.toFixed(2) + ' Hz';
function fmt(id, v) {
  const c = choicesFor(id); if (c) return c[Math.round(v)] || '';
  const p = PI[id];
  if (p.kind === 2) return v > 0.5 ? 'On' : 'Off';
  if (id === 'flt_cutoff') return fmtHz(20 * Math.pow(1000, v));
  if (/_a$/.test(id)) return fmtTime(envTime(v, 0.0005));
  if (/_(d|r)$/.test(id)) return fmtTime(envTime(v, 0.001));
  if (/^lfo\d_rate$/.test(id)) return fmtHz(0.02 * Math.pow(2, v * 10.55));
  if (id === 'mfx_rate') return fmtHz(0.05 * Math.pow(2, v * 7.64));
  if (id === 'dly_time') return fmtTime(0.01 * Math.pow(2, v * 7.229));
  if (id === 'glide') return v < 0.001 ? 'Off' : fmtTime(v * v * 2);
  if (/_fine$/.test(id)) return (v > 0 ? '+' : '') + v.toFixed(0) + ' ct';
  if (/_semi$/.test(id)) return (v > 0 ? '+' : '') + v + ' st';
  if (/_oct$/.test(id)) return (v > 0 ? '+' : '') + v;
  if (/^eq\d$/.test(id)) return (v > 0 ? '+' : '') + v.toFixed(1) + ' dB';
  if (id === 'tempo') return v.toFixed(0) + ' BPM';
  if (id === 'amp_pan') return Math.abs(v) < 0.02 ? 'C' : (v < 0 ? 'L' : 'R') + Math.round(Math.abs(v) * 100);
  if (id === 'bend_range') return '±' + v + ' st';
  if (id === 'arp_range') return v + ' oct';
  if (id === 'arp_len') return v + ' steps';
  if (p.min < 0) return (v > 0 ? '+' : '') + Math.round(v * 100);
  return Math.round((v - p.min) / (p.max - p.min) * 100) + '%';
}

const HINTS = [
  [/^osc\d_wave$/, 'Oscillator waveform. Analog: Saw = bright & buzzy, Square = hollow, Triangle = soft, Sine = pure. The 16 digital wavetables morph as you turn Shape.'],
  [/^osc\d_oct$/, 'Octave transpose for this oscillator.'],
  [/^osc\d_semi$/, 'Semitone transpose. +7 = a fifth up, +12 = an octave up.'],
  [/^osc\d_fine$/, 'Fine detune in cents. A few cents between oscillators gives a thick, chorused sound.'],
  [/^osc\d_shape$/, 'Shape: Saw = adds a detuned twin, Square = pulse width, Triangle/Sine = wave folding, Digital = morphs through the wavetable.'],
  [/^osc\d_level$/, 'Volume of this oscillator in the mix.'],
  [/^osc\d_mod$/, 'Ring multiplies with OSC 1 for metallic bell tones. Sync restarts the wave with OSC 1: sweep this oscillator\'s pitch for tearing leads.'],
  [/^noise$/, 'Adds white noise: breath, wind, percussive attacks.'],
  [/^glide$/, 'Portamento: notes slide in pitch from one to the next.'],
  [/^voice_mode$/, 'Poly plays chords (8 voices). Mono plays one note at a time. Legato is mono without restarting envelopes on overlapping notes.'],
  [/^bend_range$/, 'How far the pitch wheel bends, in semitones.'],
  [/^flt_type$/, 'Filter type: -24 LPF smooth & classic, -12 LPF brighter, BPF thin/nasal, HPF removes low end.'],
  [/^flt_cutoff$/, 'Cutoff: the brightness of the sound. Turn it down to make it darker. The single most important synth knob!'],
  [/^flt_reso$/, 'Resonance boosts frequencies around the cutoff, giving a squelchy, whistling peak.'],
  [/^flt_env$/, 'How far the Filter EG moves the cutoff on each note. Negative values sweep downwards.'],
  [/^flt_key$/, 'Keyboard tracking: higher notes open the filter more so the tone stays even across the keyboard.'],
  [/^flt_drive$/, 'Overdrive before the filter for warmth and grit.'],
  [/^feg_a$/, 'Filter EG Attack: how long the filter takes to open.'], [/^feg_d$/, 'Filter EG Decay: how long it takes to fall to the sustain level.'],
  [/^feg_s$/, 'Filter EG Sustain: the filter level while you hold the key.'], [/^feg_r$/, 'Filter EG Release: how long the filter takes to close after you let go.'],
  [/^aeg_a$/, 'Amp Attack: fade-in time. Short = punchy, long = swelling pads.'], [/^aeg_d$/, 'Amp Decay: time to fall from peak to the sustain level.'],
  [/^aeg_s$/, 'Amp Sustain: volume while the key is held. 0 = plucked/percussive.'], [/^aeg_r$/, 'Amp Release: fade-out time after you let go.'],
  [/^amp_level$/, 'Overall level of the voice.'], [/^amp_vel$/, 'Velocity sensitivity: how much playing harder makes it louder.'], [/^amp_pan$/, 'Stereo position.'],
  [/^lfo\d_wave$/, 'LFO waveform. S & H gives random stepped values.'], [/^lfo\d_rate$/, 'LFO speed.'],
  [/^lfo\d_key$/, 'Key Sync: restart the LFO on every new note.'], [/^lfo\d_tsync$/, 'Tempo Sync: lock the LFO rate to the tempo using the division.'],
  [/^lfo\d_div$/, 'Tempo-synced LFO rate (used when Tempo Sync is on).'],
  [/^p\d_src$/, 'Mod patch source: what does the modulating.'], [/^p\d_dst$/, 'Mod patch destination: which parameter gets modulated.'],
  [/^p\d_amt$/, 'Mod patch amount. Negative values invert the modulation.'],
  [/^mfx_on$/, 'Turn the modulation effect on or off.'], [/^mfx_type$/, 'Chorus thickens, Ensemble is a lush 3-voice chorus, Flanger is a jet sweep, Phaser is a swirly notch sweep.'],
  [/^mfx_rate$/, 'Speed of the modulation effect.'], [/^mfx_depth$/, 'Depth of the modulation effect.'], [/^mfx_fb$/, 'Feedback (Flanger / Phaser) for a more intense, resonant effect.'],
  [/^mfx_mix$/, 'Dry/wet balance of the modulation effect.'],
  [/^dly_on$/, 'Turn the delay (echo) on or off.'], [/^dly_type$/, 'Stereo echoes, or Ping-Pong echoes bouncing left/right.'], [/^dly_time$/, 'Delay time (when Sync is off).'],
  [/^dly_sync$/, 'Lock the delay time to tempo.'], [/^dly_div$/, 'Tempo-synced delay time.'], [/^dly_fb$/, 'Feedback: how many echoes repeat.'], [/^dly_mix$/, 'Echo volume.'],
  [/^eq_on$/, 'Graphic EQ on/off.'], [/^eq\d$/, 'Graphic EQ band: boost or cut this frequency range by up to 12 dB.'],
  [/^master$/, 'Master output volume.'],
  [/^arp_on$/, 'Arpeggiator on/off. Hold a chord and the arp plays its notes one by one.'], [/^arp_type$/, 'Arp pattern. Trigger plays the whole chord on each step.'],
  [/^arp_range$/, 'How many octaves the arp spans.'], [/^arp_gate$/, 'Arp note length. 100% = legato.'], [/^arp_res$/, 'Arp step length (note value).'],
  [/^arp_latch$/, 'Latch keeps the arp running after you release the keys.'], [/^arp_len$/, 'Last step: the pattern length (1-8 steps).'],
  [/^arp_s\d$/, 'Arp step on/off: switched-off steps become rests.'], [/^tempo$/, 'Tempo for the arp, synced LFOs and synced delay.'],
  [/^host_sync$/, 'In a DAW: follow the host tempo and transport.']];
const hintFor = id => { for (const [re, t] of HINTS) if (re.test(id)) return t; return ''; };

// knob -> mod destination (for "Modulate with LFO" and mod rings)
const KNOB_DEST = { osc1_semi: 2, osc2_semi: 3, osc3_semi: 4, osc1_shape: 5, osc2_shape: 6, osc3_shape: 7, osc2_level: 8,
  flt_cutoff: 9, flt_reso: 10, amp_level: 11, amp_pan: 12, lfo1_rate: 13, lfo2_rate: 14, mfx_depth: 15, dly_time: 16 };

// ------------------------------------------------------------------ bridges
let ccMap = store.get('vn_ccmap', {});   // cc -> param id
let learnTarget = null, learnMode = false;
const noteListeners = [];
let scopeSrc = null;   // function(Float32Array) filling the latest samples
let jScope = new Float32Array(1024);
let ready = false;

const Bridge = (() => {
  if (IS_JUCE) {
    let rid = 1;
    const call = (...a) => window.__JUCE__.backend.emitEvent('__juce__invoke', { name: 'vnCall', params: a, resultId: rid++ });
    const on = (n, f) => window.__JUCE__.backend.addEventListener(n, f);
    on('vnParam', e => setParam(P[e.i].id, e.v, { noSend: true }));
    on('vnState', e => {
      for (let i = 0; i < e.v.length && i < P.length; i++) setParam(P[i].id, e.v[i], { noSend: true });
      if (e.cc) { ccMap = {}; for (const k in e.cc) if (P[e.cc[k]]) ccMap[k] = P[e.cc[k]].id; }
      if (e.name) setPresetLabel(e.name);
      refreshAll();
    });
    on('vnScope', e => { const d = e.d || e; for (let i = 0; i < 1024 && i < d.length; i++) jScope[i] = d[i]; });
    on('vnStatus', e => { setStatus(e.led, e.voices); if (e.midi) midiBlink(); if (e.notes) e.notes.forEach(n => n > 0 ? keyVis(n, true) : keyVis(-n, false)); });
    on('vnLearn', e => { const id = P[e.i] && P[e.i].id; for (const k in ccMap) if (ccMap[k] === id) delete ccMap[k]; if (id) ccMap[e.cc] = id; endLearn(); hint(id, 'Mapped to MIDI CC ' + e.cc); });
    on('vnProgram', e => loadPresetIndex(e.p));
    scopeSrc = buf => buf.set(jScope.subarray(0, buf.length));
    return {
      param: (i, v) => call('p', i, v), gesture: (i, b) => call(b ? 'gb' : 'ge', i, 0),
      noteOn: (n, v) => call('on', n, v), noteOff: n => call('off', n, 0), bend: v => call('pb', v, 0), wheel: v => call('mw', v, 0),
      sustain: v => call('sus', v ? 1 : 0, 0), panic: () => call('panic', 0, 0), learn: i => call('learn', i, 0), unlearn: i => call('unlearn', i, 0),
      name: s => call('name', s, 0), start: async () => { call('ready', 0, 0); }
    };
  }
  let ctx = null, node = null, analyser = null, direct = null;
  // same message handling as the worklet, used when the engine runs on the main thread
  const dispatch = (e, m) => {
    switch (m.t) {
      case 'p': e.vn_set_param(m.i, m.v); break;
      case 'on': e.vn_note_on(m.n, m.v); break;
      case 'off': e.vn_note_off(m.n); break;
      case 'pb': e.vn_pitch_bend(m.v); break;
      case 'mw': e.vn_mod_wheel(m.v); break;
      case 'sus': e.vn_sustain(m.v ? 1 : 0); break;
      case 'panic': e.vn_all_off(); break;
    }
  };
  const send = m => { if (node) node.port.postMessage(m); else if (direct) dispatch(direct, m); };
  async function loadWorklet() {
    const wsrc = $('#worklet-src');
    const code = wsrc.textContent.trim();
    if (!code) throw new Error('worklet source not inlined');
    try { await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([code], { type: 'application/javascript' }))); return; } catch (e) {}
    await ctx.audioWorklet.addModule('data:text/javascript;base64,' + btoa(unescape(encodeURIComponent(code))));
  }
  // Fallback for pages whose security policy blocks worklet modules: run the engine on the main thread.
  async function startDirect(wasm) {
    const { instance } = await WebAssembly.instantiate(wasm, {});
    const e = instance.exports;
    e.vn_init(ctx.sampleRate);
    for (let i = 0; i < state.length; i++) e.vn_set_param(i, state[i]);
    const lp = e.vn_out_l(), rp = e.vn_out_r();
    const sp = ctx.createScriptProcessor(1024, 1, 2);
    let ctr = 0;
    sp.onaudioprocess = ev => {
      const L = ev.outputBuffer.getChannelData(0), R = ev.outputBuffer.getChannelData(1);
      for (let off = 0; off < L.length; off += 128) {
        const n = Math.min(128, L.length - off);
        e.vn_process(n);
        L.set(new Float32Array(e.memory.buffer, lp, n), off);
        R.set(new Float32Array(e.memory.buffer, rp, n), off);
      }
      if (++ctr % 2 === 0) setStatus(e.vn_arp_led(), e.vn_active_voices());
    };
    direct = e;
    return sp;
  }
  return {
    param: (i, v) => send({ t: 'p', i, v }), gesture() {},
    noteOn: (n, v) => send({ t: 'on', n, v }), noteOff: n => send({ t: 'off', n }), bend: v => send({ t: 'pb', v }), wheel: v => send({ t: 'mw', v }),
    sustain: v => send({ t: 'sus', v }), panic: () => send({ t: 'panic' }), learn() {}, unlearn() {}, name() {},
    mode: () => node ? 'AudioWorklet' : direct ? 'main-thread fallback' : 'off',
    async start() {
      if (ctx) { if (ctx.state !== 'running') await ctx.resume(); return; }
      ctx = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: 'interactive' });
      let wasm;
      try { wasm = await wasmBytes(); }
      catch (e) { throw new Error('the sound engine could not be loaded (' + e.message + '). Open VirtualNeon.html, the all-in-one file.'); }
      let out;
      try {
        if (!ctx.audioWorklet) throw new Error('no AudioWorklet');
        await loadWorklet();
        node = new AudioWorkletNode(ctx, 'virtual-neon', { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2],
          processorOptions: { wasm: wasm.slice(0), params: Array.from(state) } });
        node.port.onmessage = ev => { if (ev.data.t === 'st') setStatus(ev.data.led, ev.data.voices); };
        out = node;
      } catch (e) {
        console.warn('AudioWorklet unavailable, using main-thread fallback:', e);
        node = null;
        out = await startDirect(wasm);
      }
      analyser = ctx.createAnalyser(); analyser.fftSize = 2048; analyser.smoothingTimeConstant = 0;
      out.connect(analyser); analyser.connect(ctx.destination);
      const tmp = new Float32Array(2048);
      scopeSrc = buf => { analyser.getFloatTimeDomainData(tmp); buf.set(tmp.subarray(2048 - buf.length)); };
      if (ctx.state !== 'running') await ctx.resume();
    }
  };
})();

async function wasmBytes() {
  if (window.VN_WASM_B64) { const s = atob(window.VN_WASM_B64); const b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); return b.buffer; }
  return await (await fetch(window.VN_WASM_URL)).arrayBuffer();
}

// ------------------------------------------------------------------ parameter core
const widgets = {};   // id -> [update fns]
const bind = (id, fn) => { (widgets[id] = widgets[id] || []).push(fn); fn(state[PI[id].index]); };
const after = new Set();  // deferred redraw jobs
function setParam(id, v, opt = {}) {
  const p = PI[id]; if (!p) return;
  v = clamp(+v, p.min, p.max);
  if (p.kind) v = Math.round(v);
  state[p.index] = v;
  (widgets[id] || []).forEach(f => f(v));
  if (!opt.noSend) Bridge.param(p.index, v);
  if (/^p\d_/.test(id)) after.add(refreshModRings);
  if (/^(feg|aeg)_/.test(id)) after.add(drawEnvs);
  if (/^osc\d_(wave|shape)$/.test(id)) after.add(drawWaves);
  if (/^eq/.test(id)) after.add(drawEqCurve);
  if (/^(dly_sync|lfo\d_tsync)$/.test(id)) after.add(refreshSyncVis);
}
const get = id => state[PI[id].index];
function refreshAll() { P.forEach(p => (widgets[p.id] || []).forEach(f => f(state[p.index]))); refreshModRings(); drawEnvs(); drawWaves(); drawEqCurve(); refreshSyncVis(); }

// ------------------------------------------------------------------ tooltip / hint
const tip = $('#tip');
function showTip(x, y, txt) { tip.style.display = 'block'; tip.textContent = txt; tip.style.left = (x + 14) + 'px'; tip.style.top = (y - 26) + 'px'; }
function hideTip() { tip.style.display = 'none'; }
function hint(id, extra) {
  const p = PI[id]; if (!p) return;
  let cc = ''; for (const k in ccMap) if (ccMap[k] === id) cc = ' <span class="k">[CC ' + k + ']</span>';
  $('#hint').innerHTML = '<b>' + p.name + '</b> <span class="k">' + fmt(id, get(id)) + '</span>' + cc + ' &mdash; ' + (extra || hintFor(id));
}
function hover(e, id) { e.addEventListener('mouseenter', () => hint(id)); }

// ------------------------------------------------------------------ widgets
function dragNorm(target, id, axis, onStart) {
  const p = PI[id];
  let startV = 0, startPos = 0, acc = 0;
  target.addEventListener('pointerdown', ev => {
    if (ev.button !== 0) return;
    if (learnMode) { startLearn(id); ev.preventDefault(); return; }
    ev.preventDefault(); target.setPointerCapture(ev.pointerId);
    startV = (get(id) - p.min) / (p.max - p.min); acc = startV;
    startPos = axis === 'y' ? ev.clientY : ev.clientX;
    Bridge.gesture(p.index, true);
    if (onStart) onStart(ev);
    const move = e => {
      const pos = axis === 'y' ? e.clientY : e.clientX;
      const range = (e.shiftKey ? 900 : 180) * (axis === 'x' ? 0.8 : 1);
      const d = (axis === 'y' ? startPos - pos : pos - startPos) / range;
      startPos = pos; acc = clamp(acc + d, 0, 1);
      setParam(id, p.min + acc * (p.max - p.min));
      showTip(e.clientX, e.clientY, fmt(id, get(id))); hint(id);
    };
    const up = () => { target.removeEventListener('pointermove', move); target.removeEventListener('pointerup', up); target.removeEventListener('pointercancel', up); hideTip(); Bridge.gesture(p.index, false); };
    target.addEventListener('pointermove', move); target.addEventListener('pointerup', up); target.addEventListener('pointercancel', up);
  });
  target.addEventListener('dblclick', () => { Bridge.gesture(p.index, true); setParam(id, p.def); Bridge.gesture(p.index, false); hint(id); });
  target.addEventListener('wheel', ev => {
    ev.preventDefault();
    const step = p.kind ? 1 : (p.max - p.min) / (ev.shiftKey ? 400 : 80);
    setParam(id, get(id) + (ev.deltaY < 0 ? step : -step)); hint(id);
    showTip(ev.clientX, ev.clientY, fmt(id, get(id))); clearTimeout(target._tt); target._tt = setTimeout(hideTip, 700);
  }, { passive: false });
  target.addEventListener('contextmenu', ev => { ev.preventDefault(); openMenu(ev, id); });
  hover(target, id);
}

const ARC_BG = '#2a2a33';
function knob(id, o = {}) {
  const p = PI[id];
  const cell = el('div', 'cell');
  const k = el('div', 'knob' + (o.size ? ' ' + o.size : ''));
  k.dataset.p = id;
  if (o.color) k.style.setProperty('--c', o.color);
  const ring = el('div', 'ring'), mring = el('div', 'mring'), cap = el('div', 'cap'); cap.appendChild(el('i'));
  k.append(mring, ring, cap);
  const lab = el('label', null, o.label || p.name.replace(/^(Osc\d|LFO\d|Filter|Amp|Mod FX|Delay|Arp) /, ''));
  const val = el('div', 'val');
  cell.append(k, lab); if (o.showVal !== false) cell.append(val);
  const bip = p.min < 0 && Math.abs(p.min + p.max) < 1e-6;
  bind(id, v => {
    const n = (v - p.min) / (p.max - p.min);
    let a = 0, b = n * 270;
    if (bip) { a = Math.min(135, n * 270); b = Math.max(135, n * 270); }
    ring.style.background = `conic-gradient(from 225deg, ${ARC_BG} 0deg ${a}deg, var(--c) ${a}deg ${b}deg, ${ARC_BG} ${b}deg 270deg, transparent 270deg)`;
    cap.style.transform = `rotate(${-135 + n * 270}deg)`;
    val.textContent = fmt(id, v);
    k._n = n;
  });
  dragNorm(k, id, 'y');
  return cell;
}
function select(id, o = {}) {
  const p = PI[id], labels = choicesFor(id);
  const cell = el('div', 'cell');
  const s = el('select', 'lcd');
  if (o.groups) {
    o.groups.forEach(([g, from, to]) => { const og = el('optgroup'); og.label = g; for (let i = from; i <= to; i++) { const op = el('option', null, labels[i]); op.value = i; og.appendChild(op); } s.appendChild(og); });
  } else labels.forEach((l, i) => { const op = el('option', null, l); op.value = i; s.appendChild(op); });
  if (o.width) s.style.width = o.width + 'px';
  s.addEventListener('change', () => { Bridge.gesture(p.index, true); setParam(id, +s.value); Bridge.gesture(p.index, false); hint(id); s.blur(); });
  s.addEventListener('contextmenu', ev => { ev.preventDefault(); openMenu(ev, id); });
  s.addEventListener('mousedown', ev => { if (learnMode) { ev.preventDefault(); startLearn(id); } });
  hover(s, id);
  bind(id, v => { s.value = Math.round(v); });
  if (o.label !== false) cell.append(el('label', null, o.label || p.name.replace(/^(Osc\d|LFO\d|Mod FX|Delay|Arp|Filter) /, '')));
  cell.append(s);
  cell._sel = s;
  return o.bare ? s : cell;
}
function toggle(id, label, color) {
  const p = PI[id];
  const b = el('button', 'btn tog', label || p.name);
  if (color) b.style.setProperty('--c', color);
  b.addEventListener('click', () => { if (learnMode) { startLearn(id); return; } Bridge.gesture(p.index, true); setParam(id, get(id) > 0.5 ? 0 : 1); Bridge.gesture(p.index, false); hint(id); });
  b.addEventListener('contextmenu', ev => { ev.preventDefault(); openMenu(ev, id); });
  hover(b, id);
  bind(id, v => b.classList.toggle('on', v > 0.5));
  return b;
}
function hslider(id, color) {
  const p = PI[id];
  const s = el('div', 'hslider'); s.style.setProperty('--c', color || 'var(--c)');
  const tr = el('div', 'tr'), fill = el('div', 'fill'), th = el('div', 'th'), tx = el('div', 'tx');
  s.append(tr, fill, th, tx);
  bind(id, v => {
    const n = (v - p.min) / (p.max - p.min);
    const a = Math.min(0.5, n), b = Math.max(0.5, n);
    fill.style.left = a * 100 + '%'; fill.style.width = (b - a) * 100 + '%'; th.style.left = n * 100 + '%';
    tx.textContent = fmt(id, v);
  });
  dragNorm(s, id, 'x');
  return s;
}
function vslider(id, label) {
  const p = PI[id];
  const w = el('div', 'vsl');
  const s = el('div', 'vslider'); s.style.setProperty('--c', 'var(--c-eq)');
  const fill = el('div', 'fill'), th = el('div', 'th');
  s.append(el('div', 'tr'), el('div', 'zero'), fill, th);
  bind(id, v => {
    const n = (v - p.min) / (p.max - p.min);
    const a = Math.min(0.5, n), b = Math.max(0.5, n);
    fill.style.top = (1 - b) * 100 + '%'; fill.style.height = (b - a) * 100 + '%'; th.style.top = (1 - n) * 100 + '%';
  });
  dragNorm(s, id, 'y');
  w.append(s, el('label', null, label));
  return w;
}
function section(title, color, flex) {
  const s = el('div', 'sec'); s.style.setProperty('--c', color);
  if (flex) s.style.flex = flex;
  const h = el('h3', null, '<span>' + title + '</span>'); s.appendChild(h);
  s._h = h;
  return s;
}
const row = (...kids) => { const r = el('div', 'rowS'); r.append(...kids); return r; };
const ctl = (...kids) => { const c = el('div', 'ctl'); c.append(...kids); return c; };
const col = (gap, ...kids) => { const c = el('div'); c.style.cssText = `display:flex;flex-direction:column;gap:${gap}px;justify-content:flex-end`; c.append(...kids); return c; };

// ------------------------------------------------------------------ build panel
const waveCanvases = [];
function oscSection(n) {
  const c = 'var(--c-osc)';
  const s = section('Osc ' + n, c);
  const wb = el('div', 'wavebox');
  const cv = el('canvas'); cv.width = 232; cv.height = 88; waveCanvases[n - 1] = cv;
  wb.append(select('osc' + n + '_wave', { bare: true, groups: [['Analog', 0, 3], ['Digital wavetables', 4, 19]] }), cv);
  if (n > 1) wb.append(select('osc' + n + '_mod', { bare: true }));
  else { const sp = el('div', 'lcdtxt', 'MASTER OSC'); sp.style.cssText = 'font-size:9.5px;text-align:center;letter-spacing:2px;opacity:.6;height:21px;line-height:21px'; wb.append(sp); }
  s.append(ctl(wb, knob('osc' + n + '_oct', { label: 'Octave' }), knob('osc' + n + '_semi', { label: 'Semi' }), knob('osc' + n + '_fine', { label: 'Fine' }),
    knob('osc' + n + '_shape', { label: 'Shape' }), knob('osc' + n + '_level', { label: 'Level' })));
  return s;
}
const envCanvases = {};
function envSection(title, pre, color, extra) {
  const s = section(title, color);
  const cv = el('canvas', 'envcv'); cv.width = 440; cv.height = 68; envCanvases[pre] = cv;
  s.append(cv, ctl(knob(pre + '_a', { label: 'Attack' }), knob(pre + '_d', { label: 'Decay' }), knob(pre + '_s', { label: 'Sustain' }), knob(pre + '_r', { label: 'Release' }), ...(extra || [])));
  return s;
}
function lfoSection(n, color) {
  const s = section('LFO ' + n, color);
  const pre = 'lfo' + n;
  s.append(ctl(col(5, select(pre + '_wave', { label: false, bare: true, width: 92 }), toggle(pre + '_key', 'Key Sync', color), toggle(pre + '_tsync', 'Tempo', color)),
    col(4, knob(pre + '_rate', { label: 'Rate' }), select(pre + '_div', { label: false, bare: true, width: 62 }))));
  return s;
}
function build() {
  const root = $('#sections');
  // row 1
  const voice = section('Voice / Mix', 'var(--c-mix)', '1');
  voice.append(ctl(col(6, select('voice_mode', { label: 'Mode', width: 84 })),
    knob('noise', { label: 'Noise' }), knob('glide', { label: 'Glide' }), knob('bend_range', { label: 'Bend' })));
  root.append(row(oscSection(1), oscSection(2), oscSection(3), voice));
  // row 2
  const flt = section('Filter', 'var(--c-flt)');
  flt.append(ctl(col(6, select('flt_type', { label: 'Type', width: 86 })), knob('flt_cutoff', { label: 'Cutoff', size: 'big' }), knob('flt_reso', { label: 'Resonance' }),
    knob('flt_env', { label: 'EG Int' }), knob('flt_key', { label: 'Key Trk' }), knob('flt_drive', { label: 'Drive' })));
  root.append(row(flt, envSection('Filter EG', 'feg', 'var(--c-env)'),
    envSection('Amp EG', 'aeg', 'var(--c-amp)', [knob('amp_level', { label: 'Level' }), knob('amp_vel', { label: 'Velocity' }), knob('amp_pan', { label: 'Pan' })]),
    lfoSection(1, 'var(--c-lfo)'), lfoSection(2, 'var(--c-lfo2)')));
  // row 3
  const patch = section('Mod Patch', 'var(--c-mod)');
  const g = el('div', 'patch');
  for (let i = 1; i <= 6; i++) {
    g.append(el('span', 'num', i), select('p' + i + '_src', { bare: true }), el('span', 'arrow', '&#10140;'), select('p' + i + '_dst', { bare: true }), hslider('p' + i + '_amt', 'var(--c-mod)'));
  }
  patch.append(g);
  const mfx = section('Mod FX', 'var(--c-fx)');
  mfx._h.querySelector('span').after(toggle('mfx_on', 'On', 'var(--c-fx)'));
  mfx.append(ctl(col(6, select('mfx_type', { label: 'Type', width: 90 })), knob('mfx_rate', { label: 'Speed' }), knob('mfx_depth', { label: 'Depth' }),
    knob('mfx_fb', { label: 'Feedback' }), knob('mfx_mix', { label: 'Mix' })));
  const dly = section('Delay', 'var(--c-dly)');
  dly._h.querySelector('span').after(toggle('dly_on', 'On', 'var(--c-dly)'));
  dly.append(ctl(col(6, select('dly_type', { label: 'Type', width: 90 }), toggle('dly_sync', 'Tempo Sync', 'var(--c-dly)')),
    col(3, knob('dly_time', { label: 'Time' }), select('dly_div', { label: false, bare: true, width: 62 })), knob('dly_fb', { label: 'Feedback' }), knob('dly_mix', { label: 'Mix' })));
  const eqs = section('Graphic EQ', 'var(--c-eq)', '1');
  eqs._h.querySelector('span').after(toggle('eq_on', 'On', 'var(--c-eq)'));
  const eqw = el('div', 'eqwrap');
  const eqcv = el('canvas', 'box'); eqcv.id = 'eqcv'; eqcv.width = 420; eqcv.height = 236;
  const sl = el('div'); sl.style.cssText = 'display:flex;gap:5px;align-items:flex-end';
  ['63', '160', '400', '1k', '2.5k', '6.3k', '16k'].forEach((f, i) => sl.append(vslider('eq' + (i + 1), f)));
  eqw.append(eqcv, sl); eqs.append(eqw);
  root.append(row(patch, mfx, dly, eqs));
  // row 4: arp
  const arp = section('Arpeggiator', 'var(--c-arp)', '1');
  const steps = el('div', 'steps');
  for (let i = 1; i <= 16; i++) {
    const id = 'arp_s' + i, st = el('div', 'step'), b = el('b');
    st.append(b, el('span', null, i));
    if (i % 4 === 1 && i > 1) st.classList.add('beat');
    b.addEventListener('click', () => { if (learnMode) { startLearn(id); return; } setParam(id, get(id) > 0.5 ? 0 : 1); hint(id); });
    b.addEventListener('contextmenu', ev => { ev.preventDefault(); openMenu(ev, id); });
    hover(b, id);
    bind(id, v => st.classList.toggle('on', v > 0.5));
    steps.append(st);
  }
  bind('arp_len', v => [...steps.children].forEach((s, i) => s.classList.toggle('dis', i >= v)));
  arp.append(ctl(col(6, toggle('arp_on', 'Arp On', 'var(--c-arp)'), toggle('arp_latch', 'Latch', 'var(--c-arp)')),
    select('arp_type', { label: 'Type', width: 84 }), select('arp_res', { label: 'Resolution', width: 70 }),
    knob('arp_range', { label: 'Range' }), knob('arp_gate', { label: 'Gate' }), knob('arp_len', { label: 'Last Step' }),
    steps, knob('tempo', { label: 'Tempo', size: 'big' }), col(6, toggle('host_sync', 'Host Sync', 'var(--c-arp)'))));
  root.append(row(arp));
  // master
  $('#masterCell').replaceWith(knob('master', { label: 'Master', size: 'big', color: '#ffffff' }));
  window._arpSteps = steps;
}

// ------------------------------------------------------------------ drawings
function neonLine(ctx, color, w) {
  ctx.strokeStyle = color; ctx.lineJoin = 'round';
  ctx.globalAlpha = 0.25; ctx.lineWidth = w * 4; ctx.stroke();
  ctx.globalAlpha = 1; ctx.lineWidth = w; ctx.stroke();
}
let previewWasm = null;
async function initPreviewWasm() {
  try {
    const { instance } = await WebAssembly.instantiate(await wasmBytes(), {});
    instance.exports.vn_tables();
    previewWasm = instance.exports; drawWaves();
  } catch (e) { console.warn('wave preview unavailable', e); }
}
function waveSample(w, sh, t) {
  switch (w) {
    case 0: { let s = 2 * t - 1; if (sh > 0.001) { const s2 = 2 * ((t * 1.5 + 0.3) % 1) - 1; s = (s + s2 * sh) / (1 + 0.5 * sh); } return s; }
    case 1: return t < 0.5 - sh * 0.45 ? 1 : -1;
    case 2: case 3: {
      let s = w === 2 ? 4 * Math.abs(t - 0.5) - 1 : Math.sin(2 * Math.PI * t);
      if (sh > 0.001) { let y = s * (1 + sh * 4); let q = ((y + 1) * 0.25); q = (q - Math.floor(q)) * 4; s = 1 - Math.abs(q - 2); }
      return s; }
  }
  return 0;
}
function drawWaves() {
  waveCanvases.forEach((cv, i) => {
    const ctx = cv.getContext('2d'), W = cv.width, H = cv.height, n = i + 1;
    const w = Math.round(get('osc' + n + '_wave')), sh = get('osc' + n + '_shape');
    ctx.clearRect(0, 0, W, H);
    ctx.fillStyle = '#060a0c'; ctx.fillRect(0, 0, W, H);
    ctx.strokeStyle = '#0f2a30'; ctx.lineWidth = 1; ctx.beginPath(); ctx.moveTo(0, H / 2); ctx.lineTo(W, H / 2); ctx.stroke();
    let A = null, B = null, ff = 0;
    if (w >= 4 && previewWasm) {
      const fp = sh * 7; let f0 = Math.min(6, Math.floor(fp)); ff = fp - f0;
      A = new Float32Array(previewWasm.memory.buffer, previewWasm.vn_wt_frame(w - 4, f0), 1024);
      B = new Float32Array(previewWasm.memory.buffer, previewWasm.vn_wt_frame(w - 4, f0 + 1), 1024);
    }
    ctx.beginPath();
    const cycles = 2;
    for (let x = 0; x <= W; x++) {
      const t = (x / W * cycles) % 1;
      let y;
      if (w < 4) y = waveSample(w, sh, t);
      else if (A) { const k = Math.floor(t * 1024) & 1023; y = A[k] + (B[k] - A[k]) * ff; }
      else y = Math.sin(2 * Math.PI * t) * 0.5;
      const py = H / 2 - y * H * 0.36;
      x ? ctx.lineTo(x, py) : ctx.moveTo(x, py);
    }
    neonLine(ctx, '#22e8ff', 2);
    if (w >= 4) { ctx.fillStyle = '#22e8ff77'; ctx.font = '14px Consolas, monospace'; ctx.textAlign = 'right'; ctx.fillText('POS ' + Math.round(sh * 100) + '%', W - 6, H - 6); ctx.textAlign = 'left'; }
  });
}
function drawEnvs() {
  for (const pre in envCanvases) {
    const cv = envCanvases[pre], ctx = cv.getContext('2d'), W = cv.width, H = cv.height;
    const col = pre === 'feg' ? '#ffb02e' : '#ffd84a';
    const a = get(pre + '_a'), d = get(pre + '_d'), s = get(pre + '_s'), r = get(pre + '_r');
    const seg = v => 0.04 + 0.22 * v;
    const ta = seg(a), td = seg(d), tr = seg(r), ts = 0.18, tot = ta + td + ts + tr;
    const X = t => 8 + (W - 16) * t / tot, Y = v => H - 6 - v * (H - 14);
    ctx.clearRect(0, 0, W, H);
    ctx.beginPath(); ctx.moveTo(X(0), Y(0)); ctx.lineTo(X(ta), Y(1));
    for (let i = 1; i <= 20; i++) { const t = i / 20; ctx.lineTo(X(ta + td * t), Y(s + (1 - s) * Math.pow(1 - t, 3))); }
    ctx.lineTo(X(ta + td + ts), Y(s));
    for (let i = 1; i <= 20; i++) { const t = i / 20; ctx.lineTo(X(ta + td + ts + tr * t), Y(s * Math.pow(1 - t, 3))); }
    const grad = ctx.createLinearGradient(0, 0, 0, H); grad.addColorStop(0, col + '55'); grad.addColorStop(1, col + '00');
    ctx.save(); ctx.lineTo(X(tot), Y(0)); ctx.closePath(); ctx.fillStyle = grad; ctx.fill(); ctx.restore();
    ctx.beginPath(); ctx.moveTo(X(0), Y(0)); ctx.lineTo(X(ta), Y(1));
    for (let i = 1; i <= 20; i++) { const t = i / 20; ctx.lineTo(X(ta + td * t), Y(s + (1 - s) * Math.pow(1 - t, 3))); }
    ctx.lineTo(X(ta + td + ts), Y(s));
    for (let i = 1; i <= 20; i++) { const t = i / 20; ctx.lineTo(X(ta + td + ts + tr * t), Y(s * Math.pow(1 - t, 3))); }
    neonLine(ctx, col, 2);
  }
}
// EQ response
const EQF = [63, 160, 400, 1000, 2500, 6300, 16000];
let eqCurve = null;
function drawEqCurve() {
  const N = 210, fs = 48000; eqCurve = new Float32Array(N);
  for (let b = 0; b < 7; b++) {
    const g = get('eq' + (b + 1)); if (!g) continue;
    const A = Math.pow(10, g / 40), w0 = 2 * Math.PI * EQF[b] / fs, al = Math.sin(w0) / 2.2, cw = Math.cos(w0);
    const a0 = 1 + al / A, b0 = (1 + al * A) / a0, b1 = -2 * cw / a0, b2 = (1 - al * A) / a0, a1 = -2 * cw / a0, a2 = (1 - al / A) / a0;
    for (let i = 0; i < N; i++) {
      const f = 20 * Math.pow(1000, i / (N - 1)), w = 2 * Math.PI * f / fs;
      const c1 = Math.cos(w), s1 = Math.sin(w), c2 = Math.cos(2 * w), s2 = Math.sin(2 * w);
      const nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2), dr = 1 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
      eqCurve[i] += 10 * Math.log10((nr * nr + ni * ni) / (dr * dr + di * di));
    }
  }
}
// FFT for spectrum
const FN = 1024, fre = new Float32Array(FN), fim = new Float32Array(FN), spec = new Float32Array(FN / 2).fill(-100);
const hann = new Float32Array(FN).map((_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * i / (FN - 1)));
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) {
    const ang = -2 * Math.PI / len, wr = Math.cos(ang), wi = Math.sin(ang);
    for (let i = 0; i < n; i += len) { let cr = 1, ci = 0;
      for (let k = 0; k < len / 2; k++) { const a = i + k, b = a + len / 2; const xr = re[b] * cr - im[b] * ci, xi = re[b] * ci + im[b] * cr;
        re[b] = re[a] - xr; im[b] = im[a] - xi; re[a] += xr; im[a] += xi; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } }
  }
}
const scopeBuf = new Float32Array(1024);
function frame() {
  if (scopeSrc) scopeSrc(scopeBuf); else scopeBuf.fill(0);
  // scope
  const cv = $('#scope'), ctx = cv.getContext('2d'), W = cv.width, H = cv.height;
  ctx.fillStyle = 'rgba(4,8,6,0.55)'; ctx.fillRect(0, 0, W, H);
  ctx.strokeStyle = '#0e2418'; ctx.lineWidth = 1; ctx.beginPath();
  for (let x = 0; x <= W; x += W / 10) { ctx.moveTo(x, 0); ctx.lineTo(x, H); }
  for (let y = 0; y <= H; y += H / 4) { ctx.moveTo(0, y); ctx.lineTo(W, y); }
  ctx.stroke();
  let trig = 0; for (let i = 1; i < 500; i++) if (scopeBuf[i - 1] < 0 && scopeBuf[i] >= 0) { trig = i; break; }
  let pk = 0.05; for (let i = 0; i < 1024; i++) pk = Math.max(pk, Math.abs(scopeBuf[i]));
  const gain = Math.min(4, 0.9 / pk);
  ctx.beginPath();
  for (let x = 0; x < 512; x++) { const y = H / 2 - scopeBuf[trig + x] * gain * H * 0.45; x ? ctx.lineTo(x / 512 * W, y) : ctx.moveTo(0, y); }
  neonLine(ctx, '#3dff8b', 2);
  // spectrum + eq
  for (let i = 0; i < FN; i++) { fre[i] = scopeBuf[i] * hann[i]; fim[i] = 0; }
  fft(fre, fim);
  for (let i = 1; i < FN / 2; i++) { const db = 10 * Math.log10(fre[i] * fre[i] + fim[i] * fim[i] + 1e-12) - 20; spec[i] = db > spec[i] ? db : spec[i] * 0.88 + db * 0.12 - 0.6; }
  const ec = $('#eqcv');
  if (ec) {
    const g2 = ec.getContext('2d'), w = ec.width, h = ec.height;
    g2.clearRect(0, 0, w, h);
    g2.strokeStyle = '#18242a'; g2.lineWidth = 1; g2.beginPath();
    [100, 1000, 10000].forEach(f => { const x = Math.log(f / 20) / Math.log(1000) * w; g2.moveTo(x, 0); g2.lineTo(x, h); });
    [-12, -6, 0, 6, 12].forEach(d => { const y = h / 2 - d / 15 * h / 2; g2.moveTo(0, y); g2.lineTo(w, y); });
    g2.stroke();
    // spectrum bars
    const sr = 48000; g2.beginPath(); g2.moveTo(0, h);
    for (let x = 0; x <= w; x += 2) { const f = 20 * Math.pow(1000, x / w); const bin = Math.max(1, Math.min(FN / 2 - 1, Math.round(f / sr * FN)));
      const v = clamp((spec[bin] + 90) / 90, 0, 1); g2.lineTo(x, h - v * h); }
    g2.lineTo(w, h); g2.closePath();
    const gr = g2.createLinearGradient(0, 0, 0, h); gr.addColorStop(0, '#9a6bff66'); gr.addColorStop(1, '#9a6bff08'); g2.fillStyle = gr; g2.fill();
    if (eqCurve) {
      g2.beginPath();
      for (let i = 0; i < eqCurve.length; i++) { const x = i / (eqCurve.length - 1) * w, y = h / 2 - eqCurve[i] / 15 * h / 2; i ? g2.lineTo(x, y) : g2.moveTo(x, y); }
      neonLine(g2, get('eq_on') > 0.5 ? '#2bd9ff' : '#555', 2);
      g2.fillStyle = '#2bd9ff'; EQF.forEach((f, b) => { const x = Math.log(f / 20) / Math.log(1000) * w, y = h / 2 - get('eq' + (b + 1)) / 15 * h / 2; g2.beginPath(); g2.arc(x, y, 3.5, 0, 7); g2.fill(); });
    }
    g2.fillStyle = '#4a6a78'; g2.font = '15px Consolas, monospace'; g2.fillText('100', Math.log(5) / Math.log(1000) * w + 3, h - 5); g2.fillText('1k', Math.log(50) / Math.log(1000) * w + 3, h - 5); g2.fillText('10k', Math.log(500) / Math.log(1000) * w + 3, h - 5);
  }
  after.forEach(f => f()); after.clear();
  requestAnimationFrame(frame);
}

// ------------------------------------------------------------------ mod rings & menu
function refreshModRings() {
  document.querySelectorAll('.knob').forEach(k => {
    const id = k.dataset.p, d = KNOB_DEST[id], m = k.querySelector('.mring');
    if (!d) { m.style.background = 'none'; return; }
    let slot = -1;
    for (let i = 1; i <= 6; i++) if (get('p' + i + '_dst') === d && get('p' + i + '_src') > 0 && Math.abs(get('p' + i + '_amt')) > 0.001) { slot = i; break; }
    if (slot < 0) { m.style.background = 'none'; k.title = ''; return; }
    const amt = get('p' + slot + '_amt'), col = SRC_COL[get('p' + slot + '_src')];
    const c = (k._n || 0) * 270, span = Math.abs(amt) * 135;
    let a = c - span, b = c + span;
    if (get('p' + slot + '_src') >= 3 && get('p' + slot + '_src') !== 7) { a = amt > 0 ? c : c - span; b = amt > 0 ? c + span : c; }
    a = clamp(a, 0, 270); b = clamp(b, 0, 270);
    m.style.background = `conic-gradient(from 225deg, transparent 0deg ${a}deg, ${col} ${a}deg ${b}deg, transparent ${b}deg 360deg)`;
    m.style.filter = `drop-shadow(0 0 3px ${col})`;
  });
}
const menu = $('#menu');
function openMenu(ev, id) {
  const p = PI[id];
  menu.innerHTML = '';
  const add = (txt, fn, cls) => { const d = el('div', cls || '', txt); if (fn) d.onclick = () => { closeMenu(); fn(); }; menu.appendChild(d); };
  add(p.name, null, 'hd');
  let cc = null; for (const k in ccMap) if (ccMap[k] === id) cc = k;
  add('MIDI Learn' + (cc ? ' (now CC ' + cc + ')' : ''), () => startLearn(id));
  if (cc) add('Clear MIDI CC ' + cc, () => { delete ccMap[cc]; store.set('vn_ccmap', ccMap); Bridge.unlearn(p.index); });
  add('Reset to default', () => setParam(id, p.def));
  const d = KNOB_DEST[id];
  if (d) {
    menu.appendChild(el('div', 'sep'));
    add('Modulate ' + DSTS[d] + ' with', null, 'hd');
    [[1, 'LFO 1'], [2, 'LFO 2'], [3, 'Filter EG'], [6, 'Mod Wheel'], [5, 'Velocity']].forEach(([s, n]) => add('&nbsp;&nbsp;' + n, () => assignMod(s, d)));
    for (let i = 1; i <= 6; i++) if (get('p' + i + '_dst') === d && get('p' + i + '_src') > 0) { add('Remove ' + SRCS[get('p' + i + '_src')] + ' modulation', () => { setParam('p' + i + '_src', 0); setParam('p' + i + '_amt', 0); }); }
  }
  menu.style.display = 'block';
  const r = menu.getBoundingClientRect();
  menu.style.left = Math.min(ev.clientX, innerWidth - r.width - 8) + 'px';
  menu.style.top = Math.min(ev.clientY, innerHeight - r.height - 8) + 'px';
}
function closeMenu() { menu.style.display = 'none'; }
document.addEventListener('pointerdown', e => { if (!menu.contains(e.target)) closeMenu(); });
function assignMod(src, dst) {
  let slot = -1;
  for (let i = 1; i <= 6; i++) if (get('p' + i + '_src') === src && get('p' + i + '_dst') === dst) slot = i;
  if (slot < 0) for (let i = 1; i <= 6; i++) if (get('p' + i + '_src') === 0 || get('p' + i + '_dst') === 0 || Math.abs(get('p' + i + '_amt')) < 0.001) { slot = i; break; }
  if (slot < 0) slot = 6;
  setParam('p' + slot + '_src', src); setParam('p' + slot + '_dst', dst);
  if (Math.abs(get('p' + slot + '_amt')) < 0.001) setParam('p' + slot + '_amt', dst >= 2 && dst <= 4 ? 0.12 : 0.35);
  hint('p' + slot + '_amt', 'Routed ' + SRCS[src] + ' to ' + DSTS[dst] + ' in Mod Patch slot ' + slot + '. Adjust the amount slider to taste.');
  const s = document.querySelectorAll('.patch .hslider')[slot - 1];
  if (s) { s.animate([{ filter: 'drop-shadow(0 0 0 #ff7a3d)' }, { filter: 'drop-shadow(0 0 10px #ff7a3d)' }, { filter: 'drop-shadow(0 0 0 #ff7a3d)' }], { duration: 900, iterations: 2 }); }
}

// ------------------------------------------------------------------ MIDI learn
function startLearn(id) {
  learnTarget = id;
  document.querySelectorAll('.knob.learn').forEach(k => k.classList.remove('learn'));
  const k = document.querySelector('.knob[data-p="' + id + '"]'); if (k) k.classList.add('learn');
  hint(id, 'MIDI Learn: move a knob/fader on your controller to assign it...');
  Bridge.learn(PI[id].index);
}
function endLearn() {
  learnTarget = null; learnMode = false;
  $('#learnBtn').classList.remove('on'); document.body.classList.remove('learnmode');
  document.querySelectorAll('.knob.learn').forEach(k => k.classList.remove('learn'));
  store.set('vn_ccmap', ccMap);
}

// ------------------------------------------------------------------ notes & keyboard
let kbBase = 60, held = new Set(), keyEls = {};
const KB_LO = 36, KB_HI = 96;
function noteOn(n, v = 0.85) { if (n < 0 || n > 127) return; Bridge.noteOn(n, v); keyVis(n, true); }
function noteOff(n) { if (n < 0 || n > 127) return; Bridge.noteOff(n); keyVis(n, false); }
function keyVis(n, on) { const k = keyEls[n]; if (k) k.classList.toggle('down', on); }
function buildKeys() {
  const kb = $('#keys');
  const whites = []; for (let n = KB_LO; n <= KB_HI; n++) if (![1, 3, 6, 8, 10].includes(n % 12)) whites.push(n);
  const ww = 100 / whites.length;
  whites.forEach((n, i) => { const k = el('div', 'wk'); k.style.left = i * ww + '%'; k.style.width = ww + '%'; if (n % 12 === 0) k.appendChild(el('span', null, 'C' + (n / 12 - 1))); k.dataset.n = n; kb.appendChild(k); keyEls[n] = k; });
  for (let n = KB_LO; n <= KB_HI; n++) if ([1, 3, 6, 8, 10].includes(n % 12)) {
    const wi = whites.indexOf(n - 1); const k = el('div', 'bk'); k.style.left = ((wi + 1) * ww - ww * 0.31) + '%'; k.style.width = ww * 0.62 + '%'; k.dataset.n = n; kb.appendChild(k); keyEls[n] = k;
  }
  let mouseNote = -1, down = false;
  const velFromY = (e, t) => { const r = t.getBoundingClientRect(); return clamp(0.35 + 0.65 * (e.clientY - r.top) / r.height, 0.2, 1); };
  kb.addEventListener('pointerdown', e => { const t = e.target.closest('[data-n]'); if (!t) return; down = true; kb.setPointerCapture(e.pointerId); mouseNote = +t.dataset.n; noteOn(mouseNote, velFromY(e, t)); });
  kb.addEventListener('pointermove', e => { if (!down) return; const t = document.elementFromPoint(e.clientX, e.clientY); const k = t && t.closest && t.closest('#keys [data-n]'); if (k && +k.dataset.n !== mouseNote) { noteOff(mouseNote); mouseNote = +k.dataset.n; noteOn(mouseNote, velFromY(e, k)); } });
  const up = () => { if (down) { down = false; noteOff(mouseNote); mouseNote = -1; } };
  kb.addEventListener('pointerup', up); kb.addEventListener('pointercancel', up);
}
const KEYMAP = { KeyA: 0, KeyW: 1, KeyS: 2, KeyE: 3, KeyD: 4, KeyF: 5, KeyT: 6, KeyG: 7, KeyY: 8, KeyH: 9, KeyU: 10, KeyJ: 11, KeyK: 12, KeyO: 13, KeyL: 14, KeyP: 15, Semicolon: 16 };
const pressed = {};
function setOct(b) { kbBase = clamp(b, 24, 96); $('#octTxt').textContent = 'C' + (kbBase / 12 - 1); }
window.addEventListener('keydown', e => {
  if (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT' || e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.code === 'KeyZ') { setOct(kbBase - 12); return; }
  if (e.code === 'KeyX') { setOct(kbBase + 12); return; }
  if (e.code === 'Space') { e.preventDefault(); panic(); return; }
  const o = KEYMAP[e.code]; if (o == null || o < 0 || pressed[e.code] != null) return;
  pressed[e.code] = kbBase + o; noteOn(kbBase + o, 0.85);
});
window.addEventListener('keyup', e => { const n = pressed[e.code]; if (n != null) { noteOff(n); delete pressed[e.code]; } });
window.addEventListener('blur', () => { for (const c in pressed) { noteOff(pressed[c]); delete pressed[c]; } });
function panic() { Bridge.panic(); Object.values(keyEls).forEach(k => k.classList.remove('down')); $('#holdBtn').classList.remove('on'); Bridge.sustain(false); }

function wheels() {
  const mk = (id, spring, fn) => {
    const w = $(id), th = w.querySelector('.w'); let v = spring ? 0.5 : 0;
    const draw = () => th.style.top = ((1 - v) * 84 + 17) + '%';
    const setV = x => { v = clamp(x, 0, 1); draw(); fn(v); };
    w.addEventListener('pointerdown', e => {
      w.setPointerCapture(e.pointerId); let y0 = e.clientY, v0 = v;
      const mv = ev => setV(v0 + (y0 - ev.clientY) / 100);
      const up = () => { w.removeEventListener('pointermove', mv); w.removeEventListener('pointerup', up); if (spring) { const s0 = v, t0 = performance.now(); const anim = t => { const k = Math.min(1, (t - t0) / 150); setV(s0 + (0.5 - s0) * k); if (k < 1) requestAnimationFrame(anim); }; requestAnimationFrame(anim); } };
      w.addEventListener('pointermove', mv); w.addEventListener('pointerup', up);
    });
    draw();
    return setV;
  };
  window._setPB = mk('#pbWheel', true, v => Bridge.bend(v * 2 - 1));
  window._setMW = mk('#modWheel', false, v => Bridge.wheel(v));
}

// ------------------------------------------------------------------ Web MIDI
let midiCh = 0;  // 0 = omni
function midiBlink() { const l = $('#midiLed'); l.classList.add('on'); clearTimeout(l._t); l._t = setTimeout(() => l.classList.remove('on'), 80); }
function handleCC(cc, val) {
  if (learnTarget) {
    const id = learnTarget;
    for (const k in ccMap) if (ccMap[k] === id) delete ccMap[k];
    ccMap[cc] = id; endLearn(); hint(id, 'Mapped to MIDI CC ' + cc); return;
  }
  const id = ccMap[cc];
  if (id) { const p = PI[id]; setParam(id, p.min + (val / 127) * (p.max - p.min)); return; }
  if (cc === 1) { window._setMW && window._setMW(val / 127); }
  else if (cc === 64) Bridge.sustain(val >= 64);
  else if (cc === 120 || cc === 123) panic();
}
function initWebMidi() {
  const selIn = $('#midiIn');
  if (!navigator.requestMIDIAccess) { selIn.innerHTML = '<option>MIDI not supported</option>'; return; }
  navigator.requestMIDIAccess({ sysex: false }).then(acc => {
    const refresh = () => {
      const cur = selIn.value;
      selIn.innerHTML = '<option value="*">All MIDI inputs</option>';
      acc.inputs.forEach(i => { const o = el('option', null, i.name); o.value = i.id; selIn.appendChild(o); });
      selIn.value = [...selIn.options].some(o => o.value === cur) ? cur : '*';
      acc.inputs.forEach(i => { i.onmidimessage = (selIn.value === '*' || selIn.value === i.id) ? onMidi : null; });
    };
    acc.onstatechange = refresh; selIn.onchange = refresh; refresh();
  }).catch(() => { selIn.innerHTML = '<option>MIDI blocked here</option>'; selIn.title = 'Web MIDI is blocked in this frame. Download the HTML file and open it in Chrome or Edge.'; });
}
function onMidi(m) {
  const [st, d1 = 0, d2 = 0] = m.data; const type = st & 0xf0, ch = (st & 0x0f) + 1;
  if (st >= 0xf0) return;
  if (midiCh && ch !== midiCh) return;
  midiBlink();
  if (type === 0x90 && d2 > 0) noteOn(d1, d2 / 127);
  else if (type === 0x80 || (type === 0x90 && d2 === 0)) noteOff(d1);
  else if (type === 0xB0) handleCC(d1, d2);
  else if (type === 0xE0) { const v = ((d2 << 7) | d1) / 16383; Bridge.bend(v * 2 - 1); }
  else if (type === 0xC0) loadPresetIndex(d1);
}

// ------------------------------------------------------------------ presets
let userPresets = store.get('vn_user_presets', []);
let curName = 'Init Neon';
function allPresets() { return VN_PRESETS.concat(userPresets.map(u => Object.assign({ user: true, cat: 'User' }, u))); }
function fillPresetSel() {
  const s = $('#presetSel'); s.innerHTML = '';
  const cats = {}; allPresets().forEach((p, i) => { (cats[p.cat] = cats[p.cat] || []).push([p, i]); });
  for (const c in cats) { const g = el('optgroup'); g.label = c === 'User' ? 'User presets' : c; cats[c].forEach(([p, i]) => { const o = el('option', null, String(i + 1).padStart(2, '0') + '  ' + p.name); o.value = i; g.appendChild(o); }); s.appendChild(g); }
}
function setPresetLabel(name) { curName = name; const s = $('#presetSel'); const i = allPresets().findIndex(p => p.name === name); if (i >= 0) s.value = i; }
function applyValues(vals, name) {
  P.forEach(p => { const v = vals[p.id] != null ? vals[p.id] : p.def; setParam(p.id, v); });
  curName = name; Bridge.name(name);
}
function loadPresetIndex(i) {
  const all = allPresets(); if (!all.length) return;
  i = ((i % all.length) + all.length) % all.length;
  const pr = all[i];
  const vals = {}; P.forEach(p => vals[p.id] = p.def);
  // arp / tempo settings belong to the preset; host sync is a global preference
  Object.assign(vals, pr.p); vals.host_sync = get('host_sync');
  applyValues(vals, pr.name);
  $('#presetSel').value = i;
  hint('master', '<b style="color:#22e8ff">' + pr.name + '</b> loaded. ');
}
function currentValues() { const o = {}; P.forEach(p => { if (Math.abs(state[p.index] - p.def) > 1e-6) o[p.id] = +state[p.index].toFixed(4); }); return o; }
function nameDialog(def, cb) {
  const d = el('div'); d.style.cssText = 'position:fixed;inset:0;z-index:70;background:#0009;display:flex;align-items:center;justify-content:center';
  d.innerHTML = '<div class="box" style="padding:18px;display:flex;gap:8px;align-items:center;background:#121218"><span style="font-size:12px;color:#aab">Preset name</span><input id="pn" maxlength="28" style="background:#071012;color:#9effe9;border:1px solid #1d3a3f;border-radius:4px;padding:6px 8px;font-family:Consolas,monospace;outline:none;width:220px"><button class="btn" id="pok">Save</button><button class="btn" id="pcx">Cancel</button></div>';
  document.body.appendChild(d);
  const inp = d.querySelector('#pn'); inp.value = def; inp.focus(); inp.select();
  const done = ok => { const v = inp.value.trim(); d.remove(); if (ok && v) cb(v); };
  d.querySelector('#pok').onclick = () => done(true); d.querySelector('#pcx').onclick = () => done(false);
  inp.addEventListener('keydown', e => { e.stopPropagation(); if (e.key === 'Enter') done(true); if (e.key === 'Escape') done(false); });
}
function initPresets() {
  fillPresetSel();
  $('#presetSel').addEventListener('change', e => { loadPresetIndex(+e.target.value); e.target.blur(); });
  $('#prevP').onclick = () => loadPresetIndex((+$('#presetSel').value || 0) - 1);
  $('#nextP').onclick = () => loadPresetIndex((+$('#presetSel').value || 0) + 1);
  $('#saveP').onclick = () => nameDialog(curName.startsWith('Init') ? 'My Patch' : curName, name => {
    const ex = userPresets.findIndex(u => u.name === name);
    const pr = { name, p: currentValues() };
    if (ex >= 0) userPresets[ex] = pr; else userPresets.push(pr);
    store.set('vn_user_presets', userPresets); fillPresetSel(); setPresetLabel(name); curName = name; Bridge.name(name);
    hint('master', 'Saved user preset "' + name + '".');
  });
  $('#exportP').onclick = () => {
    const blob = new Blob([JSON.stringify({ synth: 'Virtual Neon', version: 1, name: curName, p: currentValues(), cc: ccMap }, null, 1)], { type: 'application/json' });
    const a = el('a'); a.href = URL.createObjectURL(blob); a.download = curName.replace(/[^\w\- ]+/g, '') + '.vnpreset'; document.body.appendChild(a); a.click(); a.remove();
  };
  $('#importP').onclick = () => $('#importFile').click();
  $('#importFile').onchange = async e => {
    const f = e.target.files[0]; if (!f) return;
    try { const j = JSON.parse(await f.text()); const name = j.name || f.name.replace(/\.\w+$/, '');
      const vals = {}; P.forEach(p => vals[p.id] = p.def); Object.assign(vals, j.p || {}); applyValues(vals, name);
      userPresets = userPresets.filter(u => u.name !== name); userPresets.push({ name, p: j.p || {} }); store.set('vn_user_presets', userPresets); fillPresetSel(); setPresetLabel(name);
    } catch (err) { hint('master', 'Could not read that preset file.'); }
    e.target.value = '';
  };
  $('#randP').onclick = surprise;
}
function surprise() {
  const R = (a, b) => a + Math.random() * (b - a), I = (a, b) => Math.floor(R(a, b + 1)), pick = a => a[I(0, a.length - 1)];
  const vals = {}; P.forEach(p => vals[p.id] = p.def);
  Object.assign(vals, {
    osc1_wave: I(0, 19), osc1_shape: R(0, 1), osc2_wave: I(0, 19), osc2_shape: R(0, 1), osc2_level: R(0.2, 0.8), osc2_semi: pick([0, 0, 0, 7, 12, -12, 5]),
    osc2_fine: R(-15, 15), osc2_mod: pick([0, 0, 0, 1, 2]), osc3_level: pick([0, 0, 0.4]), osc3_oct: -1,
    flt_type: pick([0, 0, 1, 1, 2, 3]), flt_cutoff: R(0.3, 0.8), flt_reso: R(0, 0.7), flt_env: R(-0.2, 0.7), feg_a: R(0, 0.5), feg_d: R(0.3, 0.8), feg_s: R(0, 0.8),
    aeg_a: pick([0, 0.05, 0.3, 0.6]), aeg_d: R(0.4, 0.8), aeg_s: R(0.2, 1), aeg_r: R(0.3, 0.75), voice_mode: pick([0, 0, 0, 1, 2]), glide: pick([0, 0, 0.15]),
    p1_src: pick([1, 2]), p1_dst: pick([5, 6, 9, 15]), p1_amt: R(-0.5, 0.5), lfo1_rate: R(0.2, 0.7), lfo2_rate: R(0.2, 0.7), lfo1_wave: I(0, 4),
    mfx_type: I(0, 3), mfx_mix: R(0.2, 0.7), dly_div: pick([3, 6, 7]), dly_mix: R(0.1, 0.35), arp_on: pick([0, 0, 0, 1]), arp_type: I(0, 4), arp_range: I(1, 3)
  });
  for (let i = 1; i <= 16; i++) vals['arp_s' + i] = Math.random() < 0.8 ? 1 : 0;
  vals.host_sync = get('host_sync');
  applyValues(vals, 'Random Patch #' + I(100, 999));
}

// ------------------------------------------------------------------ status
let vleds = [];
function setStatus(led, voices) {
  vleds.forEach((l, i) => l.classList.toggle('on', i < voices));
  if (window._arpSteps) [...window._arpSteps.children].forEach((s, i) => s.classList.toggle('cur', i === led && get('arp_on') > 0.5));
}
function refreshSyncVis() {
  const vis = (id, on) => { const k = document.querySelector('.knob[data-p="' + id + '"]'); if (k) k.closest('.cell').style.opacity = on ? 1 : 0.35; };
  vis('dly_time', get('dly_sync') < 0.5); vis('lfo1_rate', get('lfo1_tsync') < 0.5); vis('lfo2_rate', get('lfo2_tsync') < 0.5);
}

// ------------------------------------------------------------------ layout scaling
function fit() {
  const st = $('#stage'); const W = 1640, H = st.scrollHeight || 980;
  const s = Math.max(0.45, Math.min(innerWidth / W, IS_JUCE ? innerHeight / H : 10, 1.4));
  st.style.transform = `scale(${s})`; st.style.width = W + 'px';
  st.style.marginLeft = Math.max(0, (innerWidth - W * s) / 2) + 'px';
  document.body.style.height = (H * s) + 'px';
}

// ------------------------------------------------------------------ boot
function boot() {
  const vl = $('#vleds'); for (let i = 0; i < 8; i++) { const l = el('span', 'led'); vl.appendChild(l); vleds.push(l); }
  const ch = $('#midiCh'); ch.innerHTML = '<option value="0">Omni</option>' + Array.from({ length: 16 }, (_, i) => `<option value="${i + 1}">${i + 1}</option>`).join('');
  ch.value = store.get('vn_midich', 0); midiCh = +ch.value; ch.onchange = () => { midiCh = +ch.value; store.set('vn_midich', midiCh); };
  build(); buildKeys(); wheels(); initPresets(); setOct(60);
  $('#learnBtn').onclick = () => { learnMode = !learnMode; $('#learnBtn').classList.toggle('on', learnMode); document.body.classList.toggle('learnmode', learnMode);
    if (learnMode) $('#hint').innerHTML = '<b>MIDI Learn:</b> click a control, then move a knob on your MIDI controller. Click Learn again to cancel.'; else endLearn(); };
  $('#panicBtn').onclick = panic;
  $('#helpBtn').onclick = () => $('#help').classList.add('show');
  $('#help').onclick = () => $('#help').classList.remove('show');
  $('#octDn').onclick = () => setOct(kbBase - 12); $('#octUp').onclick = () => setOct(kbBase + 12);
  $('#holdBtn').onclick = () => { const on = !$('#holdBtn').classList.contains('on'); $('#holdBtn').classList.toggle('on', on); Bridge.sustain(on); };
  refreshAll();
  window.addEventListener('resize', fit); fit(); setTimeout(fit, 50);
  requestAnimationFrame(frame);
  setTimeout(initPreviewWasm, 30);
  if (IS_JUCE) {
    $('#overlay').remove(); $('#power').style.display = 'none';
    $('#midiIn').innerHTML = '<option>Host / device MIDI</option>'; $('#midiIn').disabled = true;
    $('#midiCh').disabled = true; $('#midiCh').title = 'Channel filtering is handled by the host';
    $('#exportP').style.display = 'none'; $('#importP').style.display = 'none';
    Bridge.start();
  } else {
    const go = async () => {
      try { await Bridge.start(); $('#overlay').remove(); $('#power').classList.add('on'); initWebMidi(); }
      catch (e) { $('#overlay p:last-of-type').textContent = 'Audio could not start: ' + e.message; console.error(e); }
    };
    if (!window.VN_WASM_B64 && location.protocol === 'file:') {
      $('#overlay p:last-of-type').innerHTML = 'This is the <b>source</b> page (web/index.html), which only works from a web server.<br>Open <b>VirtualNeon.html</b> instead: the all-in-one file in the top folder of the zip (also in <b>dist/</b>).';
      $('#startBtn').disabled = true; $('#startBtn').style.opacity = 0.4; $('#power').disabled = true;
      return;
    }
    $('#startBtn').onclick = go;
    $('#power').onclick = go;
  }
  ready = true;
  window.VN = { setParam, get, noteOn, noteOff, state, loadPresetIndex, audioMode: () => Bridge.mode ? Bridge.mode() : 'juce' };   // handy for debugging / testing
}
boot();
})();
