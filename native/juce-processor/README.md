# Dronez — JUCE AudioProcessor

Architecture step between the `juce-spike` proof-of-concept and a full Stage 2
native port.  Promotes the spike's `AudioAppComponent` to a proper
`AudioProcessor` + `AudioProcessorEditor`, which is the base for both the
standalone app and the eventual VST3/AU plugin.

---

## What this proves

| Question | Answer |
|---|---|
| Can AudioProcessor separate audio from UI? | Yes — PluginProcessor.h/cpp owns all audio state; PluginEditor owns zero |
| Does APVTS handle thread-safe parameter exchange? | Yes — bloom slider uses SliderAttachment; no manual atomic.store() |
| Can MIDI arrive inline on the audio thread? | Yes — MidiBuffer in processBlock; no separate MidiInput callback thread |
| Does getState/setStateInformation work? | Yes — XML-serialised APVTS state round-trips correctly |
| Does VST3 build without a separately installed SDK? | Yes — JUCE bundles it; VS 2022 Build Tools are sufficient |
| Does the standalone app match the spike visually? | Yes — same 2c3e50 colour scheme, BLOOM slider, status label |

---

## Architectural upgrade over the spike

### `juce-spike` (AudioAppComponent)

```
MainComponent (one class)
  ├─ audio state (owned here)
  ├─ UI widgets (owned here)
  ├─ Manual std::atomic<float> atomicBloom
  ├─ slider.onValueChange → atomicBloom.store()
  ├─ juce::MidiInput callback (MIDI thread → atomic<int>)
  └─ AudioDeviceManager (owned by AudioAppComponent base)
```

### `juce-processor` (AudioProcessor + AudioProcessorEditor)

```
DronezProcessor (AudioProcessor)
  ├─ audio state (private, audio thread)
  ├─ APVTS "bloom" parameter (atomic float* — thread-safe)
  ├─ processBlock() receives MidiBuffer (on audio thread, no extra thread)
  ├─ getStateInformation / setStateInformation (preset persistence)
  └─ createEditor() → DronezEditor

DronezEditor (AudioProcessorEditor)
  ├─ UI widgets only (no audio state)
  ├─ SliderAttachment → APVTS (automation + preset recall safe)
  ├─ isPlaying toggled via proc.isPlaying (std::atomic<bool>)
  └─ Timer at 4 Hz → updateStatusLabel via proc.getRootFrequency()
```

### Key improvements

1. **MIDI on audio thread** — MIDI arrives via `MidiBuffer& midiMessages` in
   `processBlock`.  No separate `juce::MidiInput` callback thread.  No
   `std::atomic<int> pendingMidiNote` needed.

2. **APVTS parameter** — `apvts.getRawParameterValue("bloom")` returns a
   `std::atomic<float>*` managed by JUCE.  The editor uses `SliderAttachment`
   instead of a manual `onValueChange` callback.  Host automation works
   automatically.

3. **Preset persistence** — `getStateInformation` / `setStateInformation`
   serialise the APVTS state to XML.  DAW session save and standalone preset
   files both work.

4. **Plugin + standalone from one codebase** — `juce_add_plugin(FORMATS
   Standalone VST3)` builds both from the same `PluginProcessor.cpp`.
   No duplication.

---

## Build requirements

Same as `juce-spike`:

| Tool | Minimum |
|---|---|
| Windows 10 / 11 | — |
| Visual Studio 2022 Build Tools | C++ workload |
| CMake 3.22+ | Bundled with VS Build Tools |
| Git | Any recent |

No internet access needed if `../juce-spike/build/_deps/juce-src` exists
(reused automatically via `FETCHCONTENT_SOURCE_DIR_JUCE`).

---

## Build steps

### PowerShell helper

```powershell
cd native\juce-processor
.\build_windows.ps1                 # Standalone + VST3, Release
.\build_windows.ps1 -Config Debug
.\build_windows.ps1 -Target standalone
.\build_windows.ps1 -Target vst3
.\build_windows.ps1 -Clean          # delete build\ first
```

### Manual CMake

```powershell
cmake -G "Visual Studio 17 2022" -A x64 -S . -B build
cmake --build build --config Release --target DronezProcessor_Standalone --parallel
cmake --build build --config Release --target DronezProcessor_VST3        --parallel
```

---

