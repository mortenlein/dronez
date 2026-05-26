# Dronez Architecture

## Purpose

Dronez is an ambient performance instrument for sustained drones, rhythmic/melodic pattern fragments, chop/gate behavior, and bloom transitions into atmospheric wash.

The app should remain narrow and instrument-like.

## Product Model

```text
Drone Bed
  +
Pattern Engine
  +
Chop/Gate Engine
  +
Bloom / FX Evolution
  =
Dronez Performance Instrument
```

## Current Prototype Stack

```text
Electron shell direction
  └─ Vite renderer
      └─ Svelte UI
          └─ Tone.js audio engine
              └─ local/offline cello samples
```

## Target Long-Term Stack

```text
Stage 1: Electron/Svelte/Tone.js prototype
Stage 2: JUCE standalone native app
Stage 3: JUCE VST3/AU plugin
```

Electron is useful for prototype UX and fast iteration. JUCE is the future target for low latency, MIDI, ASIO/CoreAudio/JACK/WASAPI, and DAW plugin support.

## Major Runtime Concepts

### Drone Engine

Responsible for:
- sustained sample playback
- drone note/root
- harmonic layers
- ghost layers
- wash/grit controls
- base FX routing
- start/stop lifecycle
- crescendo behavior for current prototype

Current file:
- `src/audio/DroneEngine.js`

Future direction:
- split into smaller modules once behavior stabilizes.

### Pattern Engine

Responsible for:
- repeating melodic cells
- relative intervals from root
- rhythm values
- probability
- velocity
- humanize
- octave offsets
- pattern volume
- bloom amount

Target files:
- `src/audio/PatternEngine.js`
- `src/audio/patternPresets.js`

Pattern Engine should not become a full sequencer. It should create live rhythmic/melodic fragments that support the drone.

### Chop/Gate Engine

Responsible for:
- chopping drone
- chopping pattern
- chopping both
- eventually selectable targets:
  - Drone
  - Pattern
  - Both
  - possibly Reverb Tail only later

Current chop exists in `DroneEngine.js`. It can stay there initially, but the UI should prepare for target selection.

### Bloom

Bloom is a performance behavior, not just one slider.

Bloom means:
- attacks soften
- reverb/wash increases
- delay feedback rises
- rhythm becomes less distinct
- pattern dissolves into drone

In prototype, Bloom can be implemented simply as pattern wetness/reverb/wash changes. Later JUCE can model it more precisely.

## Recommended Source Layout

```text
src/
  App.svelte
  app.css

  components/
    Transport.svelte
    PresetSelector.svelte
    NoteGrid.svelte
    FxRack.svelte
    ChopPanel.svelte
    CrescendoPanel.svelte
    PatternPanel.svelte

  audio/
    DroneEngine.js
    PatternEngine.js
    patternPresets.js
    sampleManifest.js

  lib/
    notes.js
    formatters.js

public/
  samples/
    cello/
      README.md
```

## Offline Samples

Prototype samples should live under:

```text
public/samples/cello/
```

The audio engine should load via relative/public paths that work in:
- Vite dev
- Vite build
- Electron packaged renderer

Avoid remote sample URLs.

## Sample Manifest

Use a small manifest instead of hardcoding sample paths deep inside the engine.

Example:

```js
export const celloSamples = {
  baseUrl: "/samples/cello/",
  urls: {
    C2: "C2.mp3",
    G2: "G2.mp3",
    C3: "C3.mp3",
    G3: "G3.mp3",
    C4: "C4.mp3"
  }
};
```

## State Strategy

For now:
- plain Svelte state is enough
- pass callbacks/props to components
- avoid adding stores unless prop drilling becomes painful

Later:
- a small performance state store may make sense
- avoid global mutable audio state outside audio engine instances

## Electron Boundary

Do not put Electron APIs directly in Svelte components.

Renderer should remain mostly web-compatible.

If Electron-specific behavior becomes necessary, create a small adapter layer:

```text
src/platform/electronBridge.js
src/platform/browserBridge.js
```

## JUCE Migration Boundary

Do not rewrite now.

But keep concepts portable:
- Pattern definition as data
- Presets as data
- Root note + intervals
- FX parameters as named values
- Transport state explicit
- MIDI mappings explicit

This makes later JUCE migration easier.
