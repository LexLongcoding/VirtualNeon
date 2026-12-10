# Virtual Neon

An 8-voice polyphonic virtual analog synth in the spirit of the microKORG (no vocoder),
designed to be approachable for beginners. It runs from **one shared engine and one shared UI** in three ways:

| Target | How it runs |
|---|---|
| **Web browser** | `dist/VirtualNeon.html`: a single file. Audio uses AudioWorklet + WebAssembly; MIDI uses Web MIDI (Chrome / Edge) |
| **VST3 plugin** (Windows) | JUCE 8. The C++ engine runs natively and the UI is the same HTML inside WebView2 |
| **Standalone app** (Windows) | Same JUCE build, `Virtual Neon.exe`, with its own audio + MIDI device settings (Options button) |

## Features

- **3 oscillators**, each with wave, octave, semi, fine, shape and level controls.
  - Analog waves (band-limited PolyBLEP): **Saw, Square, Triangle, Sine**.
  - 16 digital wavetables (band-limited mipmaps, morph with Shape): Digi Pulse, Formant, Organ, Bell, Metal, Sync Sweep, Fold, Saw > Square, Harmonics, Vox, Bit Crush, Grit, Glass, Reso CZ, Pulse Train, Comb.
  - OSC 2 and OSC 3 can **Ring**-modulate or hard-**Sync** to OSC 1. Noise generator.
  - Shape does something on every wave: Saw gets a detuned twin, Square gets pulse width, Triangle and Sine get wave folding, and wavetables get a morph position.
- **Voice**: Poly (8 voices), Mono or Legato. Glide and pitch-bend range.
- **Filter**: -24 LPF, -12 LPF, -12 BPF and -12 HPF (TPT state-variable). Cutoff, resonance, EG intensity (bipolar), key tracking and drive.
- **Filter EG and Amp EG** (ADSR with live curve displays). Amp level, velocity sensitivity and pan.
- **2 LFOs**: Triangle, Saw, Square, S&H and Sine. Free rate or tempo-synced divisions, plus key sync.
- **Mod Patch**: 6 slots. Sources are LFO1, LFO2, Filter EG, Amp EG, Velocity, Mod Wheel and Key Track. Destinations are Pitch, Osc1/2/3 Pitch, Osc1/2/3 Shape, Osc2 Level, **Cutoff**, Resonance, **Amp**, Pan, LFO1/2 Rate, **FX Mod Depth** and **Delay Time**.
  Right-click any modulatable knob and pick *Modulate with LFO 1 / LFO 2…* to route it in one click. Modulated knobs show a coloured ring.
- **Mod FX**: **Chorus, Ensemble, Flanger, Phaser**, with speed, depth, feedback and mix.
- **Delay**: Stereo or Ping-Pong, free time or tempo sync, feedback (damped) and mix.
- **7-band Graphic EQ** with a live response curve and spectrum analyser.
- **Arpeggiator**: Up, Down, Alt 1, Alt 2, Random and Trigger. Range 1–4 octaves, gate, resolution 1/24–1/4, latch, last step, and **16 clickable on/off steps (beat-grouped in fours)** with a running-step light. Follows host tempo and transport in a DAW.
- **Oscilloscope**, voice LEDs, MIDI LED, neon-lit knobs and buttons, woodgrain cheeks.
- **20 factory presets**, user presets, export / import (`.vnpreset`) and a *Randomize Patch* button.
- **MIDI**: notes and velocity, pitch bend, mod wheel (CC1), sustain (CC64), all-notes-off, Program Change (selects presets), channel filter (web), and **MIDI Learn** for every control (click *Learn*, click a control, move your hardware knob).
- Beginner help: hover any control for a plain-English explanation in the hint bar, or press **?** for a getting-started card.
- Computer keyboard: `A W S E D F T G Y H U J K O L P ;` play notes, `Z` / `X` change octave, `Space` is panic.

**Play online:** https://lexlongcoding.github.io/virtualneon/ &nbsp;·&nbsp; **User manual:** [docs/VirtualNeon-User-Manual.pdf](docs/VirtualNeon-User-Manual.pdf) &nbsp;·&nbsp; **Downloads:** [latest release](https://github.com/lexlongcoding/virtualneon/releases/latest)

## Quick start (browser)