## Artifacts (Release)

```
build\DronezProcessor_artefacts\Release\
  Standalone\Dronez.exe                              5.4 MB — standalone app
  VST3\Dronez.vst3\Contents\x86_64-win\Dronez.vst3  4.4 MB — VST3 bundle
  VST3\Dronez.vst3\Contents\Resources\moduleinfo.json
```

### Run standalone

```powershell
& 'build\DronezProcessor_artefacts\Release\Standalone\Dronez.exe'
```

### Install VST3

Use the install script — it copies the plugin **and** the cello samples into
the bundle so the plugin finds audio without any extra configuration:

```powershell
cd native\juce-processor
.\install_vst3.ps1              # Release (default)
.\install_vst3.ps1 -Config Debug
.\install_vst3.ps1 -SamplesOnly # refresh samples only, skip plugin copy
```

The script installs to the Windows user VST3 folder (no admin required):

```
%LOCALAPPDATA%\Programs\Common\VST3\Dronez.vst3\
  Contents\
    x86_64-win\
      Dronez.vst3          ← plugin binary
    Resources\
      moduleinfo.json
      samples\
        cello\
          C2.mp3  G2.mp3  C3.mp3  G3.mp3  C4.mp3   ← bundled samples
```

Then rescan plugins in your DAW (see **DAW testing** section below).
Dronez will appear as an Instrument under the "Dronez" manufacturer.

---

## MSVC gotchas found (supplement to juce-spike README)

### 1. `rootFrequency` access from editor

`rootFrequency` lives on the audio thread (private member of `DronezProcessor`).
The editor must use `proc.getRootFrequency()` — a trivial inline getter.
Reading an aligned `double` at 4 Hz from the UI thread is safe on x86-64
(Intel/AMD guarantee atomic 8-byte aligned loads).  A `std::atomic<double>`
would be overkill for a status display.

### 2. `AudioParameterFloat` constructor deprecation

JUCE 7 deprecated the long-form constructor in favour of `ParameterID` +
`AudioParameterFloatAttributes`.  Use:

```cpp
layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID { "bloom", 1 },
    "Bloom",
    juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
    0.0f));
```

The old form compiles but generates C4996 warnings under JUCE recommended flags.

### 3. VST3 needs no extra SDK

`juce_audio_plugin_client` bundles the Steinberg VST3 SDK.
`target_link_libraries(... juce::juce_audio_plugin_client)` is all that's
needed.  The `.vst3` bundle structure (`Contents/x86_64-win/`) is generated
automatically by the `DronezProcessor_VST3` target.

---

---

## DAW testing (`dronez-juce-daw-load-test-v1`)

### Quick path

```powershell
cd native\juce-processor
.\build_windows.ps1            # build Standalone + VST3
.\install_vst3.ps1             # copy plugin + samples to user VST3 folder
# then rescan in DAW (see below)
```

### Sample discovery — how the plugin finds audio

`PluginProcessor::findSamplesDir()` checks these locations in order:

