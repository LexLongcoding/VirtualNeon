#!/usr/bin/env python3
"""Builds docs/VirtualNeon-User-Manual.pdf from docs/manual.html (generated here) using headless Chrome.
Needs: python3, playwright (pip install playwright && playwright install chromium).
Screenshots in docs/img/ come from tools/manual_shots.py."""
import json, os, re, asyncio, html

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
DOCS = os.path.join(ROOT, "docs")
params = json.loads(re.search(r"window\.VN_PARAMS = (\[.*\]);", open(os.path.join(ROOT, "web", "params.js")).read()).group(1))

WAVES = ['Saw', 'Square', 'Triangle', 'Sine', 'Digi Pulse', 'Formant', 'Organ', 'Bell', 'Metal', 'Sync Sweep', 'Fold', 'Saw > Square',
         'Harmonics', 'Vox', 'Bit Crush', 'Grit', 'Glass', 'Reso CZ', 'Pulse Train', 'Comb']
DIVS = ['1/1', '1/2', '1/4', '1/8', '1/16', '1/32', '1/4T', '1/8T', '1/16T']
SRCS = ['Off', 'LFO 1', 'LFO 2', 'Filter EG', 'Amp EG', 'Velocity', 'Mod Wheel', 'Key Track']
DSTS = ['Off', 'Pitch (all)', 'Osc1 Pitch', 'Osc2 Pitch', 'Osc3 Pitch', 'Osc1 Shape', 'Osc2 Shape', 'Osc3 Shape', 'Osc2 Level',
        'Cutoff', 'Resonance', 'Amp', 'Pan', 'LFO1 Rate', 'LFO2 Rate', 'FX Mod Depth', 'Delay Time']
CHOICES = [(r'^osc\d_wave$', WAVES), (r'^osc\d_mod$', ['Off', 'Ring', 'Sync']), (r'^voice_mode$', ['Poly', 'Mono', 'Legato']),
           (r'^flt_type$', ['-24 LPF', '-12 LPF', '-12 BPF', '-12 HPF']), (r'^lfo\d_wave$', ['Triangle', 'Saw', 'Square', 'S & H', 'Sine']),
           (r'^(lfo\d|dly)_div$', DIVS), (r'^p\d_src$', SRCS), (r'^p\d_dst$', DSTS), (r'^mfx_type$', ['Chorus', 'Ensemble', 'Flanger', 'Phaser']),
           (r'^dly_type$', ['Stereo', 'Ping-Pong']), (r'^arp_type$', ['Up', 'Down', 'Alt 1', 'Alt 2', 'Random', 'Trigger']),
           (r'^arp_res$', ['1/24', '1/16', '1/12', '1/8', '1/6', '1/4'])]

def choices(pid):
    for rx, l in CHOICES:
        if re.match(rx, pid): return l
    return None

def t_env(v, tmin): return tmin * 2 ** (v * (14.29 if tmin < 0.0009 else 13.29))
def ftime(s): return f"{s*1000:.1f} ms" if s < 0.01 else (f"{s*1000:.0f} ms" if s < 1 else f"{s:.2f} s")
def fhz(f): return f"{f/1000:.1f} kHz" if f >= 1000 else (f"{f:.0f} Hz" if f >= 10 else f"{f:.2f} Hz")

def fmt(pid, v):
    c = choices(pid)
    if c: return c[int(round(v))]
    p = next(x for x in params if x['id'] == pid)
    if p['kind'] == 2: return 'On' if v > 0.5 else 'Off'
    if pid == 'flt_cutoff': return fhz(20 * 1000 ** v)
    if pid.endswith('_a'): return ftime(t_env(v, 0.0005))
    if pid.endswith('_d') or pid.endswith('_r'): return ftime(t_env(v, 0.001))
    if re.match(r'^lfo\d_rate$', pid): return fhz(0.02 * 2 ** (v * 10.55))
    if pid == 'mfx_rate': return fhz(0.05 * 2 ** (v * 7.64))
    if pid == 'dly_time': return ftime(0.01 * 2 ** (v * 7.229))
    if pid == 'glide': return 'Off' if v < 0.001 else ftime(v * v * 2)
    if pid.endswith('_fine'): return f"{v:+.0f} cents" if v else "0 cents"
    if pid.endswith('_semi'): return f"{v:+.0f} st" if v else "0 st"
    if pid.endswith('_oct'): return f"{v:+.0f}" if v else "0"
    if re.match(r'^eq\d$', pid): return f"{v:+.1f} dB" if v else "0 dB"
    if pid == 'tempo': return f"{v:.0f} BPM"
    if pid == 'amp_pan': return 'Center'
    if pid == 'bend_range': return f"±{v:.0f} st"
    if pid == 'arp_range': return f"{v:.0f} oct"
    if pid == 'arp_len': return f"{v:.0f} steps"
    if p['min'] < 0: return f"{v*100:+.0f}" if v else "0"
    return f"{(v-p['min'])/(p['max']-p['min'])*100:.0f}%"

def rng(p):
    pid = p['id']; c = choices(pid)
    if c: return ' / '.join(c) if len(c) <= 6 else f"{c[0]} … {c[-1]} ({len(c)} choices)"
    if p['kind'] == 2: return 'Off / On'
    if p['min'] == 0 and p['max'] == 1 and pid not in ('flt_cutoff',) and not re.search(r'_(a|d|r)$|rate|time|glide', pid): return '0 – 100%'
    return f"{fmt(pid, p['min'])} – {fmt(pid, p['max'])}"

def section_of(pid):
    for pre, name in [('osc1', 'Oscillator 1'), ('osc2', 'Oscillator 2'), ('osc3', 'Oscillator 3'), ('noise', 'Voice / Mix'), ('glide', 'Voice / Mix'),
                      ('voice', 'Voice / Mix'), ('bend', 'Voice / Mix'), ('flt', 'Filter'), ('feg', 'Filter EG'), ('aeg', 'Amp EG'), ('amp', 'Amp EG'),
                      ('lfo1', 'LFO 1'), ('lfo2', 'LFO 2'), ('p', 'Mod Patch'), ('mfx', 'Mod FX'), ('dly', 'Delay'), ('eq', 'Graphic EQ'),
                      ('master', 'Master'), ('arp', 'Arpeggiator'), ('tempo', 'Arpeggiator'), ('host', 'Arpeggiator')]:
        if pid.startswith(pre): return name
    return ''

