// Virtual Neon AudioWorklet: runs the shared C++ engine compiled to WebAssembly.
class VirtualNeonProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const mod = new WebAssembly.Module(options.processorOptions.wasm);
    this.inst = new WebAssembly.Instance(mod, {});
    this.e = this.inst.exports;
    this.e.vn_init(sampleRate);
    const init = options.processorOptions.params || [];
    for (let i = 0; i < init.length; i++) this.e.vn_set_param(i, init[i]);
    this.lPtr = this.e.vn_out_l(); this.rPtr = this.e.vn_out_r();
    this.counter = 0;
    this.port.onmessage = (ev) => {
      const m = ev.data, e = this.e;
      switch (m.t) {
        case 'p': e.vn_set_param(m.i, m.v); break;
        case 'on': e.vn_note_on(m.n, m.v); break;
        case 'off': e.vn_note_off(m.n); break;
        case 'pb': e.vn_pitch_bend(m.v); break;
        case 'mw': e.vn_mod_wheel(m.v); break;
        case 'sus': e.vn_sustain(m.v ? 1 : 0); break;
        case 'panic': e.vn_all_off(); break;
        case 'all': for (let i = 0; i < m.v.length; i++) e.vn_set_param(i, m.v[i]); break;
      }
    };
    this.port.postMessage({ t: 'ready' });
  }
  process(inputs, outputs) {
    const out = outputs[0];
    const n = out[0].length;
    this.e.vn_process(n);
    const mem = this.e.memory.buffer;
    out[0].set(new Float32Array(mem, this.lPtr, n));
    if (out[1]) out[1].set(new Float32Array(mem, this.rPtr, n));
    if ((this.counter += n) >= 1536) {
      this.counter = 0;
      this.port.postMessage({ t: 'st', led: this.e.vn_arp_led(), voices: this.e.vn_active_voices() });
    }
    return true;
  }
}
registerProcessor('virtual-neon', VirtualNeonProcessor);
