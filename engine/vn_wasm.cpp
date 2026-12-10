// WebAssembly entry points for the browser build (used by web/vn-worklet.js).
// Build: tools/build_wasm.sh  (clang --target=wasm32, no libc needed)
#include "vn_engine.h"

extern "C" {
void* memset(void* d, int c, unsigned long n) { unsigned char* p = (unsigned char*)d; while (n--) *p++ = (unsigned char)c; return d; }
void* memcpy(void* d, const void* s, unsigned long n) { unsigned char* a = (unsigned char*)d; const unsigned char* b = (const unsigned char*)s; while (n--) *a++ = *b++; return d; }
void* memmove(void* d, const void* s, unsigned long n) {
  unsigned char* a = (unsigned char*)d; const unsigned char* b = (const unsigned char*)s;
  if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; }
  return d;
}
}

static vn::Engine g_engine;
static float g_outL[128], g_outR[128];

#define EXPORT(name) __attribute__((export_name(#name)))

extern "C" {
EXPORT(vn_init) void vn_init(float sr) { g_engine.init(sr); }
EXPORT(vn_param_count) int vn_param_count() { return vn::NUM_PARAMS; }
EXPORT(vn_set_param) void vn_set_param(int id, float v) { g_engine.setParam(id, v); }
EXPORT(vn_note_on) void vn_note_on(int note, float vel) { g_engine.noteOn(note, vel); }
EXPORT(vn_note_off) void vn_note_off(int note) { g_engine.noteOff(note); }
EXPORT(vn_pitch_bend) void vn_pitch_bend(float b) { g_engine.pitchBend(b); }
EXPORT(vn_mod_wheel) void vn_mod_wheel(float w) { g_engine.modWheel(w); }
EXPORT(vn_sustain) void vn_sustain(int on) { g_engine.sustainPedal(on); }
EXPORT(vn_all_off) void vn_all_off() { g_engine.allNotesOff(); }
EXPORT(vn_arp_led) int vn_arp_led() { return g_engine.arpLed; }
EXPORT(vn_active_voices) int vn_active_voices() { return g_engine.activeVoices(); }
EXPORT(vn_out_l) float* vn_out_l() { return g_outL; }
EXPORT(vn_out_r) float* vn_out_r() { return g_outR; }
EXPORT(vn_tables) void vn_tables() { vn::initTables(); }
EXPORT(vn_wt_frame) const float* vn_wt_frame(int set, int frame) { return vn::g_wt[set & 15][frame & 7][0]; }
EXPORT(vn_process) void vn_process(int n) { if (n > 128) n = 128; g_engine.process(g_outL, g_outR, n); }
}
