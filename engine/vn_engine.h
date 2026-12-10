// =====================================================================
//  Virtual Neon - polyphonic virtual analog engine
//  Header-only, dependency-free (no libc) so the exact same code is used
//  by the browser build (WebAssembly) and the VST3 / Standalone build (JUCE).
// =====================================================================
#pragma once
#include "vn_params.h"

// Portability: GCC/Clang (incl. the freestanding WebAssembly build) use compiler builtins so no libc is
// needed; MSVC has no __builtin_* functions, so it uses the C runtime equivalents.
#if defined(_MSC_VER) && !defined(__clang__)
  #include <string.h>
  #include <math.h>
  #define VN_MEMCPY(d, s, n) memcpy (d, s, n)
  #define VN_MEMSET(d, c, n) memset (d, c, n)
  #define VN_FABSF(x) fabsf (x)
  #define VN_SQRTF(x) sqrtf (x)
#else
  #define VN_MEMCPY(d, s, n) __builtin_memcpy (d, s, n)
  #define VN_MEMSET(d, c, n) __builtin_memset (d, c, n)
  #define VN_FABSF(x) __builtin_fabsf (x)
  #define VN_SQRTF(x) __builtin_sqrtf (x)
#endif

namespace vn {

// ------------------------------------------------------------------ math
static const float PI = 3.14159265358979f;
static const float TWO_PI = 6.28318530717959f;

static inline float vabs(float x) { return VN_FABSF(x); }
static inline float vsqrt(float x) { return VN_SQRTF(x); }
static inline float vmin(float a, float b) { return a < b ? a : b; }
static inline float vmax(float a, float b) { return a > b ? a : b; }
static inline float vclamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline int vfloori(float x) { int i = (int)x; return (x < (float)i) ? i - 1 : i; }
static inline float vfrac(float x) { return x - (float)vfloori(x); }

static inline float vsin(float x) {
  float k = (float)vfloori(x * (1.0f / TWO_PI) + 0.5f);
  x -= k * TWO_PI;
  if (x > PI * 0.5f) x = PI - x;
  else if (x < -PI * 0.5f) x = -PI - x;
  float x2 = x * x;
  return x * (1.f + x2 * (-1.6666667e-1f + x2 * (8.3333333e-3f + x2 * (-1.9841270e-4f +
         x2 * (2.7557319e-6f + x2 * (-2.5052108e-8f))))));
}
static inline float vcos(float x) { return vsin(x + PI * 0.5f); }
static inline float vtan(float x) { return vsin(x) / vcos(x); }

static inline float vexp2(float x) {
  if (x < -126.f) return 0.f;
  if (x > 126.f) x = 126.f;
  int i = vfloori(x);
  float f = x - (float)i;
  float p = 1.f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f +
            f * (0.00133336f + f * (0.00015404f + f * 0.0000152527f))))));
  int bits = (i + 127) << 23;
  float s;
  VN_MEMCPY(&s, &bits, 4);
  return p * s;
}
static inline float vtanh(float x) {
  if (x > 3.f) return 1.f;
  if (x < -3.f) return -1.f;
  float x2 = x * x;
  return x * (27.f + x2) / (27.f + 9.f * x2);
}
static inline float mtof(float note) { return 440.f * vexp2((note - 69.f) * (1.f / 12.f)); }

struct Rng {
  unsigned s;
  inline unsigned next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  inline float bi() { return (float)(next() & 0xFFFFFF) * (2.f / 16777215.f) - 1.f; }
  inline float uni() { return (float)(next() & 0xFFFFFF) * (1.f / 16777215.f); }
};

// ------------------------------------------------------------------ constants
enum { MAX_VOICES = 8, CR = 8, WT_SETS = 16, WT_FRAMES = 8, WT_LEVELS = 8, WT_SIZE = 1024,
       NUM_SRC = 8, NUM_DST = 17, NUM_PATCH = 6, MAX_HELD = 16,
       MFX_BUF = 8192, DLY_BUF = 1 << 19 };

enum Dest { D_OFF, D_PITCH, D_O1P, D_O2P, D_O3P, D_O1S, D_O2S, D_O3S, D_O2LVL,
            D_CUTOFF, D_RESO, D_AMP, D_PAN, D_LFO1RATE, D_LFO2RATE, D_FXDEPTH, D_DLYTIME };

// tempo divisions (beats) used by LFO + delay sync:  1/1 1/2 1/4 1/8 1/16 1/32 1/4T 1/8T 1/16T
static const float kDivBeats[9] = {4.f, 2.f, 1.f, 0.5f, 0.25f, 0.125f, 2.f / 3.f, 1.f / 3.f, 1.f / 6.f};
// arp resolution (beats):  1/24 1/16 1/12 1/8 1/6 1/4  (same set as the microKORG)
static const float kArpBeats[6] = {1.f / 6.f, 0.25f, 1.f / 3.f, 0.5f, 2.f / 3.f, 1.f};

// ------------------------------------------------------------------ wavetables
inline float g_wt[WT_SETS][WT_FRAMES][WT_LEVELS][WT_SIZE];
inline float g_sinT[WT_SIZE];
inline bool g_wtReady = false;

static inline float wtFold(float y) {  // triangle wave folder
  float t = (y + 1.f) * 0.25f;
  t = vfrac(t) * 4.f;
  return 1.f - vabs(t - 2.f);
}
static inline float gauss(float k, float c, float w) { float d = (k - c) / w; return vexp2(-d * d * 1.4427f); }