Open **`VirtualNeon.html`** (top folder; the same file is in `dist/`) in Chrome or Edge and click **Power On**.
Don't open `web/index.html`: that's the source page, and it only works from a local web server (e.g. `python -m http.server` inside `web/`). The file is fully self-contained,
so it also works offline from disk. If a page's security policy blocks AudioWorklet, it falls back to a main-thread audio path automatically. Web MIDI needs Chrome/Edge and a page that isn't inside a sandboxed frame.

## Building the VST3 + Standalone for Windows

**Option A: download it.** Ready-made Windows builds are on the [Releases page](https://github.com/lexlongcoding/virtualneon/releases/latest).
The included workflow `.github/workflows/build-windows.yml` builds every push on `windows-latest` (artifact **VirtualNeon-Windows**)
and publishes a GitHub Release whenever the number in `VERSION` has no release yet. Bump `VERSION` and push to release again.

**Option B: build locally.**

1. Install **Visual Studio 2022 or newer** (workload "Desktop development with C++") and **CMake 3.22+**. Git is required too.
2. From this folder:
   ```
   cmake -S plugin -B build -A x64
   cmake --build build --config Release
   ```
   CMake downloads JUCE 8.0.9 and the Microsoft WebView2 SDK automatically (statically linked, so there's no DLL to ship).
3. Outputs:
   - `build/VirtualNeon_artefacts/Release/VST3/Virtual Neon.vst3`: copy it to `C:\Program Files\Common Files\VST3\`
   - `build/VirtualNeon_artefacts/Release/Standalone/Virtual Neon.exe`

The UI needs the **WebView2 Runtime**. It ships with Windows 11 and current Windows 10. If it's missing, install the
Evergreen runtime from Microsoft.

**Standalone MIDI and audio:** click *Options → Audio/MIDI Settings* at the top of the window to pick your audio
device (ASIO/WASAPI) and enable MIDI inputs.

**In a DAW:** every control is a host-automatable parameter. Patches are saved with your project, including MIDI-learn
mappings and the preset name. Turning a knob records automation (begin/end gestures are sent). With *Host Sync* on, the arp,
synced LFOs and synced delay follow the DAW tempo, and the arp locks to the DAW's bar grid while playing.

## Project layout

```
VERSION                release version (bump it to publish a new GitHub Release)
engine/vn_params.h     parameter table: the single source of truth (108 params)
engine/vn_engine.h     the whole DSP engine; header-only, no libc, shared by WASM and JUCE
engine/vn_wasm.cpp     WebAssembly exports for the browser
web/                   UI source: index.html (layout/CSS), app.js (logic), presets.js, vn-worklet.js
tools/build_wasm.sh    rebuilds the .wasm, params.js and the bundled HTML (needs clang with wasm32 + wasm-ld)
tools/bundle.py        inlines everything into dist/VirtualNeon.html and plugin/Resources/
tools/render_test.cpp  offline engine test (renders a WAV, checks NaN/levels/CPU)
tools/make_manual.py   rebuilds docs/VirtualNeon-User-Manual.pdf (needs playwright + Chromium)
docs/                  user manual (PDF + HTML source) and its screenshots
plugin/                JUCE CMake project (PluginProcessor = engine + MIDI + state, PluginEditor = WebView bridge)
VirtualNeon.html       ready-to-run browser build (copy of dist/VirtualNeon.html)
```

### Changing things

- **Sound or DSP**: edit `engine/vn_engine.h`, then run `tools/build_wasm.sh` (browser) and rebuild the plugin.
- **New parameter**: add a row to `engine/vn_params.h`, use it in the engine, run `tools/build_wasm.sh`, then add a control in `web/app.js` → `build()`.
- **UI or presets**: edit `web/`, then run `python3 tools/bundle.py` (the plugin embeds the bundled HTML at build time).
- **Engine test**: `g++ -std=c++17 -O2 tools/render_test.cpp -o render_test && ./render_test out.wav`

## Engine notes

- 8 voices. The control rate is every 8 samples for LFOs, mod matrix and filter coefficients. Envelopes run per sample.
- Oscillators: PolyBLEP saw and pulse. Wavetables are 16 sets × 8 morph frames × 8 band-limited mip levels × 1024 samples, generated at startup by additive synthesis.
- Filter: Simper/Cytomic trapezoidal SVF. The -24 dB mode is two cascaded stages.
- CPU: about 2% of one core for 8 voices at 48 kHz (measured natively). The browser build is a 39 KB .wasm.

## Limits

- Program Change in the plugin loads factory presets through the UI, so it works while the plugin window is open.
- User presets in the plugin live in the WebView's local storage (`%APPDATA%\Virtual Neon\WebView2`). DAW projects always store the full patch.