| Priority | Path | When used |
|---|---|---|
| 1 | `DRONEZ_SAMPLE_DIR` environment variable | Explicit override; any context |
| 2 | Inside bundle: `Contents\Resources\samples\cello\` | After `install_vst3.ps1`; primary DAW path |
| 3 | `%APPDATA%\Dronez\samples\cello\` | Manual user install |
| 4 | Walk up from exe looking for `public\samples\cello` | Dev standalone build (automatic) |

**If samples are not found**, the plugin editor shows an orange error message
with the exact `%APPDATA%` path to place the files — not silent failure.

### Rescan instructions

**Reaper:**
1. Options → Preferences → Plug-ins → VST
2. Add `%LOCALAPPDATA%\Programs\Common\VST3` to VST3 paths if not already listed
3. Re-scan → Dronez appears in the instrument list

**Ableton Live 11/12:**
1. Preferences → Plug-ins → VST3 Folder: ensure `%LOCALAPPDATA%\Programs\Common\VST3` is scanned
2. Rescan → Dronez appears in Browser → Plug-ins → VST3 → Dronez

**Any other VST3 host:**
Add `%LOCALAPPDATA%\Programs\Common\VST3` to the host's VST3 scan path,
then rescan.  The resolved path on this machine is:
`C:\Users\<username>\AppData\Local\Programs\Common\VST3`

### Expected plugin behavior in DAW

| Action | Expected result |
|---|---|
| Load plugin | Editor opens (420×310 px); status shows "Cello sampler (looping, xfade boundary)" |
| Samples missing | Status shows orange "SAMPLES NOT FOUND" with the exact path to fix |
| Press START DRONE | Drone auto-triggers on G2; loops continuously |
| Send MIDI note-on | Changes drone pitch; retriggers sampler |
| Move BLOOM slider | Reverb wet level rises; pattern sine fades — automatable |
| Press STOP DRONE | `allNotesOff` sent; audio stops within release envelope (~500 ms) |
| DAW saves project | BLOOM value persists (APVTS state in session file) |

### DAW test status

| Test | Status |
|---|---|
| VST3 builds | ✅ 5.47 MB Release binary — 2026-05-25 |
| install_vst3.ps1 installs bundle + samples | ✅ 5/5 samples in bundle Resources |
| Bundle structure correct (moduleinfo.json, x86_64-win) | ✅ verified 2026-05-25 |
| DAW detected on machine | ✅ REAPER 7.73 installed |
| Plugin scanned and loads in DAW | ✅ REAPER loads Dronez; editor opens |
| Audio plays in DAW | ✅ confirmed in REAPER session |
| MIDI note changes work in DAW | ✅ confirmed in REAPER session |
| BLOOM automation in DAW | ✅ confirmed in REAPER session |
| MIDI polish build installed | ✅ 2026-05-25 17:42 — voices 4→8, gain ramp, allNotesOff tail |

Manual checklist: `docs/daw-play-test-checklist.md`

### Known DAW limitations

| Item | Notes |
|---|---|
| Hosted sample path | Resolved via bundle Resources (after install script); DRONEZ_SAMPLE_DIR as override |
| START DRONE button | Not automatable; use MIDI note-on for host-triggered playback |
| Tempo sync | Not implemented; drone is free-running |
| AU / macOS | Not attempted; requires Xcode |
| Plugin signing / notarisation | Not done; Windows SmartScreen may warn on first run |

---

## Sample placement (`dronez-juce-sampler-voice`)

The cello samples must be reachable from the executable at runtime.
They live in the repository at:

```
dronez/
  public/
    samples/
      cello/
        C2.mp3   (MIDI 36, covers notes 0–39)
        G2.mp3   (MIDI 43, covers notes 40–45)
        C3.mp3   (MIDI 48, covers notes 46–51)
        G3.mp3   (MIDI 55, covers notes 52–57)
        C4.mp3   (MIDI 60, covers notes 58–127)
