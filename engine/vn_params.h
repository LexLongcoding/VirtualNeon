// Virtual Neon - parameter table (single source of truth)
// X(ENUM, "id", "Display Name", min, max, default, kind)   kind: 0=float 1=int/choice 2=bool
// tools/gen_params.py turns this into web/params.js for the UI.
#pragma once

#define VN_PARAM_LIST(X) \
  X(OSC1_WAVE,  "osc1_wave",  "Osc1 Wave",   0, 19, 0, 1) \
  X(OSC1_OCT,   "osc1_oct",   "Osc1 Octave", -2, 2, 0, 1) \
  X(OSC1_SEMI,  "osc1_semi",  "Osc1 Semi",  -12, 12, 0, 1) \
  X(OSC1_FINE,  "osc1_fine",  "Osc1 Fine",  -50, 50, 0, 0) \
  X(OSC1_SHAPE, "osc1_shape", "Osc1 Shape",  0, 1, 0, 0) \
  X(OSC1_LEVEL, "osc1_level", "Osc1 Level",  0, 1, 0.8, 0) \
  X(OSC2_WAVE,  "osc2_wave",  "Osc2 Wave",   0, 19, 0, 1) \
  X(OSC2_OCT,   "osc2_oct",   "Osc2 Octave", -2, 2, 0, 1) \
  X(OSC2_SEMI,  "osc2_semi",  "Osc2 Semi",  -12, 12, 0, 1) \
  X(OSC2_FINE,  "osc2_fine",  "Osc2 Fine",  -50, 50, 8, 0) \
  X(OSC2_SHAPE, "osc2_shape", "Osc2 Shape",  0, 1, 0, 0) \
  X(OSC2_LEVEL, "osc2_level", "Osc2 Level",  0, 1, 0.6, 0) \
  X(OSC2_MOD,   "osc2_mod",   "Osc2 Mod",    0, 2, 0, 1) \
  X(OSC3_WAVE,  "osc3_wave",  "Osc3 Wave",   0, 19, 1, 1) \
  X(OSC3_OCT,   "osc3_oct",   "Osc3 Octave", -2, 2, -1, 1) \
  X(OSC3_SEMI,  "osc3_semi",  "Osc3 Semi",  -12, 12, 0, 1) \
  X(OSC3_FINE,  "osc3_fine",  "Osc3 Fine",  -50, 50, 0, 0) \
  X(OSC3_SHAPE, "osc3_shape", "Osc3 Shape",  0, 1, 0, 0) \
  X(OSC3_LEVEL, "osc3_level", "Osc3 Level",  0, 1, 0, 0) \
  X(OSC3_MOD,   "osc3_mod",   "Osc3 Mod",    0, 2, 0, 1) \
  X(NOISE,      "noise",      "Noise Level", 0, 1, 0, 0) \
  X(GLIDE,      "glide",      "Glide",       0, 1, 0, 0) \
  X(VOICE_MODE, "voice_mode", "Voice Mode",  0, 2, 0, 1) \
  X(BEND_RANGE, "bend_range", "Bend Range",  0, 12, 2, 1) \
  X(FLT_TYPE,   "flt_type",   "Filter Type", 0, 3, 0, 1) \
  X(FLT_CUTOFF, "flt_cutoff", "Cutoff",      0, 1, 0.62, 0) \
  X(FLT_RESO,   "flt_reso",   "Resonance",   0, 1, 0.25, 0) \
  X(FLT_ENV,    "flt_env",    "Filter EG Int", -1, 1, 0.3, 0) \
  X(FLT_KEY,    "flt_key",    "Key Track",   0, 1, 0.5, 0) \
  X(FLT_DRIVE,  "flt_drive",  "Drive",       0, 1, 0, 0) \
  X(FEG_A,      "feg_a",      "Filter Attack",  0, 1, 0.05, 0) \
  X(FEG_D,      "feg_d",      "Filter Decay",   0, 1, 0.6, 0) \
  X(FEG_S,      "feg_s",      "Filter Sustain", 0, 1, 0.3, 0) \
  X(FEG_R,      "feg_r",      "Filter Release", 0, 1, 0.55, 0) \
  X(AEG_A,      "aeg_a",      "Amp Attack",  0, 1, 0.02, 0) \
  X(AEG_D,      "aeg_d",      "Amp Decay",   0, 1, 0.6, 0) \
  X(AEG_S,      "aeg_s",      "Amp Sustain", 0, 1, 0.8, 0) \
  X(AEG_R,      "aeg_r",      "Amp Release", 0, 1, 0.55, 0) \
  X(AMP_LEVEL,  "amp_level",  "Amp Level",   0, 1, 0.8, 0) \
  X(AMP_VEL,    "amp_vel",    "Velocity Sens", 0, 1, 0.5, 0) \
  X(AMP_PAN,    "amp_pan",    "Pan",        -1, 1, 0, 0) \
  X(LFO1_WAVE,  "lfo1_wave",  "LFO1 Wave",   0, 4, 0, 1) \
  X(LFO1_RATE,  "lfo1_rate",  "LFO1 Rate",   0, 1, 0.55, 0) \
  X(LFO1_KEY,   "lfo1_key",   "LFO1 Key Sync", 0, 1, 0, 2) \
  X(LFO1_TSYNC, "lfo1_tsync", "LFO1 Tempo Sync", 0, 1, 0, 2) \
  X(LFO1_DIV,   "lfo1_div",   "LFO1 Division", 0, 8, 3, 1) \
  X(LFO2_WAVE,  "lfo2_wave",  "LFO2 Wave",   0, 4, 4, 1) \
  X(LFO2_RATE,  "lfo2_rate",  "LFO2 Rate",   0, 1, 0.4, 0) \
  X(LFO2_KEY,   "lfo2_key",   "LFO2 Key Sync", 0, 1, 0, 2) \
  X(LFO2_TSYNC, "lfo2_tsync", "LFO2 Tempo Sync", 0, 1, 0, 2) \
  X(LFO2_DIV,   "lfo2_div",   "LFO2 Division", 0, 8, 2, 1) \
  X(P1_SRC, "p1_src", "Patch1 Source", 0, 7, 1, 1) \
  X(P1_DST, "p1_dst", "Patch1 Dest",   0, 16, 1, 1) \
  X(P1_AMT, "p1_amt", "Patch1 Amount", -1, 1, 0, 0) \
  X(P2_SRC, "p2_src", "Patch2 Source", 0, 7, 2, 1) \
  X(P2_DST, "p2_dst", "Patch2 Dest",   0, 16, 9, 1) \
  X(P2_AMT, "p2_amt", "Patch2 Amount", -1, 1, 0, 0) \
  X(P3_SRC, "p3_src", "Patch3 Source", 0, 7, 5, 1) \
  X(P3_DST, "p3_dst", "Patch3 Dest",   0, 16, 9, 1) \
  X(P3_AMT, "p3_amt", "Patch3 Amount", -1, 1, 0.15, 0) \
  X(P4_SRC, "p4_src", "Patch4 Source", 0, 7, 6, 1) \
  X(P4_DST, "p4_dst", "Patch4 Dest",   0, 16, 9, 1) \
  X(P4_AMT, "p4_amt", "Patch4 Amount", -1, 1, 0, 0) \
  X(P5_SRC, "p5_src", "Patch5 Source", 0, 7, 0, 1) \
  X(P5_DST, "p5_dst", "Patch5 Dest",   0, 16, 0, 1) \
  X(P5_AMT, "p5_amt", "Patch5 Amount", -1, 1, 0, 0) \
  X(P6_SRC, "p6_src", "Patch6 Source", 0, 7, 0, 1) \
  X(P6_DST, "p6_dst", "Patch6 Dest",   0, 16, 0, 1) \
  X(P6_AMT, "p6_amt", "Patch6 Amount", -1, 1, 0, 0) \
  X(MFX_ON,    "mfx_on",    "Mod FX On",     0, 1, 1, 2) \
  X(MFX_TYPE,  "mfx_type",  "Mod FX Type",   0, 3, 0, 1) \
  X(MFX_RATE,  "mfx_rate",  "Mod FX Speed",  0, 1, 0.3, 0) \
  X(MFX_DEPTH, "mfx_depth", "Mod FX Depth",  0, 1, 0.5, 0) \
  X(MFX_FB,    "mfx_fb",    "Mod FX Feedback", 0, 1, 0.4, 0) \
  X(MFX_MIX,   "mfx_mix",   "Mod FX Mix",    0, 1, 0.4, 0) \
  X(DLY_ON,    "dly_on",    "Delay On",      0, 1, 1, 2) \
  X(DLY_TYPE,  "dly_type",  "Delay Type",    0, 1, 1, 1) \
  X(DLY_TIME,  "dly_time",  "Delay Time",    0, 1, 0.55, 0) \
  X(DLY_SYNC,  "dly_sync",  "Delay Sync",    0, 1, 1, 2) \
  X(DLY_DIV,   "dly_div",   "Delay Division", 0, 8, 7, 1) \
  X(DLY_FB,    "dly_fb",    "Delay Feedback", 0, 1, 0.35, 0) \
  X(DLY_MIX,   "dly_mix",   "Delay Mix",     0, 1, 0.2, 0) \
  X(EQ_ON, "eq_on", "EQ On",   0, 1, 1, 2) \
  X(EQ1, "eq1", "EQ 63Hz",  -12, 12, 0, 0) \
  X(EQ2, "eq2", "EQ 160Hz", -12, 12, 0, 0) \
  X(EQ3, "eq3", "EQ 400Hz", -12, 12, 0, 0) \
  X(EQ4, "eq4", "EQ 1kHz",  -12, 12, 0, 0) \
  X(EQ5, "eq5", "EQ 2.5kHz",-12, 12, 0, 0) \
  X(EQ6, "eq6", "EQ 6.3kHz",-12, 12, 0, 0) \
  X(EQ7, "eq7", "EQ 16kHz", -12, 12, 0, 0) \
  X(MASTER,    "master",    "Master Volume", 0, 1, 0.7, 0) \
  X(ARP_ON,    "arp_on",    "Arp On",       0, 1, 0, 2) \
  X(ARP_TYPE,  "arp_type",  "Arp Type",     0, 5, 0, 1) \
  X(ARP_RANGE, "arp_range", "Arp Range",    1, 4, 1, 1) \
  X(ARP_GATE,  "arp_gate",  "Arp Gate",     0, 1, 0.5, 0) \
  X(ARP_RES,   "arp_res",   "Arp Resolution", 0, 5, 1, 1) \
  X(ARP_LATCH, "arp_latch", "Arp Latch",    0, 1, 0, 2) \
  X(ARP_LEN,   "arp_len",   "Arp Last Step", 1, 16, 16, 1) \
  X(ARP_S1, "arp_s1", "Arp Step 1", 0, 1, 1, 2) \
  X(ARP_S2, "arp_s2", "Arp Step 2", 0, 1, 1, 2) \
  X(ARP_S3, "arp_s3", "Arp Step 3", 0, 1, 1, 2) \
  X(ARP_S4, "arp_s4", "Arp Step 4", 0, 1, 1, 2) \
  X(ARP_S5, "arp_s5", "Arp Step 5", 0, 1, 1, 2) \
  X(ARP_S6, "arp_s6", "Arp Step 6", 0, 1, 1, 2) \
  X(ARP_S7, "arp_s7", "Arp Step 7", 0, 1, 1, 2) \
  X(ARP_S8, "arp_s8", "Arp Step 8", 0, 1, 1, 2) \
  X(ARP_S9, "arp_s9", "Arp Step 9", 0, 1, 1, 2) \
  X(ARP_S10, "arp_s10", "Arp Step 10", 0, 1, 1, 2) \
  X(ARP_S11, "arp_s11", "Arp Step 11", 0, 1, 1, 2) \
  X(ARP_S12, "arp_s12", "Arp Step 12", 0, 1, 1, 2) \
  X(ARP_S13, "arp_s13", "Arp Step 13", 0, 1, 1, 2) \
  X(ARP_S14, "arp_s14", "Arp Step 14", 0, 1, 1, 2) \
  X(ARP_S15, "arp_s15", "Arp Step 15", 0, 1, 1, 2) \
  X(ARP_S16, "arp_s16", "Arp Step 16", 0, 1, 1, 2) \
  X(TEMPO,     "tempo",     "Tempo",       20, 300, 120, 0) \
  X(HOST_SYNC, "host_sync", "Sync to Host", 0, 1, 1, 2)

namespace vn {
enum ParamId {
#define VN_ENUM(e, id, name, mn, mx, df, kind) P_##e,
  VN_PARAM_LIST(VN_ENUM)
#undef VN_ENUM
  NUM_PARAMS
};
}
