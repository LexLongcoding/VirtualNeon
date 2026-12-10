// Offline engine test: renders a short demo to WAV and checks for NaN / clipping.
#include "../engine/vn_engine.h"
#include <cstdio>
#include <cmath>
#include <chrono>
#include <vector>

static vn::Engine E;

int main(int argc, char** argv) {
  const float sr = 48000.f;
  auto t0 = std::chrono::steady_clock::now();
  E.init(sr);
  auto t1 = std::chrono::steady_clock::now();
  printf("init (tables) %.1f ms\n", std::chrono::duration<double, std::milli>(t1 - t0).count());

  std::vector<float> L, R;
  float bl[256], br[256];
  auto run = [&](float secs) {
    int n = (int)(secs * sr);
    while (n > 0) { int k = n < 256 ? n : 256; E.process(bl, br, k); for (int i = 0; i < k; i++) { L.push_back(bl[i]); R.push_back(br[i]); } n -= k; }
  };
  // 1) poly chord, default patch
  E.noteOn(60, 0.8f); E.noteOn(64, 0.8f); E.noteOn(67, 0.8f); run(1.0f);
  E.noteOff(60); E.noteOff(64); E.noteOff(67); run(0.5f);
  // 2) wavetable sweep with LFO on shape, phaser
  E.setParam(vn::P_OSC1_WAVE, 9); E.setParam(vn::P_P1_DST, vn::D_O1S); E.setParam(vn::P_P1_AMT, 0.8f);
  E.setParam(vn::P_MFX_TYPE, 3); E.noteOn(48, 1.f); run(1.5f); E.noteOff(48); run(0.4f);
  // 3) arp, 16ths, steps 3 and 7 off, flanger, 24 dB resonant
  E.setParam(vn::P_OSC1_WAVE, 0); E.setParam(vn::P_P1_AMT, 0); E.setParam(vn::P_MFX_TYPE, 2);
  E.setParam(vn::P_FLT_RESO, 0.8f); E.setParam(vn::P_ARP_ON, 1); E.setParam(vn::P_ARP_TYPE, 2); E.setParam(vn::P_ARP_RANGE, 2);
  E.setParam(vn::P_ARP_S3, 0); E.setParam(vn::P_ARP_S7, 0);
  run(0.01f);
  E.noteOn(57, 0.9f); E.noteOn(60, 0.9f); E.noteOn(64, 0.9f); run(2.5f);
  E.noteOff(57); E.noteOff(60); E.noteOff(64); run(1.0f);
  // 4) stress: all waves, sync/ring, every filter type, max reso, drive, EQ extremes
  E.setParam(vn::P_ARP_ON, 0); run(0.01f);
  for (int w = 0; w < 20; w++) {
    E.setParam(vn::P_OSC1_WAVE, w); E.setParam(vn::P_OSC2_WAVE, (w + 5) % 20); E.setParam(vn::P_OSC2_MOD, w % 3);
    E.setParam(vn::P_OSC3_LEVEL, 0.5f); E.setParam(vn::P_OSC3_MOD, (w + 1) % 3); E.setParam(vn::P_FLT_TYPE, w % 4);
    E.setParam(vn::P_FLT_RESO, 1.f); E.setParam(vn::P_FLT_DRIVE, 1.f); E.setParam(vn::P_EQ1 + (w % 7), 12.f);
    E.setParam(vn::P_OSC1_SHAPE, (w % 5) / 4.f);
    E.noteOn(24 + w * 4, 1.f); run(0.08f); E.noteOff(24 + w * 4);
  }
  run(1.0f);

  int nan = 0; float peak = 0; double rms = 0;
  for (size_t i = 0; i < L.size(); i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) nan++; peak = std::fmax(peak, std::fabs(L[i])); rms += L[i] * L[i]; }
  printf("samples %zu  nan %d  peak %.3f  rms %.4f\n", L.size(), nan, peak, std::sqrt(rms / L.size()));

  // timing: 8 voices worst case
  E.reset(); E.setParam(vn::P_ARP_ON, 0); E.setParam(vn::P_OSC3_LEVEL, 0.5f); E.setParam(vn::P_OSC1_WAVE, 10);
  run(0.01f);
  for (int k = 0; k < 8; k++) E.noteOn(48 + k * 3, 1.f);
  auto t2 = std::chrono::steady_clock::now();
  for (int b = 0; b < 375; b++) E.process(bl, br, 128);  // 1 s
  auto t3 = std::chrono::steady_clock::now();
  printf("8-voice CPU: %.1f ms per second of audio\n", std::chrono::duration<double, std::milli>(t3 - t2).count());

  const char* path = argc > 1 ? argv[1] : "test.wav";
  FILE* f = fopen(path, "wb");
  int n = (int)L.size(); int bytes = n * 4; int srI = (int)sr;
  auto w32 = [&](int v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](short v) { fwrite(&v, 2, 1, f); };
  fwrite("RIFF", 1, 4, f); w32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(2); w32(srI); w32(srI * 4); w16(4); w16(16);
  fwrite("data", 1, 4, f); w32(bytes);
  for (int i = 0; i < n; i++) { short a = (short)(std::fmax(-1.f, std::fmin(1.f, L[i])) * 32767); short b = (short)(std::fmax(-1.f, std::fmin(1.f, R[i])) * 32767); w16(a); w16(b); }
  fclose(f);
  printf("wrote %s\n", path);
}
