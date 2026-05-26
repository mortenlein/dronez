# Dronez Sample Recording Guide

## Purpose

Dronez works best when its source material behaves like slow-moving fuel for a
drone cloud, not like a recognizable solo cello sample being looped. The current
3-6 second cello samples prove the engine path, but they are too short and too
identifiable for exposed cinematic drones.

This guide defines the source-material strategy for the next sample pack: longer
sustains, several restrained variations per note, and recordings that stay useful
when layered, stretched, offset, looped, and washed through reverb.

## Recommended Recording Characteristics

### Sustain Length

| Use | Minimum | Better | Ideal |
|---|---:|---:|---:|
| Prototype replacement | 10 seconds | 15-20 seconds | 30 seconds |
| Loopable drone bed | 12 seconds | 20-30 seconds | 45-60 seconds |
| Processed texture layer | 15 seconds | 30 seconds | 60-90 seconds |

Record more tail than seems necessary. Dronez can always trim, fade, or choose
shorter playback windows. It cannot invent a natural 30 second bow evolution
from a 4 second source without making the source identity obvious.

### Bow Attack

Record both soft and slightly firmer starts, but make the soft attack the default
for drones.

- Soft attack: slow bow contact, no accented transient, useful for cloud voices.
- Harder attack: gentle but audible onset, useful for pattern/chop material.
- Avoid scrape-heavy first contact unless it is intentionally tagged as texture.
- Leave 200-500 ms of pre-roll before the note when possible, then trim later.

For Dronez v1, prioritize soft attacks. Pattern material can use firmer attacks
later, but the drone bed should not announce every voice spawn.

### Vibrato

Record mostly non-vibrato or nearly non-vibrato sustains.

- No vibrato: best default for drone layers and pitch-stable octave/fifth beds.
- Slow narrow vibrato: useful as a secondary variation, not the main sample.
- Wide expressive vibrato: avoid for core drone material; it becomes a repeating
  fingerprint quickly.
- If vibrato is recorded, keep it inconsistent and human, not periodic.

### Mono vs Stereo

Record mono close mic as the required baseline. Stereo is valuable, but it should
not be the only source.

- Mono close mic: easiest to pitch, loop, pan, layer, and later port to JUCE.
- Stereo room pair: useful for an optional cinematic layer or baked texture pack.
- Mid-side or spaced pair: useful only if phase is checked before release.
- Do not bake wide stereo into every core sample. Width should remain a Dronez
  performance/FX decision where possible.

Recommended capture:

```text
required: mono close mic
optional: stereo room pair
optional: processed stereo print
```

### Room Tone

Capture 60 seconds of room tone for every session setup.

Use it for:
- noise profiling during cleanup
- checking whether quiet sustains have HVAC/computer noise
- creating believable tails for processed offline renders
- validating that loop regions do not jump in ambience

The room should be quiet but not surgically dead. A small treated room is safer
than a resonant living room. Strong room modes, chair squeaks, and HVAC hiss will
become very audible when Dronez stacks several async voices.

### Dry vs Wet Recording

Record dry or lightly natural. Add reverb inside Dronez or as a separate
processed derivative.

- Dry master: required.
- Light room tone: acceptable if stable and quiet.
- Wet print: optional bonus, never the only version.
- Long shimmer/reverb baked into source: avoid for core samples.

The engine already has wash/bloom behavior. If the sample is already swimming in
reverb, Dronez loses control over bloom, density, stereo width, and stop behavior.

## Recommended Variation Strategy

### Round-Robin Count

For each sampled note slot:

| Tier | Variations per note | Use |
|---|---:|---|
| Minimum viable | 3 | Enough to reduce obvious repetition |
| Recommended v1 | 4-6 | Strong balance of realism and recording effort |
| Ideal future | 8 | Better for exposed sparse drones and long sessions |

The variations should be similar enough to feel like one instrument, but different
enough that the cloud does not keep revealing the same bow grain.