rows, last = [], None
for p in params:
    if re.match(r'^arp_s(\d+)$', p['id']):
        n = int(p['id'][5:])
        if n == 1: rows.append(('Arpeggiator', 'Arp Step 1 – 16', 'arp_s1 … arp_s16', 'Off / On', 'On'))
        continue
    if re.match(r'^p[2-6]_', p['id']): continue
    name = p['name'].replace('Patch1', 'Patch 1–6')
    pid = p['id'].replace('p1_', 'p1…p6_') if p['id'].startswith('p1_') else p['id']
    rows.append((section_of(p['id']), name, pid, rng(p), fmt(p['id'], p['def'])))
ptable = ''
for sec, name, pid, r, d in rows:
    if sec != last:
        ptable += f'<tr class="grp"><td colspan="4">{html.escape(sec)}</td></tr>'; last = sec
    ptable += f'<tr><td>{html.escape(name)}</td><td><code>{html.escape(pid)}</code></td><td>{html.escape(r)}</td><td>{html.escape(d)}</td></tr>'

WAVE_INFO = [
    ('Saw', 'Analog', 'Bright and buzzy, rich in every harmonic. The classic for leads, brass, strings and bass.', 'Adds a detuned twin saw for instant thickness'),
    ('Square', 'Analog', 'Hollow and woody (odd harmonics only). Clarinet-like leads and sub bass.', 'Pulse width: 50% → narrow, thinner and nasal'),
    ('Triangle', 'Analog', 'Soft and flute-like, few harmonics.', 'Wave folding: adds brighter, metallic overtones'),
    ('Sine', 'Analog', 'Pure tone with no harmonics. Sub bass, bells and FM-style sounds.', 'Wave folding: grows from pure to complex'),
    ('Digi Pulse', 'Digital', 'Band-limited digital pulse.', 'Sweeps the pulse width from square to very thin'),
    ('Formant', 'Digital', 'A resonant peak sitting on a soft saw.', 'Moves the formant peak up through the harmonics'),
    ('Organ', 'Digital', 'Drawbar organ registrations.', 'Steps through 8 classic drawbar settings'),
    ('Bell', 'Digital', 'Sparse, high partials for chimes and mallets.', 'Spreads the upper partials wider'),
    ('Metal', 'Digital', 'FM-style metallic spectrum.', 'Increases the FM index: clangier and brighter'),
    ('Sync Sweep', 'Digital', 'The sound of a hard-synced saw.', 'Raises the sync ratio: the classic tearing sync sweep'),
    ('Fold', 'Digital', 'Wave-folded sine.', 'More folding = more harmonics'),
    ('Saw > Square', 'Digital', 'Morph between saw and square.', 'Crossfades saw to square'),
    ('Harmonics', 'Digital', 'Fundamental plus one strong upper harmonic.', 'Moves the harmonic higher'),
    ('Vox', 'Digital', 'Vowel formants A-E-I-O-U.', 'Steps through vowels: talking or choir sounds'),
    ('Bit Crush', 'Digital', 'Quantized, lo-fi sine.', 'Fewer bits: grittier'),
    ('Grit', 'Digital', 'Randomized harmonic spectrum.', 'Denser random harmonics'),
    ('Glass', 'Digital', 'Even harmonics for glassy keys.', 'Brighter and more glassy'),
    ('Reso CZ', 'Digital', 'Phase-distortion style resonant sweep.', 'Sweeps the resonance up: very vocal and filter-like'),
    ('Pulse Train', 'Digital', 'Narrow repeating pulses.', 'More pulses per cycle'),
    ('Comb', 'Digital', 'Comb-filtered saw for phasey tones.', 'Moves the comb notches'),
]
wtable = ''.join(f'<tr><td><b>{n}</b></td><td>{t}</td><td>{d}</td><td>{s}</td></tr>' for n, t, d, s in WAVE_INFO)

PRESETS = [
    ('Init Neon', 'Init', 'Clean starting point: two saws, gentle filter.'), ('Neon Lead', 'Lead', 'Legato saw + square lead with glide. Mod wheel adds vibrato.'),
    ('Sync Screamer', 'Lead', 'Hard-sync lead; the filter EG sweeps Osc 2 pitch.'), ('Warm Pad', 'Pad', 'Slow, thick detuned pad with Ensemble and delay.'),
    ('Glass Keys', 'Keys', 'Glass wavetable keys with ping-pong echoes.'), ('Analog Bass', 'Bass', 'Punchy mono bass with a sub oscillator.'),
    ('Acid Line', 'Bass', 'Squelchy resonant 303-style line with the arp running.'), ('Formant Choir', 'Pad', 'Vowel wavetables moved by both LFOs.'),
    ('Bell Tower', 'Keys', 'Long, ringing bells with ping-pong delay.'), ('Phaser Strings', 'Pad', 'String machine with a swirling phaser.'),
    ('Arp Sparkle', 'Arp', '3-octave Alt arpeggio, pluck envelope, synced echoes.'), ('Digital Grit', 'Lead', 'Grit wavetable with S&H LFO on Shape.'),
    ('PWM Brass', 'Brass', 'Pulse-width-modulated brass with slow attack.'), ('Drawbar Organ', 'Keys', 'Organ wavetable with chorus "rotary" shimmer.'),
    ('Wobble Bass', 'Bass', 'Tempo-synced LFO wobbling the cutoff.'), ('Ring Bells', 'FX', 'Ring-modulated sines for metallic bells.'),
    ('Sci-Fi Sweep', 'FX', 'Evolving sync wavetables through a heavy flanger.'), ('Soft Pluck', 'Keys', 'Short, warm pluck for chords and arps.'),
    ('Reso CZ Lead', 'Lead', 'Phase-distortion lead; envelope sweeps the resonance.'), ('Trance Gate', 'Arp', 'Rhythmically gated chord pad using arp Trigger mode.'),
]
prtable = ''.join(f'<tr><td>{i+1:02d}</td><td><b>{n}</b></td><td>{c}</td><td>{d}</td></tr>' for i, (n, c, d) in enumerate(PRESETS))

