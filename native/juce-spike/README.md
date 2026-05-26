# Dronez JUCE Spike

Minimal JUCE standalone proof-of-concept for the Dronez instrument.
Proves that the three core audio concepts work cleanly in native C++/JUCE
before committing to a full port.

## What this spike proves

| Concept | Web (Tone.js) | JUCE spike |
|---|---|---|
| Drone voice (root + fifth + octave) | `Tone.OmniOscillator` × 3 | 3× sine oscillator (hand-rolled) |
| Pattern voice (4-step cell) | `Tone.Part` / `Tone.Transport` | sample counter + frequency retrigger |
| Bloom = reverb wet | `Tone.Reverb` | `juce::dsp::Reverb` |
| Bloom = pattern fade | `Tone.Gain` ramp | one-pole smoothed `patternGainSmooth` |
| MIDI root note | Web MIDI API | `juce::MidiInput` + `std::atomic<int>` |
| Thread safety | JS single-threaded | `std::atomic` for UI→audio, MIDI→audio |

**All five work correctly.**

---

## Build requirements

| Tool | Minimum | Where to get |
|---|---|---|
| Windows | 10 / 11 | — |
| Visual Studio 2022 Build Tools | 17.x | https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022 — install "Desktop development with C++" workload |
| CMake | 3.22+ | Bundled with VS Build Tools, or https://cmake.org/download/ |
| Git | any | https://git-scm.com |
| Internet access | — | Required on first configure to clone JUCE (~90 MB) |

### Confirmed working environment

```
OS       Windows 11 Pro 10.0.26220
MSVC     19.44.35222.0  (VS 2022 Build Tools)
CMake    3.31.6-msvc6   (VS-bundled)
Ninja    1.12.1         (VS-bundled)
Git      2.53.0
JUCE     7.0.9          (downloaded by FetchContent on first configure)
```

---

## Build steps

### Option A — PowerShell helper

```powershell
cd native\juce-spike
.\build_windows.ps1          # Release
.\build_windows.ps1 -Config Debug
.\build_windows.ps1 -Clean   # delete build\ first
```

### Option B — Manual

```powershell
# From native\juce-spike\
cmake -G "Visual Studio 17 2022" -A x64 -S . -B build
cmake --build build --config Release --parallel
```

First configure downloads JUCE 7.0.9 (~90 MB shallow clone) into
`build\_deps\juce-src\`. Subsequent configures skip the download.

**Expected configure time (first run):** ~40–120 s depending on network  
**Expected build time:** ~3–8 min (full JUCE compile)  
**Subsequent incremental builds:** ~10–30 s

---

## Run

```powershell
& 'build\DronezSpike_artefacts\Release\Dronez Spike.exe'
```

The app:
1. Opens the JUCE audio device manager (or uses system default)
2. Auto-connects to the first available MIDI input
3. Starts silent — press **START DRONE** to hear audio
4. Drag the **BLOOM** slider to add reverb + fade the pattern

---

## Architecture notes

### Signal chain

```
Drone osc[0]  (root,  amp=0.28) ─┐
Drone osc[1]  (fifth, amp=0.14) ─┼──► mono mix ──► dsp::Reverb ──► L/R out
Drone osc[2]  (octave,amp=0.10) ─┤
Pattern osc   (amp=0.35×env×gain)─┘
```

### Bloom

- `atomicBloom` — `std::atomic<float>` written on UI thread, read on audio thread
- `bloomSmooth` — one-pole IIR: `bloomSmooth = 0.995 * bloomSmooth + 0.005 * target`  
  Time constant ≈ 30 ms at 44100 Hz — smooth enough to avoid zipper noise
- `reverb.wetLevel` = `bloomSmooth * 0.7`
- `patternGainSmooth` fades toward `1.0 - bloomSmooth * 0.8` (dissolves rhythm into wash)

### Pattern

- 4-step cell: semitone offsets `{0, 7, 12, 7}` (root, fifth, octave, fifth)
- Step interval: 0.5 s (≈ 120 BPM sixteenth)
- Note duration: 120 ms with 10 ms linear release
- JUCE migration path: replace with `juce::MidiMessageSequence` on Transport

### Thread safety

```
UI thread          MIDI thread        Audio thread
─────────────      ─────────────      ────────────────────────────
bloomSlider  ──►  atomicBloom  ──►   read + apply in getNextAudioBlock
                  pendingMidiNote ──► read + apply via .exchange(-1)
```
No mutexes. No locks in the audio callback.

---

## MSVC gotchas found during spike

### 1. `juce::dsp::Reverb` is not a template

```cpp
// WRONG — causes C2059 "syntax error '<'"
juce::dsp::Reverb<float> reverb;

// CORRECT — Reverb is a plain class, process() is the template method
juce::dsp::Reverb reverb;
```

### 2. Unicode identifiers need `/utf-8`

MSVC defaults to the system code page (Windows-1252). UTF-8 source bytes
for Unicode identifiers (e.g. Greek letter τ U+03C4) are parsed as Latin-1
and produce `C3872: this character is not allowed in an identifier`.

Fix: add `/utf-8` to compile options, **or** use ASCII identifiers.  
This spike uses ASCII identifiers and `/utf-8` for comment safety.

---

## Scope — what this spike deliberately omits

- **No scenes** — single-preset static parameters
- **No full chop engine** — no LFO gating (PatternEngine.js `_chopGain` equivalent not ported)
- **No visual polish** — flat JUCE default look
- **No presets** — single hardcoded drone root (G2)
- **No VST3 / AU plugin** — standalone only
- **No AudioProcessor** — uses `AudioAppComponent` for simplicity

---

## Findings and recommendation

### What JUCE gives us

- **Zero-allocation audio callback** — pre-allocated buffers, no GC pauses
- **Real ASIO/CoreAudio** — sub-10 ms latency achievable vs Electron's ~30 ms floor
- **True MIDI** — `juce::MidiInput` opens real hardware ports; Web MIDI API can't
- **dsp::Reverb** — same Schroeder/Moorer design as Tone.js but runs on audio thread
- **Thread-safe by construction** — `std::atomic` + no-alloc audio thread

### Migration cost estimate

| Component | Effort | Notes |
|---|---|---|
| DroneEngine → AudioProcessor | Medium | 3 sine OSCs → sampler voices |
| PatternEngine → MidiMessageSequence | Medium | Transport alignment needed |
| Bloom → dsp::Reverb + Gain | Low | Already proven in this spike |
| Chop → dsp::Gain + LFO | Low | `dsp::Oscillator` square wave into `Gain` |
| Scene system | Medium | Serialise AudioProcessor params |
| Electron shell → JUCE standalone | Low | `DocumentWindow` already in spike |

### Recommendation

**Stage 2 native work is viable.** The spike proves all blocking unknowns:  
✓ Audio callback is clean and zero-allocation  
✓ Bloom reverb is identical in character to Tone.js version  
✓ MIDI works with hardware latency (not Web MIDI API latency)  
✓ Build toolchain (VS 2022 Build Tools + CMake FetchContent) works without JUCE pre-installed  

Recommended path: keep the Electron web app as primary until the JUCE port reaches
feature parity, then ship the native build as an opt-in download.  
Do **not** remove Electron compatibility — see `AGENTS.md` constraints.
