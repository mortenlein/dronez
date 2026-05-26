/**
 * PluginProcessor.h — Dronez AudioProcessor
 *
 * dronez-juce-sampler-sustain-v1 upgrade:
 *   - juce::SamplerVoice (single-shot) replaced by LoopingSamplerVoice
 *   - LoopingSamplerVoice loops the cello sample continuously with a linear
 *     crossfade at the loop boundary — drone sustains indefinitely
 *   - Everything else unchanged: SamplerSound, sample loading, MIDI, bloom
 *
 * dronez-juce-midi-polish-v1 upgrade:
 *   - Voices: 4 → 8  (prevents voice stealing / hard-cut during rapid MIDI)
 *   - allNotesOff now uses tail-off (true) on stop transition
 *   - masterGainSmooth: per-block gain ramp on start/stop — no edge click
 *   - samplerMidi promoted to member — no heap alloc in processBlock
 *   - reverb.setParameters guarded by lastWetLevel — skipped when stable
 *
 * dronez-juce-pattern-engine-v1 upgrade:
 *   - Pattern ON/OFF controlled by patternEnabled atomic bool (UI thread → processBlock)
 *   - Pattern volume controlled by "patternVol" APVTS float parameter (automatable)
 *   - patternGainSmooth now encodes both vol and bloom:
 *       target = patternVol × (1 – bloom × 0.8)   → bloom dissolves pattern naturally
 *   - Pattern timing/phase always runs internally; muted when OFF for clean re-entry
 *   - No heap allocation added; no new per-sample branches beyond existing pattern loop
 *
 * dronez-juce-living-drone-v1 upgrade:
 *   - Three sampler layers (root / fifth / sub-octave) share the same loaded sounds
 *     (ref-counted) — no duplicate memory.  Each layer has its own Synthesiser so
 *     independent MIDI routing and rendering are straightforward.
 *   - Per-block LFO (< 0.05 Hz each) with staggered phases gives each layer a slow
 *     independent amplitude swell — the drone breathes rather than sustains flat.
 *   - Start offsets (0 / 33% / 67% of source buffer) stagger the loop crossfade
 *     boundaries across layers, eliminating the "all layers glitch at the same time"
 *     perception.
 *   - Per-layer ADSR: root 50 ms / fifth 250 ms / sub 400 ms attack — the drone
 *     swells in from the root outward, giving a natural orchestral breath.
 *   - All additions are audio-thread-safe: no heap alloc in processBlock, no locks,
 *     new MidiBuffer members are pre-allocated (stabilise after a few blocks).
 *
 * dronez-juce-drone-wash-controls-v1 upgrade:
 *   User feedback:
 *     - Bloom was acting as the only reverb control — misleading name.
 *     - Fifths/octave harmonics were not audible enough vs root.
 *     - Pattern volume was silenced by bloom (80% reduction at bloom=1).
 *     - Sub-octave (−12) sounds muddy/indistinct; replaced by octave (+12).
 *   Fixes:
 *     - Added "reverb" APVTS param (0–1, default 0.70): explicit reverb/wash control.
 *       Reverb wet = reverbSmooth × 0.85 + bloomSmooth × 0.10
 *       Reverb dry = 1.0 − reverbSmooth × 0.55 − bloomSmooth × 0.15
 *     - BLOOM is now a performance macro: pushes +0.10 wet, -0.15 dry on top of REVERB.
 *       BLOOM no longer determines base reverb level; REVERB does.
 *     - Sub-octave (−12) replaced by octave (+12): root + fifth + octave stack.
 *       Octave layer is clearly audible and musically consonant.
 *     - Root gain 0.26→0.22, fifth 0.20→0.24, octave 0.22 — harmonics more prominent.
 *     - Pattern gain reduction from bloom: 80% → 20% — volume authority restored to slider.
 *     - Respawn jitter ±30% → ±50%; hold time randomised ±25% — less sample identity.
 *
 * dronez-juce-mangle-engine-v1 upgrade:
 *   Adds a controlled MANGLE layer that fragments, destabilises, and rhythmically
 *   damages the sound while preserving the drone bed as home base.
 *   Three behaviors:
 *     1. Ghost hits:   samplerMangle (4 voices) spawns short-lived voices at
 *        pitches drawn from an expanding harmonic pool (fifth/oct/root at low
 *        mangle; minor-third/sus4/wider at high).  Sparse → dense with amount.
 *     2. Pattern chop: mangleChopGate silences the pattern oscillator rhythmically
 *        for 50–300 ms windows.  Activates above MANGLE=0.30.
 *     3. Harmonic pool: 8-entry pool { +7, +12, 0, +5, +3, +14, +19, -5 };
 *        pool access size expands from 3 (consonant) to 8 (full damage) with mangle.
 *   All new state is audio-thread-local.  No heap allocation in processBlock.
 *
 * Audio signal graph:
 *
 *   samplerRoot  (root note,     8 voices) ─┐
 *   samplerFifth (+7 semitones,  6 voices) ─┤ × per-layer LFO gain
 *   samplerOct   (+12 semitones, 6 voices) ─┤
 *   samplerMangle (ghost hits,   4 voices) ─┤ (ghost-ADSR, rand harmonic pool)
 *   Pattern sine × mangleChopGate          ─┤
 *                                           └──► mono buf ──► dsp::Reverb (REVERB+BLOOM) ──► stereo × masterGainSmooth
 *
 * Thread model:
 *   UI thread  ── isPlaying        (atomic bool)  ──►  processBlock
 *   UI thread  ── patternEnabled   (atomic bool)  ──►  processBlock
 *   APVTS      ── reverb param     (atomic float) ──►  processBlock   (thread-safe)
 *   APVTS      ── bloom param      (atomic float) ──►  processBlock   (thread-safe)
 *   APVTS      ── patternVol param (atomic float) ──►  processBlock   (thread-safe)
 *   APVTS      ── mangle param     (atomic float) ──►  processBlock   (thread-safe)
 *   MIDI       arrives inside processBlock on the audio thread
 */