```

`PluginProcessor::findSamplesDir()` walks up the directory tree from
`currentExecutableFile`, looking for `public/samples/cello`.  For the
standalone app this resolves automatically — the `.exe` is 6 levels below the
repo root.  No path configuration is needed.

**VST3 in a DAW:** the "executable" is the host DAW, not the plugin.
`findSamplesDir()` will fail gracefully (logs to JUCE debugger, drone silent).
Fixing sample discovery for the hosted plugin case is a follow-up task
(options: embedded BinaryData, user-configured path, plugin-adjacent data dir).

---

## Runtime behaviour (`dronez-juce-sampler-voice`)

| Trigger | What happens |
|---|---|
| Press START DRONE | Injects a MIDI note-on (G2 / note 43) → cello sample plays |
| MIDI note-on | Retriggers sampler at the new pitch; pattern oscillator follows |
| Bloom slider | Reverb wet ↑, pattern sine level ↓ (unchanged from sine era) |
| Press STOP DRONE | `allNotesOff` sent to sampler; audio stops cleanly |

**Known limitation — single-shot sustain:**
`juce::SamplerVoice` plays the sample to completion (typically 3–6 s for these
cello MP3s) and then the drone goes silent.  The pattern sine oscillator (root /
5th / oct / 5th, every 0.5 s) continues indefinitely and keeps audio alive.
True infinite sustain requires loop-point metadata in the sample data or a
custom looping voice — deferred to the next sampler task.

---

## MIDI Polish (`dronez-juce-midi-polish-v1`)

Five surgical DSP improvements applied to PluginProcessor only.
LoopingSamplerVoice and PluginEditor are unchanged.

| Change | Before | After | Audible effect |
|---|---|---|---|
| Voice count | 4 | **8** | Rapid MIDI changes no longer steal voices; no hard-cut click |
| allNotesOff on stop | `false` (hard cut) | **`true`** (tail-off) | STOP fades via ADSR release instead of clicking to silence |
| masterGainSmooth ramp | none | **0→1 on start (~60 ms), 1→0 on stop (~200 ms)** | No edge transient on START or STOP |
| MidiBuffer per block | `MidiBuffer samplerMidi = midiMessages` (heap alloc) | **member reuse; zero-copy normal path** | No audio impact; eliminates RT allocation |
| reverb.setParameters | every block | **gated on Δwet > 0.001** | No audio impact; skips coefficient recalc on steady-state blocks |

---

## What remains unknown / not yet built

| Item | Status | Notes |
|---|---|---|
| AU plugin (macOS) | Not attempted | Requires macOS + Xcode; same CMake `FORMATS AU` |
| Full chop engine | Not implemented | Scope is outside this architecture step |
| DAW tempo sync | Not implemented | Needs `AudioPlayHead` query in processBlock |
| MIDI-only drone trigger | Not implemented | START DRONE button is not automatable; MIDI note-on works |
| Plugin signing | Not done | Windows may warn; not required for dev/personal use |
| COPY_PLUGIN_AFTER_BUILD | Disabled | Replaced by install_vst3.ps1; could re-enable if preferred |
| Plugin installer / packaging | Deferred | Stage 3 task |

---

---

## Living Drone (`dronez-juce-living-drone-v1`)

Three surgical DSP changes that make the cello drone feel continuous and
evolving instead of obviously looping.

| Change | Detail |
|---|---|
| Three sampler layers | root / fifth (+7 semi) / sub-octave (−12 semi) |
| Shared sound objects | Loaded once (ref-counted); no duplicate audio memory |
| Per-layer LFO | Root 0.031 Hz / Fifth 0.043 Hz / Sub 0.027 Hz; phases staggered 0/⅓/⅔ |
| LFO depth | Root ±12 %, Fifth ±18 %, Sub ±15 %  — subtle, not wobbly |
| Loop offset stagger | Root 0 %, Fifth 33 %, Sub 67 % of buffer — crossfades never coincide |
| Per-layer ADSR attack | Root 50 ms / Fifth 250 ms / Sub 400 ms — drone "breathes in" |
| Level hierarchy | Root 0.80 / Fifth 0.45 / Sub 0.22 — roughly same RMS as old single layer |
| MIDI routing | Fifth/sub get transposed note-ons (±7 / −12) on live MIDI changes |
| Audio-thread safety | No heap alloc in processBlock; MidiBuffer members pre-allocated |

### What improved musically

- The drone no longer has an audible hard loop point — the three crossfades
  land at different sample positions so no single periodic glitch stands out.
- The drone swells and breathes over 20–40 s cycles (three independent LFOs).
- The fifth layer adds harmonic richness; the sub layer adds low warmth.
- START now has a staggered breath-in: root enters in 50 ms, fifth swells in
  over 250 ms, sub over 400 ms — much more like a live ensemble entering.

### What remains imperfect

- The cello sample loop is still audible on solo headphone listening at the
  crossfade boundary; more sophisticated crossfading (or granular scatter)
  would fully eliminate it.
- Layer gains are hardcoded; exposing a "richness" knob would be useful.
- Detune (cents offset between layers) was omitted; would add more warmth.
- The sub layer sounds like pitched-up bass, not a true sub-octave; a real
  sub-octave sample would improve it.

### Build results (2026-05-25)

| Target | Result |
|---|---|
| DronezProcessor_Standalone | ✅ clean build |
| DronezProcessor_VST3       | ✅ clean build |
| install_vst3.ps1           | ✅ 5/5 samples + plugin installed |

---

## Recommended next task

`dronez-juce-living-drone-v2` — add subtle cents detune between layers
(±3–8 cents per layer via a pitchRatio nudge in LoopingSamplerVoice).
This is the single remaining improvement that would most increase the "live
ensemble" feeling without over-engineering.

Alternatively: `dronez-juce-richness-param` — expose a single "Richness"
slider (0–1) that blends the fifth/sub layer gains from 0 to their current
values, giving the performer real-time control over drone density.