FLOW_SVG = '''<svg viewBox="0 0 700 210" class="flow" xmlns="http://www.w3.org/2000/svg" font-family="Fira Sans" font-size="13">
<defs><marker id="a" markerWidth="8" markerHeight="8" refX="7" refY="4" orient="auto"><path d="M0,0 L8,4 L0,8 z" fill="#555"/></marker></defs>
<g stroke-width="2" fill="#fff">
<rect x="10" y="20" width="90" height="34" rx="6" stroke="#0bb8cc"/><rect x="10" y="64" width="90" height="34" rx="6" stroke="#0bb8cc"/><rect x="10" y="108" width="90" height="34" rx="6" stroke="#0bb8cc"/>
<rect x="135" y="64" width="80" height="34" rx="6" stroke="#2bb39c"/><rect x="250" y="64" width="80" height="34" rx="6" stroke="#d61fb3"/><rect x="365" y="64" width="70" height="34" rx="6" stroke="#d99a1e"/>
<rect x="470" y="64" width="64" height="34" rx="6" stroke="#7d4fe0"/><rect x="560" y="64" width="56" height="34" rx="6" stroke="#3b74e0"/><rect x="638" y="64" width="54" height="34" rx="6" stroke="#1aa7cc"/>
<rect x="135" y="160" width="150" height="34" rx="6" stroke="#2fbf6a"/><rect x="305" y="160" width="160" height="34" rx="6" stroke="#d99a1e"/>
</g>
<g text-anchor="middle" fill="#222"><text x="55" y="42">OSC 1</text><text x="55" y="86">OSC 2</text><text x="55" y="130">OSC 3</text>
<text x="175" y="86">Mix + Noise</text><text x="290" y="86">Filter</text><text x="400" y="86">Amp</text><text x="502" y="86">Mod FX</text><text x="588" y="86">Delay</text><text x="665" y="86">EQ</text>
<text x="210" y="182">LFO 1 · LFO 2</text><text x="385" y="182">Filter EG · Amp EG</text></g>
<g stroke="#555" stroke-width="1.6" fill="none" marker-end="url(#a)"><path d="M100,37 L135,74"/><path d="M100,81 L133,81"/><path d="M100,125 L135,90"/>
<path d="M215,81 L248,81"/><path d="M330,81 L363,81"/><path d="M435,81 L468,81"/><path d="M534,81 L558,81"/><path d="M616,81 L636,81"/></g>
<g stroke="#999" stroke-width="1.3" stroke-dasharray="4 3" fill="none" marker-end="url(#a)"><path d="M210,160 L280,100"/><path d="M360,160 L300,100"/><path d="M420,160 L400,100"/><path d="M180,160 L60,145"/></g>
<text x="350" y="14" text-anchor="middle" fill="#888" font-size="11">audio path (solid) · modulation (dashed, routed in the Mod Patch)</text></svg>'''

CSS = '''
@page { size: Letter; margin: 0.7in 0.75in 0.75in; @bottom-center { content: counter(page); font: 9pt "Fira Sans"; color: #888; } }
@page cover { margin: 0; @bottom-center { content: none; } }
* { box-sizing: border-box; }
body { font: 10.5pt/1.5 "Fira Sans", "DejaVu Sans", sans-serif; color: #1d1d24; margin: 0; }
h1 { font: 800 24pt/1.1 "Fira Sans"; margin: 0 0 6pt; letter-spacing: -.3px; break-after: avoid; }
h1 .num { color: var(--c, #d61fb3); margin-right: 8pt; }
h2 { font: 700 13.5pt/1.2 "Fira Sans"; margin: 16pt 0 4pt; color: #111; break-after: avoid; }
h3 { font: 700 11pt "Fira Sans"; margin: 12pt 0 2pt; break-after: avoid; }
p { margin: 0 0 7pt; } ul, ol { margin: 0 0 8pt; padding-left: 16pt; } li { margin-bottom: 2pt; }
.chap { break-before: page; border-top: 5pt solid var(--c, #d61fb3); padding-top: 12pt; }
.lead { font-size: 11.5pt; color: #444; margin-bottom: 10pt; }
img.shot { width: 100%; border-radius: 6pt; margin: 6pt 0 10pt; box-shadow: 0 2pt 8pt rgba(0,0,0,.25); break-inside: avoid; }
img.half { width: 58%; }
img.shot { max-height: 6.2in; object-fit: contain; }
img.menu { width: 30%; float: right; margin: 2pt 0 8pt 14pt; }
table { width: 100%; border-collapse: collapse; font-size: 9.3pt; margin: 4pt 0 10pt; break-inside: auto; }
th { text-align: left; background: #1d1d24; color: #fff; padding: 4pt 6pt; font-weight: 600; }
td { padding: 3.5pt 6pt; border-bottom: .6pt solid #ddd; vertical-align: top; }
tr { break-inside: avoid; }
tr.grp td { background: #f1eef6; font-weight: 700; color: #6a2a8a; padding-top: 5pt; }
code { font: 8.6pt "DejaVu Sans Mono", monospace; color: #6a2a8a; }
.tip { border-left: 3.5pt solid #0bb8cc; background: #effbfd; padding: 6pt 10pt; margin: 8pt 0 10pt; break-inside: avoid; border-radius: 0 4pt 4pt 0; }
.tip b:first-child { color: #087f8f; }
.warn { border-left-color: #e0731b; background: #fff5ec; } .warn b:first-child { color: #b5530a; }
.ctl { display: grid; grid-template-columns: 105pt 1fr; gap: 3pt 12pt; margin: 4pt 0 10pt; }
.ctl dt { font-weight: 700; } .ctl dd { margin: 0; }
kbd { font: 8.8pt "DejaVu Sans Mono"; border: .7pt solid #bbb; border-bottom-width: 1.6pt; border-radius: 3pt; padding: 0 4pt; background: #fafafa; }
.cols { columns: 2; column-gap: 22pt; }
.flow { width: 100%; margin: 6pt 0 10pt; }
.steps { counter-reset: s; list-style: none; padding: 0; }
.steps li { counter-increment: s; position: relative; padding-left: 26pt; margin-bottom: 7pt; }
.steps li::before { content: counter(s); position: absolute; left: 0; top: -1pt; width: 18pt; height: 18pt; border-radius: 50%; background: #d61fb3; color: #fff; font-weight: 700; text-align: center; line-height: 18pt; font-size: 9.5pt; }
/* cover */
.cover { page: cover; height: 11in; width: 8.5in; background: radial-gradient(ellipse at 50% 0%, #2a1840 0%, #0a0a10 60%, #050507 100%); color: #fff; padding: 1.1in 0.8in 0.6in; position: relative; overflow: hidden; }
.cover .t { font: 400 64pt/1 "Crimson Text", serif; font-style: italic; text-shadow: 0 0 6pt #fff, 0 0 18pt #ff2bd6, 0 0 38pt #ff2bd6; }
.cover .s { letter-spacing: 5pt; font-size: 10pt; color: #b9b9cc; text-transform: uppercase; margin: 14pt 0 34pt; }
.cover img { width: 100%; border-radius: 8pt; box-shadow: 0 0 40pt #ff2bd655, 0 10pt 30pt #000; }
.cover .m { position: absolute; bottom: 0.7in; left: 0.8in; right: 0.8in; display: flex; justify-content: space-between; color: #8b8b9e; font-size: 9.5pt; border-top: .6pt solid #333; padding-top: 10pt; }
.cover .m b { color: #22e8ff; font-weight: 600; }
.toc { columns: 2; column-gap: 24pt; font-size: 10.5pt; } .toc div { padding: 2.5pt 0; border-bottom: .5pt dotted #ccc; } .toc span { color: #d61fb3; font-weight: 700; display: inline-block; width: 20pt; }
'''

