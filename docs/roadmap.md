# Dronez Roadmap

## Roadmap Rule

This roadmap is intentionally short.

Dronez should not become a never-ending platform project.

## Stage 1 — Prototype

### Goal

Find the sound, workflow, and live performance identity using the existing Electron/Svelte/Tone.js prototype.

### Done When

- App is modularized into components.
- Samples are offline/local.
- Drone engine remains stable.
- Pattern Engine v1 exists.
- Chop target concept exists.
- Bloom behavior exists in basic form.
- App feels inspiring to play.
- `npm run build` passes.

### Explicitly Not Included

- JUCE rewrite
- VST/AU plugin
- full MIDI mapping system
- full DAW timeline
- plugin hosting
- cloud features
- AI generation

## Stage 2 — Native Audio Core

### Goal

Rebuild the proven Dronez instrument model as a JUCE standalone app for low-latency performance.

### Done When

- JUCE standalone app plays the core Dronez instrument.
- Local sample playback works.
- Low-latency backend works on Windows/macOS.
- MIDI input works.
- Pattern/chop/bloom concepts are ported.
- Presets/scenes are supported.
- CPU use is acceptable.

### Explicitly Not Included

- Full plugin version
- Advanced sample editor
- DAW replacement behavior
- complex modulation matrix

## Stage 3 — DAW Plugin

### Goal

Run Dronez inside Ableton Live and other DAWs.

### Done When

- VST3 builds and loads.
- AU builds if macOS target is active.
- Tempo sync works.
- Parameters are automatable.
- Presets load/save.
- Plugin is stable under normal DAW use.

### Explicitly Not Included

- Plugin hosting
- audio recording suite
- commercial marketplace
- cloud preset sync

## Current Next Task

`dronez-pattern-engine-v1`

This should complete the first serious prototype milestone.