// fills either time samples (returns true) or harmonic amplitudes a[1..256] (returns false)
static bool wtDesign(int set, int frame, float* x, float* a, Rng& r) {
  float m = frame / 7.f;
  switch (set) {
    case 0: { float pw = 0.5f - m * 0.46f; for (int i = 0; i < WT_SIZE; i++) x[i] = ((float)i / WT_SIZE) < pw ? 1.f : -1.f; return true; }
    case 1: { float k0 = 1.f + m * 22.f; for (int k = 1; k <= 256; k++) a[k] = 0.25f / k + gauss((float)k, k0, 1.6f); return false; }
    case 2: {  // organ registrations on drawbar harmonics 1,2,3,4,6,8,10,12,16
      static const float reg[8][9] = {{1,0,0,0,0,0,0,0,0},{1,1,0,0,0,0,0,0,0},{1,.8f,.8f,0,0,0,0,0,0},{1,1,1,.8f,0,0,0,0,0},
                                      {1,.8f,1,.6f,.6f,.6f,0,0,0},{1,1,1,1,1,1,0,0,0},{1,1,1,1,1,1,1,1,1},{.6f,.2f,1,.2f,1,.2f,1,.3f,1}};
      static const int hk[9] = {1,2,3,4,6,8,10,12,16};
      for (int k = 0; k <= 256; k++) a[k] = 0;
      for (int j = 0; j < 9; j++) a[hk[j]] = reg[frame][j];
      return false; }
    case 3: { for (int k = 0; k <= 256; k++) a[k] = 0;
      a[1] = 1.f; a[3] = 0.5f; a[5 + frame] = 0.6f; a[9 + 2 * frame] = 0.45f; a[14 + 3 * frame] = 0.35f; a[21 + 4 * frame] = 0.25f; return false; }
    case 4: { float I = m * 4.5f; for (int i = 0; i < WT_SIZE; i++) { float t = (float)i / WT_SIZE; x[i] = vsin(TWO_PI * t + I * vsin(TWO_PI * 7.f * t)); } return true; }
    case 5: { float rr = 1.f + m * 7.f; for (int i = 0; i < WT_SIZE; i++) { float t = (float)i / WT_SIZE; x[i] = 2.f * vfrac(t * rr) - 1.f; } return true; }
    case 6: { float g = 1.f + m * 6.f; for (int i = 0; i < WT_SIZE; i++) x[i] = wtFold(vsin(TWO_PI * i / WT_SIZE) * g); return true; }
    case 7: { for (int i = 0; i < WT_SIZE; i++) { float t = (float)i / WT_SIZE; float s = 1.f - 2.f * t; float q = t < 0.5f ? 1.f : -1.f; x[i] = s * (1.f - m) + q * m; } return true; }
    case 8: { for (int k = 0; k <= 256; k++) a[k] = 0; a[1] = 0.7f; a[2 + frame * 2] = 1.f; a[3 + frame * 3] += 0.4f; return false; }
    case 9: {  // vowels A E I O U A E I  (formants in harmonic numbers @110 Hz)
      static const float F1[8] = {6.6f, 4.8f, 2.5f, 5.2f, 2.7f, 6.6f, 4.8f, 2.5f};
      static const float F2[8] = {9.9f, 16.7f, 20.8f, 7.6f, 7.9f, 9.9f, 16.7f, 20.8f};
      for (int k = 1; k <= 256; k++) a[k] = 0.05f / k + gauss((float)k, F1[frame], 1.3f) + 0.6f * gauss((float)k, F2[frame], 2.f) + 0.2f * gauss((float)k, 27.f, 3.f);
      return false; }
    case 10: { float L = vexp2(5.f - m * 4.f); for (int i = 0; i < WT_SIZE; i++) { float s = vsin(TWO_PI * i / WT_SIZE) * L; x[i] = (float)vfloori(s + 0.5f) / L; } return true; }
    case 11: { r.s = 12345u + frame * 777u; float dens = 0.15f + 0.6f * m;
      for (int k = 1; k <= 256; k++) { float u = r.uni(); float v = r.uni(); a[k] = (u < dens || k == 1) ? (0.3f + v) / (1.f + 0.15f * k) : 0.f; } return false; }
    case 12: { for (int k = 1; k <= 256; k++) a[k] = (k == 1) ? 1.f : ((k % 2 == 0) ? 0.8f * vexp2(-(1.4f - m * 1.1f) * (float)k * 0.25f) : 0.f); return false; }
    case 13: { float rr = 1.f + m * 12.f; for (int i = 0; i < WT_SIZE; i++) { float t = (float)i / WT_SIZE; x[i] = vsin(TWO_PI * t * rr) * (1.f - t); } return true; }
    case 14: { float n = 1.f + frame; for (int i = 0; i < WT_SIZE; i++) { float t = (float)i / WT_SIZE; x[i] = vfrac(t * n) < 0.12f ? 1.f : -0.15f; } return true; }
    default: { float sp = 0.02f + m * 0.23f; for (int k = 1; k <= 256; k++) a[k] = (1.f / k) * (0.5f + 0.5f * vcos(TWO_PI * k * sp)); return false; }
  }
}

// Builds 16 wavetable sets x 8 morph frames x 8 band-limited mip levels.
// Call once before any Engine::init (the JUCE side wraps it in std::call_once).
static void initTables() {
  if (g_wtReady) return;
  for (int i = 0; i < WT_SIZE; i++) g_sinT[i] = vsin(TWO_PI * (float)i / WT_SIZE);
  static float x[WT_SIZE], re[257], im[257], a[257], tmp[WT_SIZE];
  Rng r; r.s = 1u;
  for (int s = 0; s < WT_SETS; s++)
    for (int f = 0; f < WT_FRAMES; f++) {
      for (int k = 0; k <= 256; k++) { re[k] = 0; im[k] = 0; a[k] = 0; }
      if (wtDesign(s, f, x, a, r)) {  // DFT of time-domain design
        for (int k = 1; k <= 256; k++) {
          float sr = 0, si = 0;
          for (int i = 0; i < WT_SIZE; i++) { int idx = (k * i) & (WT_SIZE - 1); si += x[i] * g_sinT[idx]; sr += x[i] * g_sinT[(idx + 256) & (WT_SIZE - 1)]; }
          re[k] = sr * (2.f / WT_SIZE); im[k] = si * (2.f / WT_SIZE);
        }
      } else {
        for (int k = 1; k <= 256; k++) im[k] = a[k];
      }
      float gain = 1.f;
      for (int L = 0; L < WT_LEVELS; L++) {
        int lim = 256 >> L;
        for (int i = 0; i < WT_SIZE; i++) {
          float y = 0;
          for (int k = 1; k <= lim; k++) {
            if (re[k] == 0.f && im[k] == 0.f) continue;
            int idx = (k * i) & (WT_SIZE - 1);
            y += im[k] * g_sinT[idx] + re[k] * g_sinT[(idx + 256) & (WT_SIZE - 1)];
          }
          tmp[i] = y;
        }
        if (L == 0) { float pk = 1e-6f; for (int i = 0; i < WT_SIZE; i++) pk = vmax(pk, vabs(tmp[i])); gain = 1.f / pk; }
        for (int i = 0; i < WT_SIZE; i++) g_wt[s][f][L][i] = tmp[i] * gain;
      }
    }
  g_wtReady = true;
}