def chap(num, title, color, body):
    return f'<section class="chap" style="--c:{color}"><h1><span class="num">{num}</span>{title}</h1>{body}</section>'

img = lambda f, cls='shot': f'<img class="{cls}" src="img/{f}">'

CH = []
CH.append(chap('1', 'Welcome to Virtual Neon', '#d61fb3', f'''
<p class="lead">Virtual Neon is an 8-voice polyphonic virtual analog synthesizer inspired by the compact hardware synths of the early 2000s. It has three oscillators, a multimode filter, two envelopes, two LFOs, a modulation patch bay, a full effects section and a 16-step arpeggiator, all on one panel with no menus to dig through.</p>
<p>It was designed to be friendly for beginners: every control explains itself when you hover over it, almost every knob can be modulated with a right-click, and 20 factory presets give you a starting point for every kind of sound.</p>
<h2>Three ways to play</h2>
<table><tr><th>Version</th><th>What it is</th><th>Best for</th></tr>
<tr><td><b>Browser</b></td><td>The single file <code>VirtualNeon.html</code>. Runs in Chrome or Edge, online or offline.</td><td>Trying it instantly, any computer, no install</td></tr>
<tr><td><b>Standalone</b></td><td><code>Virtual Neon.exe</code> for Windows, with its own audio and MIDI device settings.</td><td>Playing live with a MIDI keyboard and low latency</td></tr>
<tr><td><b>VST3 plugin</b></td><td><code>Virtual Neon.vst3</code> for any VST3 DAW (Ableton Live, FL Studio, Cubase, Reaper, Studio One, Bitwig…).</td><td>Making music: automation, recording, saving with your project</td></tr></table>
<p>All three use the same sound engine and the same panel, so a patch sounds identical everywhere.</p>
<h2>Feature summary</h2>
<div class="cols"><ul>
<li>8 voices; Poly, Mono and Legato modes with glide</li>
<li>3 oscillators: Saw, Square, Triangle, Sine + 16 morphing digital wavetables</li>
<li>Ring modulation and hard sync</li>
<li>Filter: -24 dB LPF, -12 dB LPF, BPF and HPF with drive</li>
<li>Filter and Amp ADSR envelopes</li>
<li>2 LFOs with 5 waveforms, key sync and tempo sync</li>
<li>6-slot Mod Patch with 7 sources and 16 destinations</li>
<li>Chorus, Ensemble, Flanger, Phaser</li>
<li>Stereo / Ping-Pong delay with tempo sync</li>
<li>7-band graphic EQ with spectrum display</li>
<li>16-step arpeggiator with clickable steps</li>
<li>Oscilloscope, MIDI Learn, presets</li></ul></div>'''))

CH.append(chap('2', 'Installation', '#0bb8cc', '''
<h2>Browser version</h2>
<ol class="steps"><li>Double-click <b>VirtualNeon.html</b> (top folder of the download). It opens in your default browser. For MIDI keyboard support use <b>Google Chrome</b> or <b>Microsoft Edge</b>.</li>
<li>Click <b>Power On</b>. Browsers only allow sound after you click.</li>
<li>Play with the on-screen keyboard, your computer keys or a MIDI keyboard.</li></ol>
<div class="tip warn"><b>“Failed to fetch”?</b> You opened <code>web/index.html</code>, which is the source page and only works from a web server. Open <b>VirtualNeon.html</b> instead.</div>
<h2>Windows standalone app</h2>
<ol class="steps"><li>Copy <b>Virtual Neon.exe</b> anywhere you like, for example your Desktop or <code>C:\\Program Files\\Virtual Neon</code>.</li>
<li>Run it. Click <b>Options</b> at the top of the window, then <b>Audio/MIDI Settings</b>.</li>
<li>Choose your audio device. Use the ASIO driver of your audio interface if you have one; otherwise use Windows Audio. A buffer of 128–256 samples is a good start.</li>
<li>Under <b>Active MIDI inputs</b> tick your keyboard or controller.</li></ol>
<h2>VST3 plugin</h2>
<ol class="steps"><li>Copy the folder <b>Virtual Neon.vst3</b> to <code>C:\\Program Files\\Common Files\\VST3\\</code>.</li>
<li>Open your DAW and rescan plugins if it doesn't find new ones automatically.</li>
<li>Insert <b>Virtual Neon</b> on an instrument / MIDI track. It appears under Instruments → Synth.</li></ol>
<div class="tip"><b>Requirement:</b> the panel uses Microsoft Edge <b>WebView2</b>, which is built into Windows 11 and up-to-date Windows 10. If the plugin window stays blank, install the free “WebView2 Evergreen Runtime” from Microsoft.</div>
<h2>Building from source</h2>
<p>The project includes a GitHub Actions workflow that builds the plugin and app automatically. To build locally you need Visual Studio 2022 (Desktop development with C++) and CMake 3.22 or later. From the project folder, run:</p>
<p><code>cmake -S plugin -B build -G "Visual Studio 17 2022" -A x64</code><br><code>cmake --build build --config Release</code></p>
<p>JUCE and the WebView2 SDK are downloaded automatically. See <code>README.md</code> for details.</p>'''))

CH.append(chap('3', 'Quick start: your first sound in 5 minutes', '#2fbf6a', f'''
<ol class="steps">
<li><b>Pick a preset.</b> Use the <b>◀ ▶</b> arrows next to the preset name, or click the name to choose from the list. Try <i>04 Warm Pad</i>, then <i>06 Analog Bass</i>.</li>
<li><b>Play.</b> Click the on-screen keys, or use your computer keyboard: <kbd>A</kbd> is C, <kbd>W</kbd> is C♯, <kbd>S</kbd> is D, and so on along the row. <kbd>Z</kbd> and <kbd>X</kbd> shift the octave.</li>
<li><b>Turn Cutoff.</b> The big pink knob in the Filter section. Drag it down: the sound gets darker. Drag it up: brighter. This is the most important knob on any synth.</li>
<li><b>Add movement.</b> Right-click <b>Cutoff</b> and choose <i>Modulate Cutoff with → LFO 1</i>. Now the filter sweeps by itself. A green ring around the knob shows the modulation. Change the speed with LFO 1 <b>Rate</b>.</li>
<li><b>Try the arpeggiator.</b> Click <b>Arp On</b>, hold a chord, then click a few of the 16 step buttons to switch them off. You've made a rhythm!</li></ol>
{img('full.png')}
<div class="tip"><b>Hover to learn.</b> Rest the mouse on any control and the hint bar at the bottom of the panel tells you what it does and shows its exact value. Click <b>?</b> in the top bar for a one-page cheat sheet.</div>
<h2>Working the controls</h2>
<dl class="ctl"><dt>Knobs</dt><dd>Drag up/down. Hold <kbd>Shift</kbd> for fine adjustment. The mouse wheel also works.</dd>
<dt>Double-click</dt><dd>Resets a knob or slider to its default value.</dd>
<dt>Right-click</dt><dd>Opens the control menu: MIDI Learn, reset, and <i>Modulate with…</i> for modulatable knobs.</dd>
<dt>Selectors</dt><dd>The glowing displays (wave, filter type, etc.) are drop-down lists. Click to choose.</dd>
<dt>Buttons</dt><dd>Click to toggle. The LED in the button lights when it's on.</dd></dl>'''))

