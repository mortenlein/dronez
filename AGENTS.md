# AGENTS.md — Dronez

## Project Identity

Dronez is a focused ambient performance instrument.

It is not a DAW, not a plugin host, not a modular synth ecosystem, and not an AI composition platform.

The core product idea:

> Dronez = ambient drone bed + chopped rhythmic/melodic patterns + bloom into cinematic wash.

The sound direction is inspired by Ólafur Arnalds-style evolving drones, chopped melodic pulses, bowed/plucked cello fragments, and atmospheric reverb-heavy performance textures.

## Current Technical Context

Current branch: `feature/experimental`

Current stack:
- Svelte
- Vite
- Electron direction already present
- Tone.js
- Cello sample playback
- Main current files:
  - `src/App.svelte`
  - `src/audio/DroneEngine.js`

Current issues:
- `App.svelte` is too large and mixes UI, state, timing, keyboard handling, and styling.
- `DroneEngine.js` is becoming a god-class.
- Samples should be offline/local, not loaded from remote GitHub URLs.
- Need Pattern Engine v1 for rhythmic/melodic repeating structures.
- Need to keep a clear future path toward JUCE/native audio without overbuilding now.

## Hard Scope Rules

Do not turn Dronez into:
- a full DAW
- a plugin host
- a full modular synth
- an AI music generator
- a cloud/music collaboration platform
- a generic sample library app

Keep v1 brutally focused.

## Roadmap Discipline

Dronez has only three major stages:

1. Prototype
   - Electron/Svelte/Tone.js
   - Discover workflow and sound identity

2. Native Audio Core
   - JUCE standalone app
   - Low-latency audio, MIDI, local samples, performance stability

3. Plugin
   - VST3/AU
   - Ableton integration, tempo sync, automation

Do not create a never-ending roadmap.

## Coding Principles

- Keep changes small and reviewable.
- Preserve existing behavior unless the task explicitly changes it.
- Prefer readable code over clever abstractions.
- Avoid framework churn.
- Do not add heavy state management unless clearly needed.
- Do not directly couple Svelte components to Electron APIs.
- Keep renderer app clean and portable.
- Keep audio logic under `src/audio/`.
- Keep UI under `src/components/`.
- Keep sample metadata/config separate from engine code.
- Document every new runtime assumption.

## Audio Principles

The app should feel like an instrument, not a settings panel.

Priority:
1. Stable audio.
2. Inspiring performance workflow.
3. Low friction controls.
4. Clear sound identity.
5. Future migration path to native/JUCE.

Tone.js is acceptable for the prototype. Do not prematurely rewrite to JUCE.

However, avoid designing the audio model in a way that cannot later map to native concepts:
- voices
- patterns
- gates
- envelopes
- FX chain
- presets/scenes
- transport
- MIDI mappings

## UI Principles

UI should support live performance:
- clear transport
- obvious active state
- fast note/preset access
- no tiny DAW-like clutter
- pattern/chop/bloom controls should be immediate
- avoid generic synth panel aesthetics

## Validation

For normal tasks, run:

```powershell
npm install
npm run build
```

If the task affects runtime behavior, also run:

```powershell
npm run dev
```

and manually verify:
- audio initializes
- local samples load
- drone starts/stops
- pattern starts/stops
- no runaway audio after stop
- no console errors

## Expected Task Handoff Format

Each completed task should report:
- files changed
- behavior added/changed
- validation run
- known limitations
- recommended next task

## Current Priority

The next useful implementation slice is:

`dronez-pattern-engine-v1`

Goal:
- modularize current app
- add offline sample structure
- add PatternEngine v1
- add PatternPanel
- keep Electron compatibility
- avoid JUCE rewrite for now