// ------------------------------------------------------------------ building blocks
static inline float polyblep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}

struct Env {
  int stage; float v;
  inline void on() { stage = 1; }
  inline void off() { if (stage) stage = 4; }
  inline float tick(float aInc, float dC, float s, float rC) {
    switch (stage) {
      case 1: v += aInc; if (v >= 1.f) { v = 1.f; stage = 2; } break;
      case 2: v = s + (v - s) * dC; if (vabs(v - s) < 1e-4f) { v = s; stage = 3; } break;
      case 3: v = s; break;
      case 4: v *= rC; if (v < 1e-5f) { v = 0; stage = 0; } break;
    }
    return v;
  }
};

struct SVF {
  float ic1, ic2;
  inline void tick(float v0, float a1, float a2, float a3, float& lp, float& bp) {
    float v3 = v0 - ic2;
    float v1 = a1 * ic1 + a2 * v3;
    float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
    lp = v2; bp = v1;
  }
};

struct Biquad {
  float b0, b1, b2, a1, a2, z1[2], z2[2];
  inline float tick(float x, int c) {
    float y = b0 * x + z1[c];
    z1[c] = b1 * x - a1 * y + z2[c];
    z2[c] = b2 * x - a2 * y;
    return y;
  }
};

struct Voice {
  int active, note, gate, sustained;
  unsigned age;
  float vel, pitch, target;
  float ph[3], ph2[3];
  Env aeg, feg;
  SVF f1, f2;
  float lph[2], lval[2], lsh[2];
  // control-rate cache
  float dt[3], dt2[3], shape[3], lvl[3];
  float a1, a2, a3, k, b1, b2, b3, k2;
  float gain, gL, gR;
};

struct HeldNote { int note; float vel; int down; };

// ------------------------------------------------------------------ engine
struct Engine {
  float p[NUM_PARAMS];
  float sr;
  Voice v[MAX_VOICES];
  unsigned ageCounter;
  int crCount;
  Rng rng;

  // performance state
  float bend, wheel;
  int sustain;
  int monoStack[MAX_HELD]; int monoCount;
  float lastPitch;

  // global LFOs (for FX destinations and non-key-synced voices)
  float glph[2], glval[2], glsh[2];
  float gDest[NUM_DST];

  // tempo / transport
  float hostBpm; int hostPlaying; double hostPpq; long lastHostStep;

  // arp
  HeldNote held[MAX_HELD]; int heldCount, physDown;
  int arpPlaying[MAX_HELD]; int arpPlayingCount;
  double arpCounter; long arpStepCount; long arpPatIdx; int arpGateCounter;
  int arpLed; int arpWasOn; int latchWas;

  // mod fx
  float mfxBuf[2][MFX_BUF]; int mfxPos;
  float mfxPh, apState[2][6], phFb[2], flFb[2];
  // delay
  float dlyBuf[2][DLY_BUF]; int dlyPos; float dlyCur; float dlyLp[2];
  // eq
  Biquad eq[7]; int eqDirty;
  float masterSm;

  // ---------------- setup
  void init(float sampleRate) {
    initTables();
    sr = sampleRate;
#define VN_DEF(e, id, name, mn, mx, df, kind) p[P_##e] = (float)(df);
    VN_PARAM_LIST(VN_DEF)
#undef VN_DEF
    rng.s = 0x9E3779B9u;
    reset();
  }
  void reset() {
    for (int i = 0; i < MAX_VOICES; i++) { Voice z; VN_MEMSET(&z, 0, sizeof(Voice)); v[i] = z; }
    VN_MEMSET(mfxBuf, 0, sizeof(mfxBuf));
    VN_MEMSET(dlyBuf, 0, sizeof(dlyBuf));
    VN_MEMSET(apState, 0, sizeof(apState));
    for (int i = 0; i < 7; i++) { VN_MEMSET(&eq[i], 0, sizeof(Biquad)); eq[i].b0 = 1.f; }
    phFb[0] = phFb[1] = flFb[0] = flFb[1] = dlyLp[0] = dlyLp[1] = 0;
    mfxPos = dlyPos = 0; mfxPh = 0; dlyCur = -1.f;
    bend = 0; wheel = 0; sustain = 0; monoCount = 0; lastPitch = -1.f;
    glph[0] = glph[1] = 0; glval[0] = glval[1] = 0; glsh[0] = glsh[1] = 0;
    hostBpm = 120.f; hostPlaying = 0; hostPpq = 0; lastHostStep = -1;
    heldCount = physDown = arpPlayingCount = 0; arpCounter = 0; arpStepCount = 0; arpPatIdx = 0; arpGateCounter = 0;
    arpLed = -1; arpWasOn = 0; latchWas = 0;
    crCount = 0; ageCounter = 0; eqDirty = 1; masterSm = 0;
    for (int i = 0; i < NUM_DST; i++) gDest[i] = 0;
  }

  void setParam(int id, float val) {
    if (id < 0 || id >= NUM_PARAMS) return;
    float old = p[id];
    p[id] = val;
    if (id == P_ARP_ON && (old > 0.5f) != (val > 0.5f)) {  // arp switched: clean up hanging notes
      for (int i = 0; i < MAX_VOICES; i++) if (v[i].gate) releaseVoice(v[i]);
      heldCount = physDown = arpPlayingCount = 0; monoCount = 0; arpLed = -1; arpGateCounter = 0;
    }
    if (id == P_ARP_LATCH && old > 0.5f && val < 0.5f) {  // latch released: drop keys no longer held
      int w = 0; for (int i = 0; i < heldCount; i++) if (held[i].down) held[w++] = held[i];
      heldCount = w;
    }
    if (id >= P_EQ1 && id <= P_EQ7) eqDirty = 1;
  }
  float bpm() const { return (hostPlaying && p[P_HOST_SYNC] > 0.5f) ? hostBpm : p[P_TEMPO]; }
  void setTransport(float bpmIn, int playing, double ppq) {
    if (bpmIn > 1.f) hostBpm = bpmIn;
    if (playing && !hostPlaying) lastHostStep = -1;
    hostPlaying = playing; hostPpq = ppq;
  }

