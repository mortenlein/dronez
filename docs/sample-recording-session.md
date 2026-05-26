# Dronez — Sample Recording Session Checklist

**Task:** `dronez-sample-recording-session`  
**Goal:** Replace the five placeholder `.gitkeep` note folders with real cello
sustain recordings — 3–4 variations per note — so the drone cloud engine has
distinct source material per voice.

---

## Why this matters

The async drone cloud (`dronez-juce-drone-cloud-v1`) constantly spawns
overlapping voices.  With only one sample per note, even with random detune,
start offsets, and long crossfades, a careful listener can identify the bow
attack and loop texture.  With 3–4 distinct takes per note the timbral identity
of any single voice is dissolved into the wash.

**Code cannot fix short, recognisable source material.**

---

## Target folder structure

Place recorded files here (relative to repo root):

```
public/samples/cello/
  C2/
    var1.wav   (or var1.mp3)
    var2.wav
    var3.wav
    var4.wav   ← optional; engine supports up to 8
  G2/
    var1.wav
    var2.wav
    var3.wav
  C3/
    var1.wav
    var2.wav
    var3.wav
  G3/
    var1.wav
    var2.wav
    var3.wav
  C4/
    var1.wav
    var2.wav
    var3.wav
  C2.mp3       ← existing flat fallback (do NOT remove)
  G2.mp3
  C3.mp3
  G3.mp3
  C4.mp3
```

Each subdirectory already contains a `.gitkeep`.  Add the new files alongside
it; the `.gitkeep` is harmless and can stay.

---

## Naming convention

| File        | Role                     |
|-------------|--------------------------|
| `var1.wav`  | Take 1 — reference sustain |
| `var2.wav`  | Take 2 — varied character  |
| `var3.wav`  | Take 3 — varied character  |
| `var4.wav`  | Take 4 — optional fourth   |

- Names are sorted alphabetically before loading; `var1 < var2 < var3` ordering is reliable.
- `.wav` (24-bit, 44100 Hz) is preferred.  `.mp3` (320 kbps) is also accepted.
- Do not mix `.wav` and `.mp3` within one note folder — pick one format per note and stay consistent.
- The engine detects `*.mp3` files only in subdirectories.  If using WAV, the
  `loadCelloSamples()` call must also search `*.wav`; verify after placing files
  (see `scripts/check-sample-pack.ps1`).

> **Note:** The JUCE audio format manager decodes both WAV and MP3.
> The web/Tone.js engine uses the flat MP3 fallback files, not the subdir variations.
> Subdir variations are consumed by the JUCE standalone app and VST3 plugin only.

---

## Notes to record

| Note | MIDI | Approximate pitch        | Comment                      |
|------|------|--------------------------|------------------------------|
| C2   | 36   | 65 Hz — very low cello C | Open C string, most resonant |
| G2   | 43   | 98 Hz — low cello G      | Open G string                |
| C3   | 48   | 131 Hz — mid cello C     | Natural fingering on C string |
| G3   | 55   | 196 Hz — mid cello G     | Natural fingering on G string |
| C4   | 60   | 262 Hz — high cello C    | Upper register; bright character |

All five slots must be recorded for a consistent timbre across the full drone
range.  The engine maps every MIDI pitch to the nearest of these five.

---

## Recording guidance

### Duration
- **Target: 10–20 seconds of usable sustain per take.**
- Longer is better — the engine uses random start offsets (0–90 % of buffer),
  so more duration = more variation even within one take.
- 30 seconds is acceptable; anything beyond that is diminishing returns.
- Do not pad with silence at the end.

### Bow attack
- **Soft bow attack — no percussive transient at the onset.**
- Begin the bow motion before striking the string; glide into the note.
- The hard transient of a normal orchestral attack is very recognisable and will
  be heard each time a new cloud voice spawns.

### Sustain character
- **Even, consistent bow pressure** throughout the sustain.
- Avoid prominent vibrato; the engine adds pitch LFO independently.
  A minimal natural vibrato (unavoidable on long sustains) is fine.
- Avoid bow re-starts mid-take; manage bow speed and contact to sustain
  continuously, or if a re-start is unavoidable, make the join smooth.

### Dynamics
- Mezzo-piano to mezzo-forte — atmospheric, not concert-hall projected.
- Consistent level across all four takes for a note; the engine does not
  normalise per-variation automatically.

### Bow position variations (for the four takes per note)

| Take   | Bow position                  | Timbre character                         |
|--------|-------------------------------|------------------------------------------|
| var1   | Normal position (sul ordinario) | Reference, balanced tone                |
| var2   | Slightly slower bow, less pressure | Breathier, airier — less "present" |
| var3   | Sul tasto (near fingerboard)  | Darker, hollower, more air than fundamental |
| var4   | Sul ponticello (near bridge)  | Glassy, more overtones, slightly edgy   |

Small differences in bow speed, contact point, and pressure create timbral
diversity that the drone cloud then shuffles between voices.