### Per-Note Coverage

Keep the current five-note layout for the first improved pack:

| Slot | Pitch | Role |
|---|---|---|
| `C2` | low C | fundamental/sub drone |
| `G2` | low G | fifth/low support |
| `C3` | middle C | core playable center |
| `G3` | middle G | fifth/upper support |
| `C4` | upper C | airy upper layer |

Recommended v1 target:

```text
5 note slots x 4 variations x 20 seconds = 20 core files
```

Ideal future target:

```text
5 note slots x 8 variations x 30-60 seconds = 40 core files
```

Do not expand chromatically yet unless the engine needs it. Better drone source
material at fewer pitches is more valuable than many mediocre short samples.

### Loop Region Guidance

For each file, mark or document a loopable sustain region even if the current
engine does not use explicit loop metadata yet.

Practical targets:
- Avoid the first 1.0-2.0 seconds for loop starts; attacks are too identifiable.
- Avoid the final 1.0-3.0 seconds; bow changes and release motion are unstable.
- Choose loop regions at least 6 seconds long, preferably 10-20 seconds.
- Crossfade loop points over 200-1000 ms depending on motion.
- Reject loops with repeating vibrato cycles, bow bumps, or room-noise jumps.

If exporting WAV, keep a simple sidecar note for loop candidates:

```text
cellodrone_C2_soft_rr01.wav
loop_start_ms=2200
loop_end_ms=17800
```

### Naming Conventions

Use names that encode musical role and recording character without becoming
verbose.

Recommended source layout:

```text
samples/cello-drone-v1/
  C2/
    cellodrone_C2_soft_nv_rr01.wav
    cellodrone_C2_soft_nv_rr02.wav
    cellodrone_C2_tasto_nv_rr03.wav
    cellodrone_C2_air_nv_rr04.wav
  G2/
    cellodrone_G2_soft_nv_rr01.wav
```

Token meanings:

| Token | Meaning |
|---|---|
| `cellodrone` | pack/instrument family |
| `C2` | sampled pitch |
| `soft`, `firm` | attack type |
| `nv`, `slowvib` | vibrato character |
| `tasto`, `pont`, `air` | color/technique |
| `rr01` | round-robin variation |

Keep final runtime names compatible with the current folder strategy if needed:

```text
public/samples/cello/C2/var1.mp3
public/samples/cello/C2/var2.mp3
```

But keep the richer original WAV names in a source archive so the pack remains
maintainable.

## Drone-Specific Sound Design Guidance

### Avoid Recognizable Loop Identity

The enemy is not repetition by itself. The enemy is a listener recognizing the
same bow wobble, scrape, vibrato pulse, room chirp, or loop seam.

Use these tactics:
- Record longer takes before trying any DSP trick.
- Use multiple takes, not copies with different EQ.
- Randomize start positions only inside stable sustain regions.
- Layer low-level variations instead of making one loud sample carry the drone.
- Remove strong one-off events such as chair noise, bow knocks, or coughs.
- Prefer slow timbral drift over obvious phrase-like movement.

### Layered Recording Approaches

Create three families of source material:

| Layer | Recording style | Engine use |
|---|---|---|
| Core | dry, mono, non-vibrato sustain | primary pitched drone |
| Air | soft sul tasto/noise-rich sustain | ghost layer, bloom layer |
| Edge | light sul ponticello or harmonic color | grit, tension, high wash |

The core layer should sound good dry. The air and edge layers can be quieter and
more textural. They do not need to work as solo cello performances.

### Ensemble-Style Ideas

Dronez can suggest an ensemble without recording an ensemble.

Practical options:
- Record the same note 4-8 times with small seating/mic/player-position changes.
- Detune copies offline by tiny amounts only after real variations exist.
- Pan different takes subtly left/right when making optional stereo derivatives.
- Record octave doubles as separate performances, not pitch-shifted duplicates.
- Record cello plus viola/bowed guitar/e-bow as future texture packs, but keep
  cello as the first identity.