  // ---------------- MIDI entry points
  void noteOn(int note, float vel) {
    if (vel <= 0.f) { noteOff(note); return; }
    if (p[P_ARP_ON] > 0.5f) { arpNoteOn(note, vel); return; }
    voiceOn(note, vel);
  }
  void noteOff(int note) {
    if (p[P_ARP_ON] > 0.5f) { arpNoteOff(note); return; }
    if (sustain && p[P_VOICE_MODE] < 0.5f) {
      for (int i = 0; i < MAX_VOICES; i++) if (v[i].active && v[i].note == note && v[i].gate) { v[i].sustained = 1; }
      return;
    }
    voiceOff(note);
  }
  void pitchBend(float b) { bend = vclamp(b, -1.f, 1.f); }
  void modWheel(float w) { wheel = vclamp(w, 0.f, 1.f); }
  void sustainPedal(int on) {
    sustain = on;
    if (!on) for (int i = 0; i < MAX_VOICES; i++) if (v[i].sustained) { v[i].sustained = 0; releaseVoice(v[i]); }
  }
  void allNotesOff() {
    for (int i = 0; i < MAX_VOICES; i++) { v[i].gate = 0; v[i].sustained = 0; v[i].aeg.off(); v[i].feg.off(); }
    heldCount = physDown = arpPlayingCount = 0; monoCount = 0;
  }
  int activeVoices() const { int n = 0; for (int i = 0; i < MAX_VOICES; i++) n += v[i].active ? 1 : 0; return n; }

  // ---------------- voice management
  void startVoice(Voice& vo, int note, float vel, int retrig) {
    vo.note = note; vo.vel = vel; vo.gate = 1; vo.sustained = 0; vo.age = ++ageCounter;
    vo.target = (float)note;
    if (!vo.active || p[P_GLIDE] <= 0.001f) vo.pitch = (p[P_GLIDE] > 0.001f && lastPitch >= 0.f) ? lastPitch : (float)note;
    if (!vo.active) {
      vo.ph[0] = 0; vo.ph[1] = rng.uni(); vo.ph[2] = rng.uni();
      for (int o = 0; o < 3; o++) vo.ph2[o] = rng.uni();
      vo.f1.ic1 = vo.f1.ic2 = vo.f2.ic1 = vo.f2.ic2 = 0;
    }
    vo.active = 1;
    if (retrig) {
      vo.aeg.on(); vo.feg.on();
      for (int l = 0; l < 2; l++) if (p[P_LFO1_KEY + 5 * l] > 0.5f) { vo.lph[l] = 0; vo.lsh[l] = rng.bi(); }
    }
    lastPitch = (float)note;
  }
  void releaseVoice(Voice& vo) { vo.gate = 0; vo.aeg.off(); vo.feg.off(); }

  void voiceOn(int note, float vel) {
    int mode = (int)(p[P_VOICE_MODE] + 0.5f);
    if (mode == 0) {
      int best = -1;
      for (int i = 0; i < MAX_VOICES; i++) if (v[i].active && v[i].note == note) { best = i; break; }  // re-strike same key
      if (best < 0) for (int i = 0; i < MAX_VOICES; i++) if (!v[i].active) { best = i; break; }
      if (best < 0) { unsigned oldest = 0xFFFFFFFFu;
        for (int i = 0; i < MAX_VOICES; i++) if (!v[i].gate && v[i].age < oldest) { oldest = v[i].age; best = i; } }
      if (best < 0) { unsigned oldest = 0xFFFFFFFFu;
        for (int i = 0; i < MAX_VOICES; i++) if (v[i].age < oldest) { oldest = v[i].age; best = i; } }
      startVoice(v[best], note, vel, 1);
    } else {
      for (int i = 0; i < monoCount; i++) if (monoStack[i] == note) { for (int j = i; j < monoCount - 1; j++) monoStack[j] = monoStack[j + 1]; monoCount--; break; }
      if (monoCount < MAX_HELD) monoStack[monoCount++] = note;
      Voice& vo = v[0];
      int legato = (mode == 2) && vo.gate;
      startVoice(vo, note, legato ? vo.vel : vel, !legato);
    }
  }
  void voiceOff(int note) {
    int mode = (int)(p[P_VOICE_MODE] + 0.5f);
    if (mode == 0) {
      for (int i = 0; i < MAX_VOICES; i++) if (v[i].active && v[i].gate && v[i].note == note) releaseVoice(v[i]);
    } else {
      for (int i = 0; i < monoCount; i++) if (monoStack[i] == note) { for (int j = i; j < monoCount - 1; j++) monoStack[j] = monoStack[j + 1]; monoCount--; break; }
      Voice& vo = v[0];
      if (vo.note != note) return;
      if (monoCount > 0) { int n = monoStack[monoCount - 1]; vo.note = n; vo.target = (float)n; if (p[P_GLIDE] <= 0.001f) vo.pitch = (float)n; lastPitch = (float)n; }
      else releaseVoice(vo);
    }
  }