CH.append(chap('4', 'How a synth makes sound', '#7d4fe0', f'''
<p class="lead">Every patch follows the same path, from left to right across the panel. Once you know this path, every synth makes sense.</p>
{FLOW_SVG}
<ol><li><b>Oscillators</b> generate raw, buzzing tones at the pitch you play.</li>
<li>The <b>Mixer</b> blends the three oscillators and optional noise.</li>
<li>The <b>Filter</b> removes frequencies, usually the highs, to shape the brightness and character.</li>
<li>The <b>Amp</b> controls the volume over time, shaped by the Amp EG.</li>
<li><b>Effects</b> (Mod FX, Delay, EQ) add space, width and polish.</li></ol>
<p>Meanwhile <b>modulators</b> move knobs for you. <b>Envelopes</b> (EG) are triggered by each note and move once: attack, decay, sustain, release. <b>LFOs</b> repeat endlessly to create vibrato, wobble, tremolo and sweeps. The <b>Mod Patch</b> decides which modulator moves which knob.</p>
<h2>Patch recipes</h2>
<table><tr><th>Sound</th><th>Recipe</th></tr>
<tr><td><b>Fat bass</b></td><td>Mono mode. Saw on Osc 1, Square on Osc 2 at Octave -1. Cutoff around 30%, Resonance 30%, Filter EG Int +50, Filter EG Sustain 0, Decay ~40%.</td></tr>
<tr><td><b>Lush pad</b></td><td>Two saws with Shape 60% and Osc 2 Fine -12. Amp Attack and Release around 60–70%. Cutoff 45%. Mod FX Ensemble, Mix 60%.</td></tr>
<tr><td><b>Pluck</b></td><td>Amp Sustain 0, Decay ~55%. Filter EG Int +55, Filter Sustain 0. Add a 1/8 delay.</td></tr>
<tr><td><b>Sync lead</b></td><td>Osc 2 Mod = Sync, Osc 2 Semi +7. Patch Filter EG → Osc2 Pitch with amount +0.5. Mono or Legato with a little glide.</td></tr>
<tr><td><b>Wobble</b></td><td>LFO 1 Sine, Tempo on, 1/8. Patch LFO 1 → Cutoff, amount +0.55. Resonance 50%, Drive 50%.</td></tr>
<tr><td><b>Vibrato on the wheel</b></td><td>Patch Mod Wheel → Pitch (all), amount about +0.15, with LFO 1 at ~5 Hz. Easiest done with the Neon Lead preset, which already has it.</td></tr></table>'''))

CH.append(chap('5', 'Oscillators', '#0bb8cc', f'''
{img('sec_osc_1.png', 'shot half')}
<p>Each of the three oscillators has the same controls. Oscillator 1 is the <b>master</b>; Oscillators 2 and 3 can be ring-modulated by it or synced to it.</p>
<dl class="ctl"><dt>Wave</dt><dd>Selects the waveform. The screen under it draws the wave, live, including the effect of Shape.</dd>
<dt>Octave</dt><dd>-2 to +2 octaves.</dd><dt>Semi</dt><dd>-12 to +12 semitones. +7 (a fifth) and +12 (an octave) are classic.</dd>
<dt>Fine</dt><dd>±50 cents. Detuning two oscillators by 5–15 cents gives a thick, chorused sound.</dd>
<dt>Shape</dt><dd>Changes the timbre. What it does depends on the wave (see the table).</dd>
<dt>Level</dt><dd>Volume of the oscillator in the mix. Osc 3 starts at 0, so turn it up to hear it.</dd>
<dt>Mod (Osc 2 & 3)</dt><dd><b>Off</b>; <b>Ring</b> multiplies the oscillator with Osc 1 for bell-like, metallic tones; <b>Sync</b> restarts its wave every cycle of Osc 1, so changing its pitch changes the timbre rather than the note, giving the famous “tearing” sync sound.</dd></dl>
<h2>The 20 waveforms</h2>
<table><tr><th>Wave</th><th>Type</th><th>Sound</th><th>Shape knob</th></tr>{wtable}</table>
<div class="tip"><b>Tip:</b> the digital wavetables really come alive when Shape is modulated. Right-click Shape → <i>Modulate with LFO 2</i> and set a slow rate.</div>'''))

CH.append(chap('6', 'Voice and Mix', '#2bb39c', f'''
{img('sec_voice___mix.png', 'shot half')}
<dl class="ctl"><dt>Mode</dt><dd><b>Poly</b> plays up to 8 notes at once. <b>Mono</b> plays one note; when you release a key it returns to the previous held note. <b>Legato</b> is Mono, but overlapping notes don't restart the envelopes, so you get smooth, connected lead lines.</dd>
<dt>Noise</dt><dd>Adds white noise before the filter, useful for breath, wind, snares and percussive attacks.</dd>
<dt>Glide</dt><dd>Portamento: the pitch slides from one note to the next (up to 2 seconds). Works best in Mono or Legato.</dd>
<dt>Bend</dt><dd>Pitch-bend range of the pitch wheel, 0–12 semitones.</dd></dl>'''))