### Vibrato
- **Minimal vibrato for var1 and var2.**
- A very slight natural swell on var3/var4 is acceptable.
- Avoid fast wide vibrato — it makes voices recognisable as "that take with the
  obvious wobble."

### Room / environment
- **Dry recording preferred.**
- A treated room, dead bedroom, or vocal booth is ideal.
- The drone engine adds its own reverb (REVERB slider in the plugin).
  Baked-in room reverb layers on top and thickens mud; it cannot be removed.
- If only a live room is available: position closer to the microphone, use a
  directional mic, and keep room reflections low in the mix.
- Do NOT record in a cathedral, large hall, or church and then expect the
  plugin reverb to be additive — it will be too dense.

### Normalization
- Normalize all takes to **−3 dBFS peak** before export.
- The engine plays variation voices at the same gain; mismatched levels create
  audible loudness jumps between cloud voices.
- Use the same normalization target for every file in the session.

### Export settings
| Setting | Recommended | Acceptable |
|---------|-------------|------------|
| Format | WAV | MP3 |
| Bit depth | 24-bit | 16-bit |
| Sample rate | 44100 Hz | 48000 Hz |
| Channels | Mono | Stereo |
| MP3 bitrate | — | 320 kbps |

Mono is preferred — the plugin processes dry samples; stereo doubles file size
for no practical benefit in the drone engine context.

---

## Recording session checklist

### Before the session
- [ ] Instrument in tune (tune to reference A=440 Hz)
- [ ] Bow rosin applied
- [ ] Recording interface and DAW session set up
- [ ] Gain staging checked — no clipping on the loudest expected note
- [ ] Room quiet — phones off, HVAC isolated if possible
- [ ] Reference file ready (play existing C2.mp3 flat file to match attack and dynamics)

### Per note (repeat for C2, G2, C3, G3, C4)
- [ ] Note is clearly in tune
- [ ] var1 — take recorded, reviewed: ≥ 10 s, soft attack, even sustain
- [ ] var2 — take recorded, reviewed: ≥ 10 s, breathier character
- [ ] var3 — take recorded, reviewed: ≥ 10 s, sul tasto
- [ ] var4 — take recorded, reviewed: ≥ 10 s, sul ponticello (optional but recommended)
- [ ] Levels consistent across all takes for this note (±2 dB before normalization)
- [ ] No noticeable extraneous noise (chair squeak, breath, finger slide)

### Post-session processing
- [ ] Trim silence from beginning (before bow contact)
- [ ] Trim silence / decay from end if > 2 s of natural fade
- [ ] Normalize all files to −3 dBFS peak
- [ ] Export to target format (WAV 24-bit 44100 Hz recommended)

### File placement
- [ ] C2/var1.wav … C2/var4.wav placed in `public/samples/cello/C2/`
- [ ] G2/var1.wav … G2/var3.wav placed in `public/samples/cello/G2/`
- [ ] C3/var1.wav … C3/var3.wav placed in `public/samples/cello/C3/`
- [ ] G3/var1.wav … G3/var3.wav placed in `public/samples/cello/G3/`
- [ ] C4/var1.wav … C4/var3.wav placed in `public/samples/cello/C4/`
- [ ] Run `scripts/check-sample-pack.ps1` — all notes green
- [ ] Build and install VST3: `.\build_windows.ps1` then `.\install_vst3.ps1`
- [ ] Listen in REAPER: drone cloud with REVERB=0.40, BLOOM=0 — confirm no obvious timbral repetition

---

## Minimum viable result

The most important improvement, in order:

1. **C3** — mid cello C is the most-played drone note; fix this first.
2. **G3** — played second-most often.
3. **C2, G2, C4** — fill out the full range.

Even 2 variations per note (var1 + var2) will produce a noticeable reduction
in sample identity compared to the current single-take fallback.

---

## What will NOT change

- The flat `C2.mp3`–`C4.mp3` files are left in place as fallbacks.
- The web/Svelte app (Tone.js) uses the flat files and is unaffected.
- No DSP changes are needed; the engine already picks random variations.
- No code changes are needed to enable this — the infrastructure is in place.

---

## Validation after import

```powershell
# From repo root
scripts\check-sample-pack.ps1
```

Expected output when session is complete:

```
Dronez — Sample Pack Readiness Check
=====================================
C2   3 variations   OK   (var1.wav 4.2 MB, var2.wav 3.9 MB, var3.wav 4.5 MB)
G2   3 variations   OK   ...
C3   4 variations   OK   ...
G3   3 variations   OK   ...
C4   3 variations   OK   ...

All 5 notes have variations. Ready for drone cloud recording session.
```

Then build and install:

```powershell
cd native\juce-processor
.\build_windows.ps1
.\install_vst3.ps1
```

---

## Related files

| File | Role |
|------|------|
| `public/samples/cello/README.md` | Detailed sample layout and format reference |
| `scripts/check-sample-pack.ps1` | Automated readiness check |
| `native/juce-processor/README.md` | JUCE processor build and install instructions |
| `docs/daw-play-test-checklist.md` | Manual DAW test after sample update |