  // ---------------- arpeggiator
  void arpNoteOn(int note, float vel) {
    if (p[P_ARP_LATCH] > 0.5f && physDown == 0) heldCount = 0;
    physDown++;
    for (int i = 0; i < heldCount; i++) if (held[i].note == note) { held[i].down = 1; held[i].vel = vel; return; }
    if (heldCount == 0 && !(hostPlaying && p[P_HOST_SYNC] > 0.5f)) { arpCounter = 0; arpStepCount = 0; arpPatIdx = 0; }
    if (heldCount < MAX_HELD) { held[heldCount].note = note; held[heldCount].vel = vel; held[heldCount].down = 1; heldCount++; }
  }
  void arpNoteOff(int note) {
    if (physDown > 0) physDown--;
    for (int i = 0; i < heldCount; i++) if (held[i].note == note) {
      held[i].down = 0;
      if (p[P_ARP_LATCH] < 0.5f) { for (int j = i; j < heldCount - 1; j++) held[j] = held[j + 1]; heldCount--; }
      break;
    }
  }
  void arpRelease() {
    for (int i = 0; i < arpPlayingCount; i++) voiceOff(arpPlaying[i]);
    arpPlayingCount = 0;
  }
  void arpDoStep(long stepIdx, float stepSamples) {
    arpRelease();
    int len = (int)(p[P_ARP_LEN] + 0.5f); if (len < 1) len = 1; if (len > 16) len = 16;
    int s = (int)(stepIdx % len);
    arpLed = s;
    if (heldCount == 0) return;
    int on = p[P_ARP_S1 + s] > 0.5f;
    long pi = arpPatIdx++;
    if (!on) return;
    // sort held notes ascending
    int srt[MAX_HELD]; float vel[MAX_HELD]; int n = heldCount;
    for (int i = 0; i < n; i++) { srt[i] = held[i].note; vel[i] = held[i].vel; }
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && srt[j] < srt[j - 1]; j--) {
      int t = srt[j]; srt[j] = srt[j - 1]; srt[j - 1] = t; float tv = vel[j]; vel[j] = vel[j - 1]; vel[j - 1] = tv; }
    int R = (int)(p[P_ARP_RANGE] + 0.5f); if (R < 1) R = 1;
    int L = n * R;
    int type = (int)(p[P_ARP_TYPE] + 0.5f);
    if (type == 5) {  // trigger: whole chord
      int oct = (int)(pi % R);
      for (int i = 0; i < n && arpPlayingCount < MAX_HELD; i++) { int nn = srt[i] + 12 * oct; if (nn > 127) continue; voiceOn(nn, vel[i]); arpPlaying[arpPlayingCount++] = nn; }
    } else {
      int idx = 0;
      if (type == 0) idx = (int)(pi % L);
      else if (type == 1) idx = L - 1 - (int)(pi % L);
      else if (type == 2) { if (L < 2) idx = 0; else { int P = 2 * L - 2; int j = (int)(pi % P); idx = j < L ? j : P - j; } }
      else if (type == 3) { int P = 2 * L; int j = (int)(pi % P); idx = j < L ? j : 2 * L - 1 - j; }
      else idx = (int)(rng.next() % (unsigned)L);
      int nn = srt[idx % n] + 12 * (idx / n);
      if (nn <= 127) { voiceOn(nn, vel[idx % n]); arpPlaying[arpPlayingCount++] = nn; }
    }
    float gate = p[P_ARP_GATE];
    arpGateCounter = gate >= 0.99f ? 0 : (int)vmax(1.f, gate * stepSamples);
  }
  inline void arpTick() {
    if (p[P_ARP_ON] < 0.5f) return;
    float beatsPerStep = kArpBeats[(int)vclamp(p[P_ARP_RES] + 0.5f, 0.f, 5.f)];
    float b = bpm();
    float stepSamples = beatsPerStep * 60.f / b * sr;
    if (arpGateCounter > 0 && --arpGateCounter == 0) arpRelease();
    if (hostPlaying && p[P_HOST_SYNC] > 0.5f) {
      long idx = (long)(hostPpq / beatsPerStep);
      if (idx != lastHostStep) { lastHostStep = idx; arpStepCount = idx; arpDoStep(idx, stepSamples); }
      hostPpq += (double)b / 60.0 / sr;
    } else {
      if (heldCount == 0) { if (arpPlayingCount && arpGateCounter == 0) arpRelease(); arpCounter = 0; return; }
      if (arpCounter <= 0) { arpDoStep(arpStepCount++, stepSamples); arpCounter += stepSamples; }
      arpCounter -= 1.0;
    }
    if (heldCount == 0 && arpPlayingCount && arpGateCounter == 0 && p[P_ARP_GATE] >= 0.99f) arpRelease();
  }

  // ---------------- helpers
  // 0..1 -> tmin .. 10 s, exponential (0.5 = ~100 ms)
  inline float envTime(float x, float tmin) { float k = x; return tmin * vexp2(k * (tmin < 0.0009f ? 14.29f : 13.29f)); }
  inline float relCoef(float t) { return vexp2(-6.9f * 1.442695f / (t * sr)); }
  inline float lfoShape(int w, float ph, float sh) {
    switch (w) {
      case 0: return 4.f * vabs(ph - 0.5f) - 1.f;
      case 1: return 2.f * ph - 1.f;
      case 2: return ph < 0.5f ? 1.f : -1.f;
      case 3: return sh;
      default: return vsin(TWO_PI * ph);
    }
  }
  inline float lfoFreq(int l, float rateMod) {
    if (p[P_LFO1_TSYNC + 5 * l] > 0.5f) return bpm() / 60.f / kDivBeats[(int)vclamp(p[P_LFO1_DIV + 5 * l] + 0.5f, 0.f, 8.f)] * vexp2(rateMod);
    return 0.02f * vexp2(p[P_LFO1_RATE + 5 * l] * 10.55f + rateMod);  // 0.02 .. 30 Hz
  }
  void updateEq() {
    static const float fc[7] = {63.f, 160.f, 400.f, 1000.f, 2500.f, 6300.f, 16000.f};
    for (int i = 0; i < 7; i++) {
      float g = p[P_EQ1 + i];
      Biquad& q = eq[i];
      float f = vmin(fc[i], sr * 0.45f);
      float A = vexp2(g / 40.f * 3.321928f);
      float w = TWO_PI * f / sr, cw = vcos(w), sw = vsin(w);
      float alpha = sw / (2.f * 1.1f);
      float a0 = 1.f + alpha / A;
      q.b0 = (1.f + alpha * A) / a0; q.b1 = -2.f * cw / a0; q.b2 = (1.f - alpha * A) / a0;
      q.a1 = -2.f * cw / a0; q.a2 = (1.f - alpha / A) / a0;
    }
    eqDirty = 0;
  }

  // ---------------- control rate update
  float aInc, aDC, aS, aRC, fInc, fDC, fS, fRC, glideCoef;
  void control() {
    float crT = (float)CR / sr;
    // envelope coefficients (shared)
    aInc = 1.f / (envTime(p[P_AEG_A], 0.0005f) * sr);
    aDC = relCoef(envTime(p[P_AEG_D], 0.001f)); aS = p[P_AEG_S]; aRC = relCoef(envTime(p[P_AEG_R], 0.001f));
    fInc = 1.f / (envTime(p[P_FEG_A], 0.0005f) * sr);
    fDC = relCoef(envTime(p[P_FEG_D], 0.001f)); fS = p[P_FEG_S]; fRC = relCoef(envTime(p[P_FEG_R], 0.001f));
    float gt = p[P_GLIDE] * p[P_GLIDE] * 2.f;
    glideCoef = gt > 0.0005f ? 1.f - vexp2(-1.442695f * 4.f * crT / gt) : 1.f;

    // global LFOs + global destinations (sources: LFOs, mod wheel)
    for (int l = 0; l < 2; l++) {
      float ph = glph[l] + lfoFreq(l, gDest[D_LFO1RATE + l] * 4.f) * crT;
      if (ph >= 1.f) { ph -= (float)vfloori(ph); glsh[l] = rng.bi(); }
      glph[l] = ph;
      glval[l] = lfoShape((int)(p[P_LFO1_WAVE + 5 * l] + 0.5f), ph, glsh[l]);
    }
    for (int d = 0; d < NUM_DST; d++) gDest[d] = 0;
    for (int s = 0; s < NUM_PATCH; s++) {
      int src = (int)(p[P_P1_SRC + 3 * s] + 0.5f), dst = (int)(p[P_P1_DST + 3 * s] + 0.5f);
      float amt = p[P_P1_AMT + 3 * s];
      float sv = src == 1 ? glval[0] : src == 2 ? glval[1] : src == 6 ? wheel : 0.f;
      if (dst) gDest[dst] += sv * amt;
    }

    float bendSemi = bend * p[P_BEND_RANGE];
    int ftype = (int)(p[P_FLT_TYPE] + 0.5f);
    for (int i = 0; i < MAX_VOICES; i++) {
      Voice& vo = v[i];
      if (!vo.active) continue;
      // per-voice LFOs
      for (int l = 0; l < 2; l++) {
        if (p[P_LFO1_KEY + 5 * l] > 0.5f) {
          float ph = vo.lph[l] + lfoFreq(l, 0.f) * crT;
          if (ph >= 1.f) { ph -= (float)vfloori(ph); vo.lsh[l] = rng.bi(); }
          vo.lph[l] = ph;
          vo.lval[l] = lfoShape((int)(p[P_LFO1_WAVE + 5 * l] + 0.5f), ph, vo.lsh[l]);
        } else vo.lval[l] = glval[l];
      }
      float src[NUM_SRC] = {0.f, vo.lval[0], vo.lval[1], vo.feg.v, vo.aeg.v, vo.vel, wheel, ((float)vo.note - 60.f) / 60.f};
      float dst[NUM_DST];
      for (int d = 0; d < NUM_DST; d++) dst[d] = 0;
      for (int s = 0; s < NUM_PATCH; s++) {
        int si = (int)(p[P_P1_SRC + 3 * s] + 0.5f), di = (int)(p[P_P1_DST + 3 * s] + 0.5f);
        if (!si || !di) continue;
        float amt = p[P_P1_AMT + 3 * s];
        if (di >= D_PITCH && di <= D_O3P) amt = amt * vabs(amt) * 24.f;  // semitones, fine near zero
        dst[di] += src[si] * amt;
      }
      // glide
      vo.pitch += (vo.target - vo.pitch) * glideCoef;
      // oscillators
      static const int base[3] = {P_OSC1_WAVE, P_OSC2_WAVE, P_OSC3_WAVE};
      for (int o = 0; o < 3; o++) {
        int b = base[o];
        float semis = vo.pitch + bendSemi + dst[D_PITCH] + dst[D_O1P + o] + 12.f * p[b + 1] + p[b + 2] + p[b + 3] * 0.01f;
        float f = mtof(semis);
        vo.dt[o] = vclamp(f / sr, 0.f, 0.45f);
        vo.shape[o] = vclamp(p[b + 4] + dst[D_O1S + o], 0.f, 1.f);
        vo.dt2[o] = vo.dt[o] * vexp2(vo.shape[o] * 18.f / 1200.f);
        vo.lvl[o] = p[b + 5];
      }
      vo.lvl[1] = vclamp(vo.lvl[1] + dst[D_O2LVL], 0.f, 1.f);
      // filter
      float oct = p[P_FLT_CUTOFF] * 9.966f + p[P_FLT_ENV] * vo.feg.v * 7.f
                + p[P_FLT_KEY] * ((float)vo.note - 60.f) / 12.f + dst[D_CUTOFF] * 5.f;
      float fc = vclamp(20.f * vexp2(oct), 20.f, sr * 0.47f);
      float g = vtan(PI * fc / sr);
      float res = vclamp(p[P_FLT_RESO] + dst[D_RESO], 0.f, 1.f);
      vo.k = 2.f - 1.97f * res;
      vo.a1 = 1.f / (1.f + g * (g + vo.k)); vo.a2 = g * vo.a1; vo.a3 = g * vo.a2;
      if (ftype == 0) { vo.k2 = 2.f - 1.2f * res; vo.b1 = 1.f / (1.f + g * (g + vo.k2)); vo.b2 = g * vo.b1; vo.b3 = g * vo.b2; }
      // amp / pan
      float velScale = 1.f - p[P_AMP_VEL] + p[P_AMP_VEL] * vo.vel;
      vo.gain = p[P_AMP_LEVEL] * velScale * vclamp(1.f + dst[D_AMP], 0.f, 2.f);
      float pan = vclamp(p[P_AMP_PAN] + dst[D_PAN], -1.f, 1.f);
      vo.gL = vsqrt(0.5f * (1.f - pan)) * 1.4142f; vo.gR = vsqrt(0.5f * (1.f + pan)) * 1.4142f;
      (void)ftype;
    }
    if (eqDirty) updateEq();
  }

  // ---------------- oscillator sample
  inline float oscSample(Voice& vo, int o, int wave, float t) {
    float dt = vo.dt[o], sh = vo.shape[o];
    switch (wave) {
      case 0: {  // saw (+ detuned twin as "shape")
        float s = 2.f * t - 1.f - polyblep(t, dt);
        if (sh > 0.001f) { float t2 = vo.ph2[o]; float s2 = 2.f * t2 - 1.f - polyblep(t2, vo.dt2[o]); s = (s + s2 * sh) / (1.f + 0.5f * sh); }
        return s; }
      case 1: {  // square / pulse width
        float pw = 0.5f - sh * 0.45f;
        float s = (t < pw ? 1.f : -1.f) + polyblep(t, dt);
        float t2 = t + 1.f - pw; if (t2 >= 1.f) t2 -= 1.f;
        return s - polyblep(t2, dt); }
      case 2: { float s = 4.f * vabs(t - 0.5f) - 1.f; return sh > 0.001f ? wtFold(s * (1.f + sh * 4.f)) : s; }
      case 3: { float s = vsin(TWO_PI * t); return sh > 0.001f ? wtFold(s * (1.f + sh * 4.f)) : s; }
      default: {
        int set = wave - 4; if (set > WT_SETS - 1) set = WT_SETS - 1;
        float h = 0.5f / vmax(dt, 1e-6f);
        int L = 0, lim = 256; while (lim > h && L < WT_LEVELS - 1) { lim >>= 1; L++; }
        float fp = sh * 7.f; int f0 = (int)fp; if (f0 > 6) f0 = 6; float ff = fp - (float)f0;
        float x = t * WT_SIZE; int i0 = (int)x; float fr = x - (float)i0; i0 &= WT_SIZE - 1; int i1 = (i0 + 1) & (WT_SIZE - 1);
        const float* A = g_wt[set][f0][L]; const float* B = g_wt[set][f0 + 1][L];
        float va = A[i0] + (A[i1] - A[i0]) * fr, vb = B[i0] + (B[i1] - B[i0]) * fr;
        return va + (vb - va) * ff; }
    }
  }

  // ---------------- audio
  void process(float* outL, float* outR, int n) {
    int w[3] = {(int)(p[P_OSC1_WAVE] + 0.5f), (int)(p[P_OSC2_WAVE] + 0.5f), (int)(p[P_OSC3_WAVE] + 0.5f)};
    int mod2 = (int)(p[P_OSC2_MOD] + 0.5f), mod3 = (int)(p[P_OSC3_MOD] + 0.5f);
    int ftype = (int)(p[P_FLT_TYPE] + 0.5f);
    float noiseL = p[P_NOISE];
    float drive = 1.f + p[P_FLT_DRIVE] * 6.f, driveComp = 1.f / (1.f + p[P_FLT_DRIVE] * 1.5f);
    int useDrive = p[P_FLT_DRIVE] > 0.001f;

    for (int i = 0; i < n; i++) {
      arpTick();
      if (crCount == 0) control();
      crCount = (crCount + 1) & (CR - 1);
      float L = 0.f, R = 0.f;
      for (int vi = 0; vi < MAX_VOICES; vi++) {
        Voice& vo = v[vi];
        if (!vo.active) continue;
        float ae = vo.aeg.tick(aInc, aDC, aS, aRC);
        vo.feg.tick(fInc, fDC, fS, fRC);
        if (vo.aeg.stage == 0) { vo.active = 0; continue; }
        // oscillator 1 (master)
        float t0 = vo.ph[0];
        float o1 = oscSample(vo, 0, w[0], t0);
        float nt0 = t0 + vo.dt[0]; int wrapped = 0;
        if (nt0 >= 1.f) { nt0 -= 1.f; wrapped = 1; }
        vo.ph[0] = nt0;
        float o2 = 0.f, o3 = 0.f;
        if (vo.lvl[1] > 0.0005f || mod2) {
          if (mod2 == 2 && wrapped) vo.ph[1] = nt0 * vo.dt[1] / vmax(vo.dt[0], 1e-9f);
          o2 = oscSample(vo, 1, w[1], vo.ph[1]);
          if (mod2 == 1) o2 *= o1;
        }
        if (vo.lvl[2] > 0.0005f) {
          if (mod3 == 2 && wrapped) vo.ph[2] = nt0 * vo.dt[2] / vmax(vo.dt[0], 1e-9f);
          o3 = oscSample(vo, 2, w[2], vo.ph[2]);
          if (mod3 == 1) o3 *= o1;
        }
        for (int o = 1; o < 3; o++) { float t = vo.ph[o] + vo.dt[o]; if (t >= 1.f) t -= 1.f; vo.ph[o] = t; }
        for (int o = 0; o < 3; o++) { float t = vo.ph2[o] + vo.dt2[o]; if (t >= 1.f) t -= 1.f; vo.ph2[o] = t; }
        float x = (o1 * vo.lvl[0] + o2 * vo.lvl[1] + o3 * vo.lvl[2] + rng.bi() * noiseL) * 0.33f;
        if (useDrive) x = vtanh(x * drive) * driveComp;
        float lp, bp, y;
        vo.f1.tick(x, vo.a1, vo.a2, vo.a3, lp, bp);
        switch (ftype) {
          case 0: { float lp2, bp2; vo.f2.tick(lp, vo.b1, vo.b2, vo.b3, lp2, bp2); y = lp2; break; }
          case 1: y = lp; break;
          case 2: y = bp * vo.k; break;
          default: y = x - vo.k * bp - lp; break;
        }
        y *= ae * vo.gain * 1.4f;
        L += y * vo.gL; R += y * vo.gR;
      }
      fx(L, R);
      outL[i] = L; outR[i] = R;
    }
  }

  // ---------------- effects chain: mod fx -> delay -> graphic eq -> master
  inline float mfxRead(int c, float dSamples) {
    float rp = (float)mfxPos - dSamples;
    while (rp < 0.f) rp += MFX_BUF;
    int i0 = (int)rp; float fr = rp - (float)i0; int i1 = (i0 + 1) & (MFX_BUF - 1); i0 &= MFX_BUF - 1;
    return mfxBuf[c][i0] + (mfxBuf[c][i1] - mfxBuf[c][i0]) * fr;
  }
  inline void fx(float& L, float& R) {
    // ---- mod fx
    if (p[P_MFX_ON] > 0.5f) {
      int type = (int)(p[P_MFX_TYPE] + 0.5f);
      float rate = 0.05f * vexp2(p[P_MFX_RATE] * 7.64f);  // 0.05 .. 10 Hz
      float depth = vclamp(p[P_MFX_DEPTH] + gDest[D_FXDEPTH], 0.f, 1.f);
      float mix = p[P_MFX_MIX];
      mfxPh += rate / sr; if (mfxPh >= 1.f) mfxPh -= 1.f;
      float ms = sr * 0.001f;
      float wl = 0, wr = 0;
      if (type == 0) {  // chorus
        float dl = (7.f + 5.f * depth * (0.5f + 0.5f * vsin(TWO_PI * mfxPh))) * ms;
        float dr = (7.f + 5.f * depth * (0.5f + 0.5f * vsin(TWO_PI * (mfxPh + 0.25f)))) * ms;
        mfxBuf[0][mfxPos] = L; mfxBuf[1][mfxPos] = R;
        wl = mfxRead(0, dl); wr = mfxRead(1, dr);
      } else if (type == 1) {  // ensemble: 3 taps per side, 120 deg apart
        mfxBuf[0][mfxPos] = L; mfxBuf[1][mfxPos] = R;
        for (int k = 0; k < 3; k++) {
          float ph = mfxPh + k / 3.f;
          float vib = 0.15f * vsin(TWO_PI * vfrac(ph * 6.3f));
          wl += mfxRead(0, (12.f + (3.5f * depth) * vsin(TWO_PI * ph) + vib) * ms);
          wr += mfxRead(1, (12.f + (3.5f * depth) * vsin(TWO_PI * (ph + 1.f / 6.f)) + vib) * ms);
        }
        wl *= 0.45f; wr *= 0.45f;
      } else if (type == 2) {  // flanger
        float fb = p[P_MFX_FB] * 0.92f;
        float dl = (0.3f + 4.f * depth * (0.5f + 0.5f * vsin(TWO_PI * mfxPh))) * ms;
        float dr = (0.3f + 4.f * depth * (0.5f + 0.5f * vsin(TWO_PI * (mfxPh + 0.25f)))) * ms;
        mfxBuf[0][mfxPos] = L + flFb[0] * fb; mfxBuf[1][mfxPos] = R + flFb[1] * fb;
        wl = mfxRead(0, dl); wr = mfxRead(1, dr);
        flFb[0] = vtanh(wl) + 1e-18f; flFb[1] = vtanh(wr) + 1e-18f;
      } else {  // phaser: 6 all-pass stages
        float fb = p[P_MFX_FB] * 0.85f;
        for (int c = 0; c < 2; c++) {
          float lfo = 0.5f + 0.5f * vsin(TWO_PI * (mfxPh + c * 0.25f));
          float f = 180.f * vexp2(lfo * (1.f + depth * 4.5f));
          float tg = vtan(PI * vmin(f, sr * 0.45f) / sr);
          float a = (tg - 1.f) / (tg + 1.f);
          float x = (c ? R : L) + phFb[c] * fb;
          for (int s = 0; s < 6; s++) { float y = a * x + apState[c][s]; apState[c][s] = x - a * y; x = y; }
          phFb[c] = vtanh(x) + 1e-18f;
          if (c) wr = x; else wl = x;
        }
      }
      mfxPos = (mfxPos + 1) & (MFX_BUF - 1);
      if (type == 3) { L = L * (1.f - 0.5f * mix) + wl * 0.5f * mix; R = R * (1.f - 0.5f * mix) + wr * 0.5f * mix; }
      else { L = L * (1.f - mix) + wl * mix * 1.2f; R = R * (1.f - mix) + wr * mix * 1.2f; }
    }
    // ---- delay
    if (p[P_DLY_ON] > 0.5f) {
      float t;
      if (p[P_DLY_SYNC] > 0.5f) t = 60.f / bpm() * kDivBeats[(int)vclamp(p[P_DLY_DIV] + 0.5f, 0.f, 8.f)];
      else t = 0.01f * vexp2(p[P_DLY_TIME] * 7.229f);  // 10 ms .. 1.5 s
      t *= vclamp(1.f + gDest[D_DLYTIME] * 0.5f, 0.1f, 2.f);
      float target = vclamp(t * sr, 4.f, (float)(DLY_BUF - 4));
      if (dlyCur < 0.f) dlyCur = target;
      dlyCur += (target - dlyCur) * (2.5f / sr * 10.f);
      float rp = (float)dlyPos - dlyCur; while (rp < 0.f) rp += DLY_BUF;
      int i0 = (int)rp; float fr = rp - (float)i0; int i1 = (i0 + 1) & (DLY_BUF - 1); i0 &= DLY_BUF - 1;
      float dl = dlyBuf[0][i0] + (dlyBuf[0][i1] - dlyBuf[0][i0]) * fr;
      float dr = dlyBuf[1][i0] + (dlyBuf[1][i1] - dlyBuf[1][i0]) * fr;
      float fb = p[P_DLY_FB] * 0.95f;
      dlyLp[0] += (dl - dlyLp[0]) * 0.45f; dlyLp[1] += (dr - dlyLp[1]) * 0.45f;
      if (p[P_DLY_TYPE] > 0.5f) {  // ping-pong
        dlyBuf[0][dlyPos] = (L + R) * 0.5f + dlyLp[1] * fb + 1e-18f;
        dlyBuf[1][dlyPos] = dlyLp[0] * fb + 1e-18f;
      } else {
        dlyBuf[0][dlyPos] = L + dlyLp[0] * fb + 1e-18f;
        dlyBuf[1][dlyPos] = R + dlyLp[1] * fb + 1e-18f;
      }
      dlyPos = (dlyPos + 1) & (DLY_BUF - 1);
      float mix = p[P_DLY_MIX];
      L += dl * mix; R += dr * mix;
    }
    // ---- graphic eq
    if (p[P_EQ_ON] > 0.5f) {
      for (int b = 0; b < 7; b++) {
        if (p[P_EQ1 + b] == 0.f) continue;
        L = eq[b].tick(L, 0); R = eq[b].tick(R, 1);
      }
    }
    // ---- master
    float m = p[P_MASTER]; m = m * m * 1.6f;
    masterSm += (m - masterSm) * 0.002f;
    L = vtanh(L * masterSm); R = vtanh(R * masterSm);
  }
};

}  // namespace vn