#pragma once
#include <JuceHeader.h>
#include "LoopingSamplerVoice.h"

class DronezProcessor  : public juce::AudioProcessor
{
public:
    DronezProcessor();
    ~DronezProcessor() override;

    // ── AudioProcessor ────────────────────────────────────────────────────────
    void prepareToPlay  (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;

    // Bus layout: 0 inputs, stereo output only
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    // Float processing — primary audio callback
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // Double-precision not needed; returning false prevents the host requesting it
    bool supportsDoublePrecisionProcessing() const override { return false; }

    // ── Editor ────────────────────────────────────────────────────────────────
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // ── Plugin metadata ───────────────────────────────────────────────────────
    const juce::String getName() const override { return JucePlugin_Name; }
    bool   acceptsMidi()      const override { return true;  }
    bool   producesMidi()     const override { return false; }
    bool   isMidiEffect()     const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    // ── Programs (single preset — APVTS handles preset data) ──────────────────
    int  getNumPrograms()                             override { return 1; }
    int  getCurrentProgram()                          override { return 0; }
    void setCurrentProgram (int)                      override {}
    const juce::String getProgramName (int)           override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    // ── Preset persistence ────────────────────────────────────────────────────
    void getStateInformation (juce::MemoryBlock& dest) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ── Public state (editor reads/writes these) ──────────────────────────────

    // Play toggle — written by editor (UI thread), read by processBlock (audio thread)
    std::atomic<bool> isPlaying { false };

    // Pattern ON/OFF — written by editor (UI thread), read by processBlock (audio thread).
    // Pattern timing/phase continues internally when OFF; the gain envelope smoothly
    // drops to 0 via patternGainSmooth so re-enable lands at the next beat cleanly.
    std::atomic<bool> patternEnabled { false };

    // Read-only accessor for the editor's status label.
    // rootFrequency is an audio-thread double; reading it at 4 Hz from the UI
    // thread on x86-64 is safe in practice (aligned 8-byte reads are atomic on
    // Intel/AMD).  We don't need std::atomic<double> for a display read.
    double getRootFrequency() const noexcept { return rootFrequency; }

    // Whether the sampler loaded at least one cello sample.
    // Readable from the UI thread for informational display only.
    bool isSamplerReady() const noexcept { return samplerReady; }

    // Returns a one-line hint for the editor to display when samples are missing.
    // Lists the AppData path the user should populate, or the env var name.
    // Safe to call from the UI thread.
    static juce::String getSamplesMissingHint()
    {
        const auto envVal = juce::SystemStats::getEnvironmentVariable (
                                "DRONEZ_SAMPLE_DIR", {});
        if (envVal.isNotEmpty())
            return "DRONEZ_SAMPLE_DIR is set but path is invalid:\n" + envVal;

        const auto appDataPath = juce::File::getSpecialLocation (
                                     juce::File::userApplicationDataDirectory)
                                     .getChildFile ("Dronez/samples/cello")
                                     .getFullPathName();
        return "Copy .mp3s to:\n" + appDataPath
             + "\nor set env: DRONEZ_SAMPLE_DIR=<folder>";
    }

    // Parameter tree — reverb + bloom + patternVol + mangle
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Read-only accessor: lets the editor display mangle level in the status line.
    // mangleSmooth is audio-thread only; reading at 4 Hz from the UI thread is safe
    // on x86-64 (aligned float loads are atomic on Intel/AMD).
    float getMangleAmount() const noexcept { return mangleSmooth; }

private:
    // ── Helpers ───────────────────────────────────────────────────────────────
    static double midiNoteToHz (int note) noexcept;
    void applyMidiNote (int note) noexcept;

    // Walks up the directory tree from the executable to find public/samples/cello.
    // Returns an invalid File if not found.
    static juce::File findSamplesDir();

    // Loads all available cello samples into the sampler.
    // Supports two layouts (auto-detected, both can coexist):
    //   Flat:      samplesDir/C2.mp3, G2.mp3, ...     (legacy, 1 variation/note)
    //   Variation: samplesDir/C2/var1.mp3, var2.mp3   (up to kMaxVariations each)
    // Called once from the constructor (before audio starts).
    void loadCelloSamples();

    // Maps a MIDI note number to the note-slot index used by variationSounds[].
    // Slots: 0=C2 (0–39), 1=G2 (40–45), 2=C3 (46–51), 3=G3 (52–57), 4=C4 (58+)
    static int getNoteSlot (int midiNote) noexcept;

    // ── Sample variation storage (dronez-sample-pack-v1) ─────────────────────
    // For each of the 5 note slots, up to kMaxVariations sounds can be loaded.
    // variationSounds[slot][i] holds raw pointers to DronezSamplerSound objects
    // owned (ref-counted) by the Synthesiser — pointers remain valid for the
    // processor's lifetime.  Written once before audio starts; read-only on the
    // audio thread — no locking required.
    //
    // spawnLayerVoice() picks a random index from [0, variationCount[slot]) and
    // calls setNextSoundOverride() on all voices before firing the note-on, so
    // the spawned voice plays a different sample variation each time.
    static constexpr int kNumNoteSlots  = 5;
    static constexpr int kMaxVariations = 8;
    DronezSamplerSound*  variationSounds[kNumNoteSlots][kMaxVariations] {};  // null-init
    int                  variationCount[kNumNoteSlots]                  {};  // zero-init

    // ── Audio-thread state (processBlock only) ────────────────────────────────

    double currentSampleRate = 44100.0;
    double rootFrequency     = 98.0;    // G2 default (~MIDI 43)

    // ── Sampler layers — root / perfect-fifth / octave ───────────────────────
    // All three share the same DronezSamplerSounds (ref-counted) loaded once;
    // no duplicate audio data in memory.  Separate Synthesisers are needed so
    // each layer can receive its own transposed MIDI and be rendered independently
    // before mixing with per-layer LFO gains.
    // Harmonic stack: root + perfect fifth (+7) + octave (+12) — consonant and clear.
    // Sub-octave (−12) was replaced by octave (+12): the sub was muddy and
    // indistinct; the octave is bright, audible, and musically complementary.
    juce::AudioFormatManager formatManager;
    juce::Synthesiser         samplerRoot;    // root note       — 8 voices
    juce::Synthesiser         samplerFifth;   // root + 7 semi   — 6 voices
    juce::Synthesiser         samplerOct;     // root + 12 semi  — 6 voices
    bool                      samplerReady    = false;  // true if ≥1 sample loaded
    int                       currentMidiNote  = 43;    // G2  — audio thread only
    int                       currentMidiFifth = 50;    // D3  — root + 7
    int                       currentMidiOct   = 55;    // G3  — root + 12
    bool                      wasPlaying      = false;  // previous-block play state

    // ── Pattern: 4-step cell {root, 5th, oct, 5th} ───────────────────────────
    static constexpr int PATTERN_INTERVALS[4] = { 0, 7, 12, 7 };

    int    patternStep            = 0;
    int    samplesUntilNextStep   = 0;
    int    patternIntervalSamples = 22050;
    double patternPhase           = 0.0;
    double patternFrequency       = 98.0;
    int    patternNoteSamples     = 0;
    // Smoothed gain for the pattern oscillator.
    // Target = patternVol × (1 – bloomSmooth × 0.8) when pattern is ON, 0 when OFF.
    // IIR tau = 0.995 → ~4 ms fade, click-free ON/OFF transitions.
    float  patternGainSmooth      = 0.0f;

    // ── Reverb + Bloom ────────────────────────────────────────────────────────
    // reverbParam: explicit reverb/wash level (0–1, default 0.70).
    //   wet = reverbSmooth × 0.85 + bloomSmooth × 0.10
    //   dry = 1.0 − reverbSmooth × 0.55 − bloomSmooth × 0.15
    // bloomParam: performance macro — pushes extra wash and backs off dry.
    //   At bloom=0: reverb is fully controlled by reverbParam.
    //   At bloom=1: adds ~0.10 to wet, reduces dry by ~0.15.
    // APVTS gives us thread-safe atomic float pointers directly.
    std::atomic<float>* reverbParam    = nullptr;  // set in constructor
    std::atomic<float>* bloomParam     = nullptr;  // set in constructor

    // ── Pattern volume ────────────────────────────────────────────────────────
    // APVTS float, range 0–1, default 0.65.
    // Bloom only reduces pattern by at most 20% (was 80%) — volume authority
    // is restored to the pattern volume slider.
    std::atomic<float>* patternVolParam = nullptr;  // set in constructor
    float               reverbSmooth = 0.0f;
    float               bloomSmooth  = 0.0f;

    // ── Mangle engine (dronez-juce-mangle-engine-v1) ─────────────────────────
    // MANGLE (0–1): controlled musical destruction on top of the drone bed.
    // Three behaviors driven by a single amount parameter:
    //
    //  1. Ghost hits — samplerMangle spawns short-lived voices at pitches from
    //     kManglePool.  Interval: 15 s (mangle=0) → 0.4 s (mangle=1); pool
    //     access size expands from 3 (consonant: fifth/oct/root) to 5 (adds
    //     sus4/minor-third) to 8 (full damage) as mangle rises.
    //
    //  2. Pattern chop — mangleChopGate gates the pattern oscillator output.
    //     Below mangle 0.30: gate always open.  Above: alternates closed
    //     (50–300 ms) / open (300–2000 ms), both scaled by mangle level.
    //     Per-sample IIR smoothed so the gate sounds like a crisp chop, not a click.
    //
    //  3. Harmonic pool — kManglePool[8] lists semitone offsets from the root.
    //     Ghost pitches are drawn from the first poolSize entries (3/5/8 by level).
    //
    // All state is audio-thread-local.  No heap allocation in processBlock.
    // No locks — mangleParam is an APVTS atomic float*.

    std::atomic<float>* mangleParam    = nullptr;   // set in constructor
    float               mangleSmooth   = 0.0f;      // IIR-smoothed MANGLE amount

    // Ghost layer — 4 short-lived voices for harmonic-pool hits
    juce::Synthesiser   samplerMangle;
    juce::MidiBuffer    samplerMangleMidi;
    int                 mangleGhostTimer = 0;        // samples until next ghost roll

    // Pattern chop gate: 1.0 = open (normal), 0.0 = muted
    // mangleChopGate      — block-level target (toggled by state machine)
    // mangleChopGateSmooth — per-sample IIR result applied to pattern output
    float               mangleChopGate       = 1.0f;
    float               mangleChopGateSmooth = 1.0f;
    int                 mangleChopTimer      = 0;    // samples until next gate toggle

    // Harmonic pool: semitone offsets from root MIDI note.
    // Order: most→least consonant.  Pool of first 3/5/8 entries used by mangle level.
    //   { +7=5th, +12=oct, 0=root, +5=sus4, +3=m3, +14=oct+M2, +19=oct+5th, -5=4th↓ }
    static constexpr int kManglePool[]   = { 7, 12, 0, 5, 3, 14, 19, -5 };
    static constexpr int kManglePoolSize = 8;

    // Spawns one ghost voice into samplerMangle at a harmonically-chosen pitch.
    // Called from processBlock (audio thread only).  No heap allocation.
    void spawnMangleGhost (int rootMidiNote) noexcept;

    // ── Reverb ────────────────────────────────────────────────────────────────
    juce::dsp::Reverb reverb;

    // ── Work buffers ──────────────────────────────────────────────────────────
    // monoBuffer   — final mono mix (root rendered first, layers added in)
    // monoLayerBuf — reused temp for fifth/octave renders before mixing
    // Both are pre-allocated in prepareToPlay; never allocate in processBlock.
    juce::AudioBuffer<float> monoBuffer;
    juce::AudioBuffer<float> monoLayerBuf;

    // ── MIDI staging buffers ──────────────────────────────────────────────────
    // Pre-allocated members — avoids per-block MidiBuffer heap alloc.
    // samplerMidi      : root layer (start-transition: carries live events + auto note-on)
    // samplerFifthMidi : fifth layer (start-transition + live-MIDI transpose path)
    // samplerOctMidi   : octave layer (same)
    // All stabilise their internal allocation after a few blocks of MIDI events.
    juce::MidiBuffer samplerMidi;
    juce::MidiBuffer samplerFifthMidi;
    juce::MidiBuffer samplerOctMidi;

    // ── Layer LFO — slow amplitude movement per drone layer ───────────────────
    // Phases are staggered 0 / 1/3 / 2/3 so peaks never coincide.
    // Rates chosen to be mutually incommensurable (no common period) so the
    // combined pattern never repeats within a typical session.
    // Updated once per block — inaudible inaccuracy at < 0.05 Hz.
    double lfoPhaseRoot = 0.00;    // root   LFO  — period ≈ 32 s
    double lfoPhaseF5th = 0.33;    // fifth  LFO  — period ≈ 23 s
    double lfoPhaseOct  = 0.67;    // octave LFO  — period ≈ 37 s

    static constexpr double kLfoRateRoot = 0.031;  // Hz
    static constexpr double kLfoRateF5th = 0.043;  // Hz
    static constexpr double kLfoRateOct  = 0.027;  // Hz

    // ── Drone cloud: asynchronous voice cycling (dronez-juce-drone-cloud-v1) ──
    // Instead of one immortal looping voice per layer (which made the sample's
    // loop period audible), each layer continuously spawns short-lived voices
    // that fade in, hold, fade out and self-clear.  New voices spawn before old
    // ones finish, so the layer is always a moving overlap of several voices —
    // no single loop cycle or restart point is ever heard end-to-end.
    //
    // Each spawn gets: a randomised start offset, a small random detune, a
    // randomised gain (via velocity) and a jittered respawn interval.  The three
    // layers use mutually-incommensurate base intervals so their respawns never
    // line up.  Countdowns are in samples, decremented per block on the audio
    // thread.  juce::Random::nextFloat does not allocate.
    juce::Random rng;
    int respawnRoot  = 0;   // samples until next root   voice spawn
    int respawnFifth = 0;   // samples until next fifth  voice spawn
    int respawnOct   = 0;   // samples until next octave voice spawn

    // Per-layer voice-cycling shape (seconds).  attack+hold+release defines a
    // voice's lifetime; the spawn interval is shorter so voices overlap.
    struct LayerCloud
    {
        float baseInterval;   // mean seconds between spawns
        float attack;         // fade-in
        float hold;           // sustain at full before release
        float release;        // fade-out tail
        float maxDetuneCents; // ± random detune per voice
        float minGain, maxGain; // random per-voice velocity/gain range
    };
    static constexpr LayerCloud kCloudRoot  { 3.7f, 2.5f, 3.5f, 5.0f, 4.0f, 0.75f, 1.0f };
    static constexpr LayerCloud kCloudFifth { 4.3f, 3.5f, 4.0f, 6.0f, 5.0f, 0.65f, 0.95f };
    static constexpr LayerCloud kCloudOct   { 5.1f, 4.5f, 4.5f, 7.0f, 6.0f, 0.65f, 0.95f };

    // Spawns one voice into a layer: sets per-voice offset/detune/ADSR/lifetime
    // on all voices (consumed by whichever voice startNote()s), then queues a
    // note-on into `midi` at sample 0.  Returns the samples until the next spawn
    // (base interval ± jitter).  No heap allocation.
    int spawnLayerVoice (juce::Synthesiser& synth, juce::MidiBuffer& midi,
                         int midiNote, const LayerCloud& cfg);

    // ── Start/stop gain ramp ──────────────────────────────────────────────────
    // Smoothly ramps 0→1 on play-start and 1→0 on stop.
    // Applied to the final output via applyGainRamp so no edge click occurs.
    float masterGainSmooth = 0.0f;

    // ── Reverb parameter guard ────────────────────────────────────────────────
    // Last wet level passed to reverb.setParameters.  setParameters recalculates
    // filter coefficients — calling it every block when reverb/bloom are stable
    // wastes CPU.  Updated only when the new value differs by > 0.001.
    float lastWetLevel = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DronezProcessor)
};