If real ensemble access becomes possible, record unison and octave sustains with
players instructed to avoid synchronized vibrato. Slightly independent bow motion
is more useful than a polished orchestral sustain.

### Octave and Fifth Texture Recording

Dronez is built around root, fifth, octave, and bloom behavior, so record material
that supports those intervals directly.

Useful takes:
- `C2 + C3` octave double, separate players or overdubbed passes.
- `C2 + G2` low fifth, very soft and stable.
- `C3 + G3` open fifth, airier and more cinematic.
- `C2 + G2 + C3` root/fifth/octave bed, recorded as a texture print.
- Harmonic octave shimmer, quiet and non-melodic.

Keep these as optional texture layers, not replacements for single-note samples.
Single-note sources keep the instrument playable and portable.

### Atmospheric Processing

Process copies, not masters.

Recommended processing chain for derived textures:

```text
cleanup -> gentle EQ -> light compression if needed -> render dry master
dry master -> time/pitch experiments -> reverb/delay/granular -> texture print
```

Good processing choices:
- high-pass below unusable rumble, usually 30-50 Hz for low cello
- narrow cuts for room resonances only when they stack badly
- very gentle tape/saturation for density
- convolution reverb for cinematic spaces
- algorithmic shimmer as a low-level secondary layer
- Paulstretch or granular stretching for separate pads, not core pitch samples

Avoid:
- heavy chorus baked into core sources
- tempo-synced delays in source material
- aggressive denoise artifacts
- huge stereo widening on every sample
- normalizing every file to identical loudness without listening in layers

## Research References

These references are useful less as products to copy and more as evidence of
what works in cinematic ambient sample design.