CH.append(chap('7', 'Filter', '#d61fb3', f'''
{img('sec_filter.png')}
<dl class="ctl"><dt>Type</dt><dd><b>-24 LPF</b> is a steep low-pass: smooth, deep, the classic analog sound. <b>-12 LPF</b> is gentler and brighter. <b>-12 BPF</b> keeps only a band around the cutoff, for thin, nasal or telephone sounds. <b>-12 HPF</b> removes the lows, for thin pads and airy textures.</dd>
<dt>Cutoff</dt><dd>The filter frequency, 20 Hz – 20 kHz. Lower = darker (for LPF).</dd>
<dt>Resonance</dt><dd>Boosts the frequencies right at the cutoff. Medium values add bite; high values whistle and squelch.</dd>
<dt>EG Int</dt><dd>How far the Filter EG moves the cutoff on each note. Positive opens it, negative closes it. Bipolar: centre is zero.</dd>
<dt>Key Trk</dt><dd>Keyboard tracking: at 100%, higher notes open the filter by the same amount, so the tone stays even across the keyboard.</dd>
<dt>Drive</dt><dd>Saturation before the filter for warmth and grit.</dd></dl>
<div class="tip"><b>Classic acid:</b> -24 LPF, Cutoff ~28%, Resonance ~85%, EG Int ~+60, Filter EG Decay ~45% and Sustain 0. Then play the arp. That's the <i>Acid Line</i> preset.</div>'''))

CH.append(chap('8', 'Envelopes', '#d99a1e', f'''
{img('sec_filter_eg.png', 'shot half')}{img('sec_amp_eg.png')}
<p>An envelope (EG) is a shape that plays once each time you press a key. The curve above the knobs shows the shape live.</p>
<dl class="ctl"><dt>Attack</dt><dd>Time to rise from zero to full. Short = punchy; long = swelling (0.5 ms – 10 s).</dd>
<dt>Decay</dt><dd>Time to fall from the peak to the sustain level.</dd>
<dt>Sustain</dt><dd>The level held for as long as the key is down. 0 makes plucked, percussive sounds.</dd>
<dt>Release</dt><dd>Time to fade out after you let go of the key.</dd></dl>
<p>The <b>Filter EG</b> moves the cutoff (amount set by Filter <b>EG Int</b>). The <b>Amp EG</b> shapes the volume. The Amp section also has:</p>
<dl class="ctl"><dt>Level</dt><dd>Overall voice volume.</dd><dt>Velocity</dt><dd>How much playing harder makes notes louder. 0 = every note the same.</dd><dt>Pan</dt><dd>Stereo position.</dd></dl>
<p>Both envelopes are also available as sources in the Mod Patch, so the Filter EG can sweep pitch, shape, pan and more.</p>'''))

CH.append(chap('9', 'LFOs', '#2fbf6a', f'''
{img('sec_lfo_1.png', 'shot half')}
<p>The two Low Frequency Oscillators are slow, repeating waves that move other controls. On their own they make no sound; you route them in the <b>Mod Patch</b> or with a right-click on a knob.</p>
<dl class="ctl"><dt>Wave</dt><dd>Triangle (smooth up/down), Saw (ramp), Square (switching between two values), <b>S & H</b> (sample & hold: random steps, the classic “computer” sound) and Sine.</dd>
<dt>Rate</dt><dd>Speed, 0.02 – 30 Hz.</dd>
<dt>Key Sync</dt><dd>When on, the LFO restarts from the beginning with every note, and each voice gets its own LFO. When off, all voices share one free-running LFO.</dd>
<dt>Tempo</dt><dd>Locks the rate to the tempo; choose the note value in the box under Rate (1/1 to 1/16T). In a DAW with Host Sync on, it follows the song tempo.</dd></dl>
<p>Typical uses: <b>vibrato</b> (LFO → Pitch, small amount, ~5 Hz), <b>wobble</b> (LFO → Cutoff, synced), <b>tremolo</b> (LFO → Amp), <b>auto-pan</b> (LFO → Pan) and <b>evolving wavetables</b> (slow LFO → Shape).</p>'''))

CH.append(chap('10', 'Mod Patch', '#e0731b', f'''
{img('sec_mod_patch.png', 'shot half')}
<p>The Mod Patch is a 6-slot patch bay. Each row connects one <b>source</b> to one <b>destination</b> with an <b>amount</b>. Drag the amount slider right for positive and left for negative (inverted) modulation; double-click it to reset to zero.</p>
<table><tr><th>Sources</th><th>Destinations</th></tr>
<tr><td>LFO 1, LFO 2<br>Filter EG, Amp EG<br>Velocity<br>Mod Wheel<br>Key Track (note position)</td>
<td>Pitch (all oscillators), Osc 1/2/3 Pitch, Osc 1/2/3 Shape, Osc 2 Level, Cutoff, Resonance, Amp, Pan, LFO 1 Rate, LFO 2 Rate, FX Mod Depth, Delay Time</td></tr></table>
<h2>One-click modulation</h2>
{img('menu.png', 'shot menu')}
<p>Right-click any knob that can be modulated (Cutoff, Resonance, Shape, Semi, Osc 2 Level, Amp Level, Pan, LFO Rates, Mod FX Depth, Delay Time) and choose a source under <i>Modulate … with</i>. Virtual Neon finds a free patch slot, sets a sensible starting amount and flashes the slot so you can find it. A coloured ring around the knob shows the modulation range: green for LFO 1, purple for LFO 2, amber for Filter EG, pink for Mod Wheel, white for Velocity. Choose <i>Remove … modulation</i> from the same menu to undo it.</p>
<div class="tip"><b>Pitch amounts are extra fine near zero</b>, so a small amount gives gentle vibrato and the full amount spans ±24 semitones.</div>'''))

CH.append(chap('11', 'Effects', '#7d4fe0', f'''
{img('sec_mod_fx.png', 'shot half')}
<h2>Mod FX</h2>
<p>Switch it on with the <b>On</b> button in the section title.</p>
<dl class="ctl"><dt>Chorus</dt><dd>Thickens and widens. Great on pads, keys and basses.</dd>
<dt>Ensemble</dt><dd>A lush three-voice chorus, like vintage string machines.</dd>
<dt>Flanger</dt><dd>A sweeping, metallic “jet” sound. Raise Feedback for intensity.</dd>
<dt>Phaser</dt><dd>A 6-stage swirling notch sweep. Classic on strings, electric pianos and pads.</dd>
<dt>Speed / Depth</dt><dd>Rate and intensity of the sweep. Depth can be modulated (destination FX Mod Depth).</dd>
<dt>Feedback</dt><dd>Resonance of the Flanger and Phaser.</dd><dt>Mix</dt><dd>Balance between the dry and effected sound.</dd></dl>
{img('sec_delay.png', 'shot half')}
<h2>Delay</h2>
<dl class="ctl"><dt>Type</dt><dd><b>Stereo</b> echoes on each side, or <b>Ping-Pong</b> echoes bouncing left and right.</dd>
<dt>Tempo Sync</dt><dd>On: the delay time is a note value (box under Time). Off: set the Time knob freely, 10 ms – 1.5 s.</dd>
<dt>Feedback</dt><dd>Number of repeats. The repeats get darker each time, like tape.</dd><dt>Mix</dt><dd>Echo volume.</dd></dl>
<p>Modulating <b>Delay Time</b> with a slow LFO gives tape-style pitch wobble.</p>
{img('sec_graphic_eq.png', 'shot half')}
<h2>Graphic EQ</h2>
<p>Seven sliders boost or cut 63 Hz, 160 Hz, 400 Hz, 1 kHz, 2.5 kHz, 6.3 kHz and 16 kHz by up to 12 dB. The display shows the live spectrum of your sound (purple) and the EQ curve (cyan). Double-click a slider to reset it to 0 dB. Rule of thumb: cut before you boost, and cut 160–400 Hz to clean up muddy pads.</p>
<h2>Master</h2><p>The big white <b>Master</b> knob in the top bar sets the output level. A soft limiter prevents harsh digital clipping.</p>'''))

