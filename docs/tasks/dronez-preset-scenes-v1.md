# Task: dronez-preset-scenes-v1

## Purpose

Make Dronez reusable as a performance instrument by adding scenes:
save and recall full performance state in one click.

Without scenes, every session starts from scratch. The player cannot build a
set of sounds, return to a favourite starting point, or jump between moods
during a live performance.

## Context

Completed so far:
- dronez-pattern-engine-v1 — modular UI, PatternEngine, offline samples
- dronez-local-sample-polish-v1 — samples present, graceful error UI
- dronez-bloom-performance-v1 — unified bloom gesture across both engines

Current performance state lives in:
- App.svelte — note, octave, drone preset, harmonics, ghosts, wash, grit, bloom
- FxRack.svelte (local) — phaser, bitcrusher, pingpong
- PatternPanel.svelte (local) — pattern preset, volume, rate, humanize

## Scope

### 1. Scene data shape

```js
{
  id: string | number,   // 'factory-N' for built-ins, Date.now() for user saves
  factory: boolean,      // factory scenes cannot be deleted
  name: string,
  note: string,          // 'G'
  octave: number,        // 2
  dronePreset: string,   // 'lush'
  harmonics: boolean,
  ghosts: boolean,
  wash: number,          // 0–1
  grit: number,          // 0–1
  bloom: number,         // 0–1
  fx: {
    phaserWet, bitCrusherBits, bitCrusherWet,
    pingPongDelayTime, pingPongFeedback, pingPongWet
  },
  pattern: {
    preset, volume, rate, humanize
  }
}
```

### 2. New files

```
src/lib/sceneStorage.js    — localStorage read/write (no Electron API)
src/audio/scenePresets.js  — 5 factory scenes as plain data
src/components/ScenePanel.svelte — scene browser UI
```

### 3. Factory scenes (5)

| Name          | Mood                             |
|---------------|----------------------------------|
| ARCTIC DUSK   | Gentle lush ambient, slow triplet |
| DARK ORBIT    | Subterranean menace, bit-crushed |
| CATHEDRAL     | Cinematic space phaser sweep      |
| PULSE FIELD   | Rhythmic bright with echo trails |
| DISSOLUTION   | Maximum bloom atmospheric wash   |

### 4. Component changes

**FxRack.svelte** — add `getState()` / `setState()` exported functions.
**PatternPanel.svelte** — add `getState()` / `setState()` exported functions.

### 5. App.svelte changes

- Import ScenePanel
- Bind ref to PatternPanel (`bind:this`)
- Add `captureScene()` and `applyScene(scene)` functions
- Place ScenePanel as full-width bar above the two-column controls

### 6. Scene recall behaviour

- Smooth parameter transitions where possible (FX ramps)
- If drone is playing, note/harmonic changes restart it immediately (same as manual note change)
- Pattern playing state is NOT changed by recall — parameters update silently

### 7. Save flow

- SAVE SCENE button → shows inline name input (no browser prompt())
- Default name "Scene N"
- User can edit name, then confirm
- Saves to localStorage
- Shows immediately in scene list

### 8. Delete

- User scenes have a small × button (visible on hover)
- Factory scenes: no delete

## Constraints

- Do not add a cloud sync or export feature.
- Do not add a file system dialog (Electron bridge not needed yet).
- Do not add undo/redo.
- localStorage is fine for v1 — works in Vite dev, build, and Electron renderer.
- Keep changes small and reviewable.
- Do not rewrite any engine.

## Validation

```powershell
npm install
npm run build
```

Manual smoke test (`npm run dev`):
- INITIALIZE AUDIO + start drone
- Recall a factory scene — parameters update
- Save current state as "My Test"
- Recall "My Test" — correct values restored
- Delete "My Test" — removed from list
- Reload page — user scene survives (localStorage)
- Factory scenes cannot be deleted

## Completion Report

Report: files changed, behaviour added, validation, known limitations, next task.
