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
 *   - reverb.setParameters guarded by lastBloomWet — skipped when stable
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
 * Audio signal graph:
 *
 *   samplerRoot  (root note,   8 voices) ─┐
 *   samplerFifth (+7 semitones, 2 voices) ─┤ × per-layer LFO gain
 *   samplerSub   (−12 semitones, 2 voices) ┤
 *   Pattern sine (gated by patternEnabled) ├──► mono work buf ──► dsp::Reverb ──► stereo out × masterGainSmooth
 *                                          ┘
 *
 * Thread model:
 *   UI thread  ── isPlaying     (atomic bool)  ──►  processBlock
 *   UI thread  ── patternEnabled (atomic bool) ──►  processBlock
 *   APVTS      ── bloom param    (atomic float) ──►  processBlock   (thread-safe)
 *   APVTS      ── patternVol param (atomic float) ──►  processBlock (thread-safe)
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

    // Parameter tree — bloom + patternVol
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    // ── Helpers ───────────────────────────────────────────────────────────────
    static double midiNoteToHz (int note) noexcept;
    void applyMidiNote (int note) noexcept;

    // Walks up the directory tree from the executable to find public/samples/cello.
    // Returns an invalid File if not found.
    static juce::File findSamplesDir();

    // Loads all available cello samples into the sampler.
    // Called once from the constructor (before audio starts).
    void loadCelloSamples();

    // ── Audio-thread state (processBlock only) ────────────────────────────────

    double currentSampleRate = 44100.0;
    double rootFrequency     = 98.0;    // G2 default (~MIDI 43)

    // ── Sampler layers — root / perfect-fifth / sub-octave ───────────────────
    // All three share the same DronezSamplerSounds (ref-counted) loaded once;
    // no duplicate audio data in memory.  Separate Synthesisers are needed so
    // each layer can receive its own transposed MIDI and be rendered independently
    // before mixing with per-layer LFO gains.
    juce::AudioFormatManager formatManager;
    juce::Synthesiser         samplerRoot;    // root note      — 8 voices
    juce::Synthesiser         samplerFifth;   // root + 7 semi  — 2 voices
    juce::Synthesiser         samplerSub;     // root − 12 semi — 2 voices
    bool                      samplerReady    = false;  // true if ≥1 sample loaded
    int                       currentMidiNote  = 43;    // G2  — audio thread only
    int                       currentMidiFifth = 50;    // D3  — root + 7
    int                       currentMidiSub   = 31;    // G1  — root − 12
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

    // ── Bloom ─────────────────────────────────────────────────────────────────
    // APVTS gives us a thread-safe atomic float pointer directly.
    std::atomic<float>* bloomParam     = nullptr;  // set in constructor

    // ── Pattern volume ────────────────────────────────────────────────────────
    // APVTS float, range 0–1, default 0.65.  Combined with bloom in patternGainSmooth.
    std::atomic<float>* patternVolParam = nullptr;  // set in constructor
    float               bloomSmooth = 0.0f;

    // ── Reverb ────────────────────────────────────────────────────────────────
    juce::dsp::Reverb reverb;

    // ── Work buffers ──────────────────────────────────────────────────────────
    // monoBuffer   — final mono mix (root rendered first, layers added in)
    // monoLayerBuf — reused temp for fifth/sub renders before mixing
    // Both are pre-allocated in prepareToPlay; never allocate in processBlock.
    juce::AudioBuffer<float> monoBuffer;
    juce::AudioBuffer<float> monoLayerBuf;

    // ── MIDI staging buffers ──────────────────────────────────────────────────
    // Pre-allocated members — avoids per-block MidiBuffer heap alloc.
    // samplerMidi      : root layer (start-transition: carries live events + auto note-on)
    // samplerFifthMidi : fifth layer (start-transition + live-MIDI transpose path)
    // samplerSubMidi   : sub layer   (same)
    // All stabilise their internal allocation after a few blocks of MIDI events.
    juce::MidiBuffer samplerMidi;
    juce::MidiBuffer samplerFifthMidi;
    juce::MidiBuffer samplerSubMidi;

    // ── Layer LFO — slow amplitude movement per drone layer ───────────────────
    // Phases are staggered 0 / 1/3 / 2/3 so peaks never coincide.
    // Rates chosen to be mutually incommensurable (no common period) so the
    // combined pattern never repeats within a typical session.
    // Updated once per block — inaudible inaccuracy at < 0.05 Hz.
    double lfoPhaseRoot = 0.00;    // root  LFO  — period ≈ 32 s
    double lfoPhaseF5th = 0.33;    // fifth LFO  — period ≈ 23 s
    double lfoPhaseSubO = 0.67;    // sub   LFO  — period ≈ 37 s

    static constexpr double kLfoRateRoot = 0.031;  // Hz
    static constexpr double kLfoRateF5th = 0.043;  // Hz
    static constexpr double kLfoRateSubO = 0.027;  // Hz

    // ── Start/stop gain ramp ──────────────────────────────────────────────────
    // Smoothly ramps 0→1 on play-start and 1→0 on stop.
    // Applied to the final output via applyGainRamp so no edge click occurs.
    float masterGainSmooth = 0.0f;

    // ── Reverb parameter guard ────────────────────────────────────────────────
    // Last wet level passed to reverb.setParameters.  setParameters recalculates
    // filter coefficients — calling it every block when bloom is stable wastes
    // CPU.  Updated only when the new value differs by > 0.001.
    float lastBloomWet = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DronezProcessor)
};