CH.append(chap('12', 'Arpeggiator', '#e8325f', f'''
{img('sec_arpeggiator.png')}
<p>The arpeggiator turns held chords into patterns. Turn it on with <b>Arp On</b>, then hold some notes.</p>
<dl class="ctl"><dt>Type</dt><dd><b>Up</b>, <b>Down</b>, <b>Alt 1</b> (up and down, end notes not repeated), <b>Alt 2</b> (up and down, end notes repeated), <b>Random</b>, and <b>Trigger</b> (plays the whole chord on every step, for rhythmic chord stabs).</dd>
<dt>Resolution</dt><dd>Step length: 1/24, 1/16, 1/12, 1/8, 1/6 or 1/4 note.</dd>
<dt>Range</dt><dd>Spans the pattern over 1–4 octaves.</dd>
<dt>Gate</dt><dd>Note length per step. 100% is legato (notes tie together).</dd>
<dt>Last Step</dt><dd>Pattern length, 1–16 steps. Steps after the last step are dimmed. Odd lengths like 5 or 7 against the beat make interesting polyrhythms.</dd>
<dt>Steps 1–16</dt><dd>Click a step to switch it on (lit) or off (dark). Off steps are rests, so you can program rhythms. The running light shows the current step. Steps are grouped in fours, one beat each at 1/16.</dd>
<dt>Latch</dt><dd>Keeps the arp running after you release the keys. Play a new chord to replace it.</dd>
<dt>Tempo</dt><dd>20–300 BPM, used by the arp, synced LFOs and synced delay.</dd>
<dt>Host Sync</dt><dd>In a DAW: follow the song tempo and lock the arp to the bar grid while the transport plays.</dd></dl>
<div class="tip"><b>Try:</b> load <i>20 Trance Gate</i>, hold a minor chord, and switch steps on and off while it plays.</div>'''))

CH.append(chap('13', 'Presets', '#d61fb3', f'''
{img('sec_top.png')}
<ul><li><b>◀ ▶</b> step through presets; click the preset name for the full list, grouped by category.</li>
<li><b>Save</b> stores your sound as a user preset (shown under “User presets”). Saving with an existing name overwrites it.</li>
<li><b>Export</b> writes the current sound to a <code>.vnpreset</code> file you can back up or share; <b>Import</b> loads one. (Export and Import are hidden in the plugin, where your DAW saves the sound with the project.)</li>
<li><b>Randomize Patch</b> creates a new random, but musical, patch. Great for inspiration; save the good ones!</li></ul>
<h2>Factory presets</h2>
<table><tr><th>#</th><th>Name</th><th>Type</th><th>Description</th></tr>{prtable}</table>
<p>MIDI Program Change messages 0–19 select factory presets 1–20.</p>'''))

CH.append(chap('14', 'Playing and MIDI', '#0bb8cc', f'''
{img('sec_kbrow.png')}
<h2>On-screen performance controls</h2>
<dl class="ctl"><dt>Keyboard</dt><dd>Click or drag across the keys. Clicking lower on a key plays louder (higher velocity). Notes from your MIDI keyboard light up here too.</dd>
<dt>Pitch wheel</dt><dd>Drag to bend; it springs back to centre.</dd><dt>Mod wheel</dt><dd>Drag to set; it's a source in the Mod Patch.</dd>
<dt>Octave − / +</dt><dd>Shifts the computer-keyboard octave.</dd><dt>Hold</dt><dd>Acts as a sustain pedal.</dd>
<dt>Panic</dt><dd>Top bar: stops all sound immediately.</dd></dl>
<h2>Computer keyboard</h2>
<table><tr><th>Keys</th><th>Function</th></tr>
<tr><td><kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> <kbd>F</kbd> <kbd>G</kbd> <kbd>H</kbd> <kbd>J</kbd> <kbd>K</kbd> <kbd>L</kbd> <kbd>;</kbd></td><td>White keys C D E F G A B C D E</td></tr>
<tr><td><kbd>W</kbd> <kbd>E</kbd> <kbd>T</kbd> <kbd>Y</kbd> <kbd>U</kbd> <kbd>O</kbd> <kbd>P</kbd></td><td>Black keys</td></tr>
<tr><td><kbd>Z</kbd> / <kbd>X</kbd></td><td>Octave down / up</td></tr><tr><td><kbd>Space</kbd></td><td>Panic (all notes off)</td></tr></table>
<h2>Connecting a MIDI keyboard</h2>
<p><b>Browser:</b> connect the keyboard before opening the page (or it will appear when plugged in). In the top bar, the MIDI box lists your devices; “All MIDI inputs” listens to all of them. <b>CH</b> filters to one MIDI channel (Omni = all). The MIDI LED flashes when messages arrive. Web MIDI needs Chrome or Edge, and doesn't work in sandboxed embeds; if the box says “MIDI blocked here”, open <b>VirtualNeon.html</b> directly.</p>
<p><b>Standalone:</b> Options → Audio/MIDI Settings → tick your device. <b>Plugin:</b> the DAW routes MIDI from the track.</p>
<h2>MIDI Learn</h2>
<ol class="steps"><li>Click <b>Learn</b> in the top bar (or right-click a control → <i>MIDI Learn</i>).</li>
<li>Click the control you want to map. It flashes.</li>
<li>Move a knob or fader on your controller. Done: the hint bar shows the CC number.</li></ol>
<p>To remove a mapping, right-click the control → <i>Clear MIDI CC</i>. Mappings are remembered (in the browser) or saved with your project (plugin).</p>
<h2>MIDI implementation</h2>
<table><tr><th>Message</th><th>Response</th></tr>
<tr><td>Note On / Off</td><td>Plays notes, velocity sensitive (amount set by Amp Velocity)</td></tr>
<tr><td>Pitch Bend</td><td>Bends all oscillators by the Bend range</td></tr>
<tr><td>CC 1 Mod Wheel</td><td>Mod Wheel source (and on-screen wheel)</td></tr>
<tr><td>CC 64 Sustain</td><td>Sustain pedal (Poly mode)</td></tr>
<tr><td>CC 120 / 123</td><td>All sound off / all notes off</td></tr>
<tr><td>Program Change 0–19</td><td>Selects factory presets 1–20</td></tr>
<tr><td>Any other CC</td><td>Assignable to any control with MIDI Learn</td></tr></table>'''))

