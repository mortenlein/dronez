# Task: dronez-pattern-engine-v1

## Purpose

Add the first serious prototype milestone for Dronez:

- modular UI
- offline samples
- Pattern Engine v1
- PatternPanel
- keep Electron compatibility
- avoid premature JUCE rewrite

## Context

Dronez is an ambient drone performance instrument. Current prototype uses Svelte/Vite/Tone.js with Electron direction already present.

The current branch is:

```text
feature/experimental
```

Current issues:
- `src/App.svelte` is too large.
- `src/audio/DroneEngine.js` is becoming too broad.
- samples are loaded from remote GitHub raw URLs.
- no Pattern Engine exists yet.

## Product Direction

Dronez should support:

```text
sustained drone bed
+
melodic repeating patterns
+
rhythmic chop/gate
+
bloom into atmospheric wash
```

The sound should feel cinematic and organic, inspired by Ólafur Arnalds-style drone/pulse writing. Do not turn this into a generic EDM drum machine.

## Scope

### 1. Refactor UI

Split current UI into components under:

```text
src/components/
```

Suggested components:

```text
Transport.svelte
PresetSelector.svelte
NoteGrid.svelte
FxRack.svelte
ChopPanel.svelte
CrescendoPanel.svelte
PatternPanel.svelte
```

Keep behavior equivalent where possible.

### 2. Offline Samples

Add:

```text
src/audio/sampleManifest.js
public/samples/cello/README.md
```

Update `DroneEngine.js` so cello samples load from local/public sample paths, not remote GitHub URLs.

Use this starter manifest shape:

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

If actual MP3 files are not present, document expected files.

### 3. Pattern Engine v1

Add:

```text
src/audio/PatternEngine.js
src/audio/patternPresets.js
```

Pattern Engine should support:
- start/stop
- root note input
- pattern preset selection
- pattern volume
- rate/speed multiplier
- humanize amount
- bloom amount
- relative intervals
- rhythm values
- velocity
- octave offsets
- optional probability

Suggested pattern presets:
- `pulse-root-fifth`
- `slow-triplet`
- `dark-minor-cell`
- `rising-octaves`
- `random-ghosts`

Pattern definitions should be data-driven.

Example shape:

```js
export const patternPresets = {
  "pulse-root-fifth": {
    name: "Pulse Root/Fifth",
    steps: [
      { interval: 0, octave: 0, time: "0:0:0", duration: "8n", velocity: 0.6 },
      { interval: 7, octave: 0, time: "0:1:0", duration: "8n", velocity: 0.45 }
    ]
  }
};
```

Exact implementation can vary if Tone.js requires a better shape.

### 4. PatternPanel UI

Add UI controls for:
- pattern on/off
- pattern preset
- rate/speed
- humanize
- pattern volume
- bloom amount

The UI should feel performable, not like a DAW preferences screen.

### 5. Chop Target Preparation

Current chop exists for drone path.

Add UI/state concept for chop target:

```text
Drone
Pattern
Both
```

If full implementation is too risky in this task, implement only safe behavior and document limitation clearly.

## Constraints

- Do not rewrite the whole app.
- Do not remove Electron compatibility.
- Do not start the JUCE rewrite.
- Do not add heavy state management.
- Do not add AI/music generation.
- Do not add a DAW timeline.
- Do not add plugin hosting.
- Keep the renderer clean and portable.
- Do not directly use Electron APIs inside Svelte components.

## Validation

Run:

```powershell
npm install
npm run build
```

Manual smoke test:

```powershell
npm run dev
```

Verify:
- app loads
- audio initializes
- drone starts/stops
- no console crash if samples are missing, or error is understandable
- PatternPanel renders
- pattern can start/stop when samples exist
- existing controls still work

## Completion Report

Report:
- files changed
- behavior added
- validation results
- known limitations
- recommended next task
