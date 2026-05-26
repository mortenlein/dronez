# Dronez — Cello Sample Pack

## Current samples

Five single-note MP3 recordings covering the cello range (C2–C4):

| File     | MIDI | Note range played by |
|----------|------|---------------------|
| C2.mp3   | 36   | MIDI 0–39           |
| G2.mp3   | 43   | MIDI 40–45          |
| C3.mp3   | 48   | MIDI 46–51          |
| G3.mp3   | 55   | MIDI 52–57          |
| C4.mp3   | 60   | MIDI 58–127         |

Source: [tonejs-instruments](https://github.com/nbrosowsky/tonejs-instruments) (MIT-compatible).

---

## Sample variation layout (dronez-sample-pack-v1)

The plugin supports multiple variations per note.  Place MP3 files in
note subdirectories to enable random round-robin selection:

```
public/samples/cello/
  C2/
    var1.mp3       ← variation 1 (e.g. take 1)
    var2.mp3       ← variation 2 (e.g. take 2)
    var3.mp3       ← optional; up to 8 variations
  G2/
    var1.mp3
    var2.mp3
  C3/
    var1.mp3
    var2.mp3
  G3/
    var1.mp3
    var2.mp3
  C4/
    var1.mp3
    var2.mp3
  C2.mp3           ← flat fallback (used if C2/ subdir is absent or empty)
  G2.mp3           ← flat fallback
  ...
```

**Priority:** if a note subdirectory exists and contains `*.mp3` files, those
are used.  Otherwise the flat `NoteName.mp3` file is the fallback.
Both layouts can coexist.

**Naming:** any `*.mp3` filenames work inside a subdirectory.  Files are
sorted alphabetically before loading, so `var1 < var2 < var3` ordering is
reliable.  Recommended: `var1.mp3`, `var2.mp3`, etc.

**How variation selection works:**

Each time the drone cloud spawns a new voice (roughly every 3–5 seconds per
layer), it picks a random variation from the available set for that note slot.
Overlapping voices playing different sample variations are harder to lock onto
as a single repeating identity.  With 2–4 variations per note the effect is
substantial.

---

## Recommended sample recording approach

To maximise timbral variation and reduce recognisable identity:

### Essential characteristics

| Property | Target |
|---|---|
| Duration | 10–20 seconds sustained per note — longer is better |
| Attack | Soft bow attack, no percussive transient at the start |
| Sustain character | Gentle, even bow pressure — avoid prominent vibrato pulses |
| End | Fade out naturally; no hard stop needed |
| Dynamics | Mezzo-forte to pianissimo — atmospheric, not concert-hall loud |
| Recording environment | Dry room or lightly treated; reverb is added by the plugin |

### Variation strategy

For each note record **3–4 separate takes with slightly different character**:

- `var1.mp3` — standard even sustain, moderate bow pressure
- `var2.mp3` — slightly slower bow, breathier tone, marginally flatter
- `var3.mp3` — sul tasto (bowing near the fingerboard) — darker, airier
- `var4.mp3` — sul ponticello (bowing near the bridge) — glassy, more overtones

Small variations in bow speed, contact point, and pressure create enough
timbral difference to prevent listener lock-on, even when processed through
the drone cloud engine.

### Why short/identical samples fail

The current C2–C4 samples are 3–6 second single takes.  Even with async
voice cycling, random start offsets, and 372 ms crossfades, a careful
listener can identify the characteristic bow texture and loop point.
The plugin's DSP can mask this at moderate–high reverb levels but cannot
eliminate it at low reverb.

**Code cannot fix source material that is too short or too distinctive.**

With 10+ second takes and 3+ variations per note, the drone cloud reaches
the point where no single sample identity is audible in normal use.

### Format

- Format: MP3 (320 kbps) or WAV (24-bit, 44100 Hz)
- The plugin's audio format manager decodes both.
- WAV has no transcoding artifacts; preferred if disk space allows.
- File size per sample: ~4–8 MB for a 10-second WAV; ~500 KB for MP3.

### Notes to record

Record all five slots for a consistent timbre:

| Note | MIDI | Approx pitch |
|------|------|--------------|
| C2   | 36   | 65 Hz — very low cello C |
| G2   | 43   | 98 Hz — low cello G      |
| C3   | 48   | 131 Hz — mid cello C     |
| G3   | 55   | 196 Hz — mid cello G     |
| C4   | 60   | 262 Hz — high cello C    |

---

## Download existing samples

```powershell
$base = "https://raw.githubusercontent.com/nbrosowsky/tonejs-instruments/master/samples/cello"
foreach ($note in @("C2","G2","C3","G3","C4")) {
  Invoke-WebRequest "$base/$note.mp3" -OutFile "$note.mp3"
}
```

Or with curl:

```sh
BASE="https://raw.githubusercontent.com/nbrosowsky/tonejs-instruments/master/samples/cello"
for NOTE in C2 G2 C3 G3 C4; do
  curl -L "$BASE/$NOTE.mp3" -o "$NOTE.mp3"
done
```

## Runtime behaviour without samples

- `loadCelloSamples()` checks both layouts silently.
- Missing slots are skipped with a debug log message.
- The plugin initialises correctly; notes with no loaded sample are silent.
- No crash on missing or empty directories.
- At least one sample from any slot is sufficient for `samplerReady = true`.
