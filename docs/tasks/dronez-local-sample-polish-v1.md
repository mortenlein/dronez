# Task: dronez-local-sample-polish-v1

## Purpose

Make the app actually playable without manual setup.

- Download the 5 cello MP3 files into `public/samples/cello/`
- Add graceful degraded-mode UI when samples fail to load
- Improve the loading/error feedback so failure is obvious, not silent

## Context

`dronez-pattern-engine-v1` set up the offline sample manifest and pointed
DroneEngine + PatternEngine at `/samples/cello/`.  The files themselves are
not yet present.  Currently a missing sample produces a silent Tone.js 404
in the console while the UI spins on "LOADING SAMPLES…" forever.

## Scope

### 1. Download Samples

Fetch the 5 files from the tonejs-instruments open collection and place them
under `public/samples/cello/`:

```
C2.mp3  G2.mp3  C3.mp3  G3.mp3  C4.mp3
```

Source:
```
https://raw.githubusercontent.com/nbrosowsky/tonejs-instruments/master/samples/cello/
```

### 2. Graceful Degraded UI

If DroneEngine.start() returns false (sampler load failed):
- Show a clear, non-alert error message in the UI
- Let the user retry
- Do not replace the alert() with nothing — silent failure is worse

If samples load but playback never becomes ready (> 15 s timeout):
- Surface a "samples not found" hint rather than infinite spinner

### 3. PatternEngine error handling

PatternEngine.initSampler() currently fires and forgets.  If the sampler
fails to load, `isPatternReady` stays false — that's OK for v1.  No changes
needed unless the loading poll in App.svelte loops forever (cap it).

## Constraints

- Do not remove Electron compatibility.
- Do not add a CDN fallback — offline first is the goal.
- Do not change the sample manifest shape.
- Keep the retry path simple (re-click INITIALIZE AUDIO).

## Validation

```powershell
npm install
npm run build
```

Manual smoke test:
```powershell
npm run dev
```

Verify:
- INITIALIZE AUDIO click loads samples (< 5 s on fast connection)
- Drone starts and produces cello sound
- Pattern starts and produces cello pulses
- If samples are deleted, error message is clear and not a JS alert

## Completion Report

Report:
- files changed
- behaviour added
- validation results
- known limitations
- recommended next task