- [Spitfire Audio - Olafur Arnalds Chamber Evolutions](https://www.spitfireaudio.com/olafur-arnalds-chamber-evolutions) frames evolving strings as long notes that change over time and loop back smoothly. The important lesson for Dronez is that sustained notes can be the composition engine when their internal motion is recorded well.
- [Spitfire Audio - Olafur Arnalds Stratus](https://www.spitfireaudio.com/products/olafur-arnalds-stratus) combines organic performance with polyrhythmic patterns and atmospheric clouds. Dronez should borrow the performance idea, not the exact sonic fingerprint.
- [Spitfire Audio Chamber Evolutions manual](https://d1t3zg51rvnesz.cloudfront.net/p/files/product-manuals/3757/1625668370/Olafur%20Arnalds%20Chamber%20Evolutions%20-%20User%20Manual.pdf) lists ensemble sections and range-aware evolutions, which supports keeping Dronez samples organized by playable range and texture role.
- [Fracture Sounds Blueprint: Textural Cello](https://fracturesounds.com/product/blueprint-textural-cello/) is a useful reference for intimate cello textures, long articulations, and processed atmosphere built from a narrow source identity.
- [Versilian Studios VSCO 2 Community Edition](https://versilian-studios.com/vsco-community/) is CC0/public-domain orchestral source material and a practical reference for open sample-pack structure.
- [University of Iowa Musical Instrument Samples](https://theremin.music.uiowa.edu/MIS.html) provides dry, controlled instrument recordings. The anechoic approach is not the Dronez target sound, but it is useful as clean raw material for processing.
- [Freesound](https://freesound.org/) can provide CC0 texture experiments, but each file must be license-checked and auditioned for stolen or unsuitable material before use.

## Practical Recording Plan

### Minimal Viable Session

Goal: replace the current short samples with usable drone material in one focused
session.

Record:
- notes: `C2`, `G2`, `C3`, `G3`, `C4`
- variations: 4 per note
- duration: 20 seconds per take
- attack: 3 soft non-vibrato takes, 1 slightly airier sul tasto take
- mic: mono close mic
- room tone: 60 seconds

Session checklist:

```text
1. Tune carefully, then keep checking between notes.
2. Record 60 seconds room tone.
3. For each note, record rr01-rr04 as separate performances.
4. Leave pre-roll and natural decay; do not punch in too tightly.
5. Mark noisy takes immediately.
6. Export 24-bit WAV masters.
7. Create MP3 runtime copies only if needed for current prototype size.
```

Expected output:

```text
20 WAV masters
20 runtime copies if needed
1 room-tone file
1 notes file with mic, room, player, date, tuning, and known issues
```

This is enough to hear whether the JUCE async cloud feels like an instrument
instead of a loop masker.

### Ideal Future Session

Goal: build a source pack that supports Dronez through the native standalone and
early plugin stages.

Record:
- 5 core notes, 8 round robins each, 30-60 seconds per take
- mono close mic plus stereo room pair
- non-vibrato core sustains
- sul tasto air layer
- light sul ponticello edge layer
- octave/fifth texture prints
- a small set of plucked/bowed attacks for future Pattern Engine material

Do not record a huge chromatic library yet. Dronez needs a distinctive drone
palette, not a general cello instrument.

### Free/Cheap Tools

Recording and editing:
- [REAPER](https://www.reaper.fm/): inexpensive, excellent for recording, batch
  rendering, fades, regions, and sample editing.
- [Audacity](https://www.audacityteam.org/): free editor for trimming, fades, and
  quick cleanup.
- [Ocenaudio](https://www.ocenaudio.com/): simple destructive editing and visual
  inspection.

Looping and sample prep:
- [Sforzando](https://www.plogue.com/products/sforzando.html): free SFZ player
  for testing mapped samples.
- [Sfizz](https://sfz.tools/sfizz/): open-source SFZ player useful for portable
  mapping tests.
- [SoX](https://sox.sourceforge.net/): command-line conversion and batch checks.

Processing:
- [Valhalla Supermassive](https://valhalladsp.com/shop/reverb/valhalla-supermassive/):
  free delay/reverb for big ambient derivatives.
- [PaulXStretch](https://sonosaurus.com/paulxstretch/): free extreme stretching
  for separate texture prints.
- [MeldaProduction MFreeFXBundle](https://www.meldaproduction.com/MFreeFXBundle):
  free EQ, compression, and utility processors.
- [Kilohearts Essentials](https://kilohearts.com/products/kilohearts_essentials):
  free basic effects for creative derivatives.

### Post-Processing Suggestions

For each raw take:

```text
1. Trim obvious handling noise, but keep natural pre-roll.
2. Apply short fade-in only if the attack click needs help.
3. Remove DC offset if present.
4. High-pass only enough to remove rumble.
5. De-click manually where needed.
6. Avoid aggressive broadband denoise unless the take is otherwise unusable.
7. Loudness-match by ear inside layered playback, not by peak alone.
8. Export dry WAV master.
9. Export runtime format from the dry master.
```

For derived long textures from existing material:
- stretch current samples 4x-12x with PaulXStretch for pad layers only
- reverse a copy and crossfade it under the forward sustain
- layer C/G/octave samples quietly and render a texture print
- use convolution or Supermassive to create a long bloom layer
- filter out obvious attack identity before stretching
- never treat these derivatives as replacements for new long recordings

## Implementation Notes For Dronez

- Keep core samples under a versioned local sample pack folder.
- Keep a source archive of WAV masters even if runtime uses MP3.
- Store license, performer, mic, processing, and session notes with the pack.
- Keep single-note samples separate from texture prints.
- Treat processed textures as optional layers/presets, not the default instrument.
- Do not design the engine around one commercial library's behavior.

## Recommended Next Task

Create a `sample-pack-v2` folder convention and manifest that can describe:

- note slot
- file path
- variation number
- attack type
- vibrato type
- color/technique
- optional loop start/end metadata
- source license/session notes

That gives the current JUCE engine better material immediately while keeping a
clean path toward native sample-pack loading later.
