# Claude Prompt — Dronez Pattern Engine v1

You are working in my GitHub project:

https://github.com/mortenlein/dronez

Branch:

```text
feature/experimental
```

## Context

Dronez is an experimental ambient performance instrument built with Svelte, Vite, Electron direction, Tone.js and cello samples.

Current prototype has most logic inside:

```text
src/App.svelte
src/audio/DroneEngine.js
```

I want to evolve it into a proper multi-platform ambient instrument inspired by Ólafur Arnalds: sustained cello drones, chopped rhythmic/melodic patterns, bloom into reverb wash, and offline sample playback.

## Primary Goals

1. Refactor the app so it is no longer one huge `App.svelte`.
2. Add offline/local sample support.
3. Add Pattern Engine v1 for rhythmic/melodic repeating structures.
4. Keep Electron compatibility.
5. Do not start a JUCE rewrite yet.
6. Keep renderer architecture web-clean and portable.

## Important Product Direction

Dronez should support:

- sustained drone bed
- melodic repeating patterns
- chopping/gating of drone, pattern, or both
- bloom behavior: rhythmic material gradually dissolves into atmospheric wash
- humanized timing and velocity so patterns do not feel robotic
- Ólafur-style pulse/drone feel, not EDM drum machine behavior

## Architecture Requirements

- Split UI into components under `src/components/`.
- Keep audio logic under `src/audio/`.
- Avoid large god files.
- Preserve existing functionality unless impossible.
- Keep changes incremental and testable.
- Prefer plain Svelte state for now unless a store is clearly useful.
- Do not directly couple Svelte components to Electron APIs.
- Do not invent a complex framework.

## Suggested Structure

```text
src/
  App.svelte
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

Move away from loading samples from raw GitHub URLs.

Add a local sample manifest:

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

Make sample paths work in:
- Vite dev
- Vite build
- Electron packaged renderer if possible

If actual samples are not available in the repo, add the structure and code expecting them, plus a README placeholder.

## Pattern Engine v1

Create:

```text
src/audio/PatternEngine.js
src/audio/patternPresets.js
```

Use Tone.js transport-compatible timing.

Support pattern presets such as:

- `pulse-root-fifth`
- `slow-triplet`
- `dark-minor-cell`
- `rising-octaves`
- `random-ghosts`

Each pattern should define:
- intervals relative to root note
- rhythm values
- velocity
- octave offsets
- optional probability

Add controls for:
- enable/disable pattern
- pattern preset
- rate/speed
- humanize amount
- pattern volume
- bloom amount

Route pattern audio through the existing atmospheric FX path if practical.

Do not break existing drone playback.

## Chop Behavior

Current chop exists for the drone path.

Extend conceptually so the UI supports target selection:
- Drone
- Pattern
- Both

If full implementation is risky in one task, add the UI/state and implement only safe parts. Clearly document what remains.

## Deliverables

1. Refactored Svelte component structure.
2. Local sample loading support.
3. PatternEngine v1.
4. PatternPanel UI.
5. Minimal documentation in README.md explaining:
   - how to run
   - where samples live
   - what pattern mode does
   - future platform direction: Electron prototype now, JUCE later
6. Keep the app runnable with:

```powershell
npm install
npm run dev
npm run build
```

## Validation

Run:

```powershell
npm install
npm run build
```

Fix any Svelte/Vite build errors.

Report changed files and known limitations.

## Hard Constraints

- Do not rewrite the whole app from scratch.
- Do not remove Electron compatibility.
- Do not start the JUCE rewrite.
- Do not add heavy state management.
- Do not make it look like a generic synth.
- Preserve the ambient performance identity.