CH.append(chap('15', 'Using Virtual Neon in a DAW', '#3b74e0', '''
<ul><li><b>Automation:</b> every control is a plugin parameter. Use your DAW's automation lanes, or arm automation write and turn knobs on the panel; touches are recorded properly.</li>
<li><b>Saving:</b> the complete sound, the preset name and your MIDI Learn mappings are saved inside your DAW project.</li>
<li><b>Tempo:</b> with <b>Host Sync</b> on (default), the arpeggiator, synced LFOs and synced delay follow the project tempo, and the arp locks to the bar grid while the transport plays.</li>
<li><b>Resizing:</b> drag the window corner. The panel scales to fit.</li>
<li><b>CPU:</b> Virtual Neon is very light (about 2% of one CPU core for 8 voices), so dozens of instances are fine.</li>
<li><b>Computer keyboard:</b> some DAWs capture key presses for their own shortcuts. Click inside the panel first, or use your DAW's MIDI keyboard instead.</li></ul>'''))

CH.append(chap('16', 'Troubleshooting', '#e0731b', '''
<table><tr><th>Problem</th><th>Solution</th></tr>
<tr><td>“Audio could not start: Failed to fetch”</td><td>You opened <code>web/index.html</code>. Open <b>VirtualNeon.html</b> instead.</td></tr>
<tr><td>No sound in the browser</td><td>Click <b>Power On</b>. Check the Master knob, the Amp Level and that at least one oscillator Level is up. Check your system volume and output device.</td></tr>
<tr><td>MIDI box says “MIDI blocked here” or “not supported”</td><td>Use Chrome or Edge, and open <b>VirtualNeon.html</b> directly rather than inside an embedded preview. Allow MIDI access if the browser asks.</td></tr>
<tr><td>Stuck notes</td><td>Click <b>Panic</b> or press <kbd>Space</kbd>.</td></tr>
<tr><td>Arp does nothing</td><td>Arp On must be lit and at least one step on. In a DAW with Host Sync, the arp runs while the DAW transport plays, or free-running when stopped.</td></tr>
<tr><td>Plugin window is blank</td><td>Install the Microsoft Edge WebView2 Runtime.</td></tr>
<tr><td>Crackles (standalone)</td><td>Increase the audio buffer size in Options → Audio/MIDI Settings; use your interface's ASIO driver.</td></tr>
<tr><td>DAW doesn't list the plugin</td><td>Make sure <code>Virtual Neon.vst3</code> is in <code>C:\\Program Files\\Common Files\\VST3</code> and rescan.</td></tr></table>
<h2>Specifications</h2>
<table><tr><td>Polyphony</td><td>8 voices (Poly), 1 (Mono / Legato)</td></tr><tr><td>Oscillators</td><td>3 per voice + noise; 4 analog (PolyBLEP anti-aliased) + 16 wavetables (8 morph frames, band-limited mipmaps)</td></tr>
<tr><td>Filter</td><td>Zero-delay-feedback state-variable filter; 12 dB and 24 dB slopes; LPF / BPF / HPF; drive</td></tr>
<tr><td>Modulation</td><td>2 ADSR envelopes, 2 LFOs, 6-slot patch bay</td></tr><tr><td>Effects</td><td>Chorus / Ensemble / Flanger / Phaser, Stereo / Ping-Pong delay (up to 2 s), 7-band graphic EQ, soft limiter</td></tr>
<tr><td>Arpeggiator</td><td>6 types, 1–4 octaves, 16 steps, 20–300 BPM or host tempo</td></tr><tr><td>Formats</td><td>Browser (WebAssembly + AudioWorklet), Windows Standalone, VST3</td></tr></table>'''))

CH.append(chap('A', 'Parameter reference', '#6a2a8a', f'''
<p>Every parameter, as it appears to your DAW's automation. The <i>ID</i> is used in exported preset files.</p>
<table><tr><th>Parameter</th><th>ID</th><th>Range</th><th>Default</th></tr>{ptable}</table>'''))

TOC = ''.join(f'<div><span>{n}</span>{t}</div>' for n, t in [
    ('1', 'Welcome'), ('2', 'Installation'), ('3', 'Quick start'), ('4', 'How a synth makes sound'), ('5', 'Oscillators'), ('6', 'Voice and Mix'),
    ('7', 'Filter'), ('8', 'Envelopes'), ('9', 'LFOs'), ('10', 'Mod Patch'), ('11', 'Effects'), ('12', 'Arpeggiator'), ('13', 'Presets'),
    ('14', 'Playing and MIDI'), ('15', 'Using it in a DAW'), ('16', 'Troubleshooting & specs'), ('A', 'Parameter reference')])

doc = f'''<!DOCTYPE html><html><head><meta charset="utf-8"><title>Virtual Neon User Manual</title><style>{CSS}</style></head><body>
<div class="cover"><div class="t">Virtual Neon</div><div class="s">Polyphonic Virtual Analog Synthesizer &nbsp;·&nbsp; User Manual</div>
<img src="img/full.png"><div class="m"><span><b>Version 1.0</b> &nbsp; Browser · Windows Standalone · VST3</span><span>8 voices · 3 oscillators · 16-step arpeggiator</span></div></div>
<section style="break-before:page"><h1>Contents</h1><div class="toc">{TOC}</div>
<div class="tip" style="margin-top:22pt"><b>New to synthesizers?</b> Read chapters 3 and 4 first. They take ten minutes and explain everything you need to start making your own sounds.</div></section>
{''.join(CH)}</body></html>'''

out_html = os.path.join(DOCS, "manual.html")
open(out_html, "w", encoding="utf-8").write(doc)

async def render():
    from playwright.async_api import async_playwright
    async with async_playwright() as p:
        exe = os.environ.get("CHROME")
        b = await (p.chromium.launch(executable_path=exe) if exe else p.chromium.launch())
        pg = await b.new_page()
        await pg.goto("file://" + os.path.abspath(out_html)); await pg.wait_for_timeout(500)
        await pg.pdf(path=os.path.join(DOCS, "VirtualNeon-User-Manual.pdf"), format="Letter", print_background=True, prefer_css_page_size=True)
        await b.close()
asyncio.run(render())
print("manual: docs/VirtualNeon-User-Manual.pdf")
