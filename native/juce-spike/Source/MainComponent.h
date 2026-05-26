/**
 * MainComponent.h — Dronez JUCE spike audio/UI component.
 *
 * Proves three core Dronez concepts in native JUCE:
 *
 *   1. Drone voice     — sustained sine oscillator (root + fifth + octave)
 *   2. Pattern voice   — periodic rhythmic trigger cell (root, 5th, oct, 5th)
 *   3. Bloom           — dsp::Reverb wet level controlled by a slider;
 *                        also fades pattern gain to "dissolve" rhythm into wash
 *
 * MIDI note-on changes the root note in real time.
 *
 * Deliberately minimal:
 *   - No sample loading (sine oscillators only for the spike)
 *   - No scene system
 *   - No chop engine
 *   - No visual polish
 *   - Single file for easy review
 *
 * Audio thread / UI thread communication:
 *   - bloomAmount and pendingMidiNote are std::atomic
 *   - Only the audio thread calls setParameters() on the reverb
 *   - Only the audio thread writes to oscillator state
 *
 * JUCE migration notes embedded as comments throughout.
 */

#pragma once
#include <JuceHeader.h>

class MainComponent  : public juce::AudioAppComponent,
                       private juce::MidiInputCallback,
                       private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    // ── AudioAppComponent ─────────────────────────────────────────────────
    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& buffer) override;
    void releaseResources() override;

    // ── Component ─────────────────────────────────────────────────────────
    void paint   (juce::Graphics& g) override;
    void resized () override;

private:
    // ── MidiInputCallback ─────────────────────────────────────────────────
    void handleIncomingMidiMessage (juce::MidiInput*        source,
                                    const juce::MidiMessage& message) override;

    // ── Timer (low-rate UI refresh from audio state) ──────────────────────
    void timerCallback() override;

    // ── Audio state (audio-thread only unless noted) ──────────────────────

    double currentSampleRate = 44100.0;
    double rootFrequency     = 98.0;       // G2 ≈ 98 Hz default

    // Drone: 3 oscillators — root / fifth / octave
    // Phase advances independently; wrap at 1.0 to avoid drift.
    double dronePhase [3]  = { 0.0, 0.0, 0.0 };
    double droneFreqs [3]  = { 98.0, 147.0, 196.0 };
    float  droneAmps  [3]  = { 0.28f, 0.14f, 0.10f };

    // Pattern: 4-note repeating cell (root, fifth, octave, fifth)
    // JUCE migration: replace with a juce::MidiMessageSequence driven by Transport.
    static constexpr int PATTERN_INTERVALS[4] = { 0, 7, 12, 7 };

    int    patternStep            = 0;
    int    samplesUntilNextStep   = 0;
    int    patternIntervalSamples = 22050;  // set in prepareToPlay

    double patternPhase           = 0.0;
    double patternFrequency       = 98.0;
    int    patternNoteSamples     = 0;      // remaining samples for current note
    float  patternGainSmooth      = 1.0f;  // smoothed for zipper-free bloom fade

    // Bloom: reverb wet + pattern gain reduction
    // atomicBloom written from UI thread, read + applied in audio thread.
    std::atomic<float> atomicBloom { 0.0f };
    float bloomSmooth = 0.0f;             // one-pole smoothed in audio thread

    // Reverb — juce::dsp::Reverb wraps JUCE's classic Schroeder/Moorer design.
    // Note: juce::dsp::Reverb is NOT a template class (unlike dsp::Gain<float>).
    // JUCE migration: keep as-is for native audio; same API in standalone app.
    juce::dsp::Reverb reverb;

    // Pre-allocated mono work buffer — never allocate in getNextAudioBlock.
    juce::AudioBuffer<float> monoBuffer;

    // Pending MIDI note (−1 = none). Written by MIDI thread, read by audio thread.
    std::atomic<int> pendingMidiNote { -1 };

    // ── MIDI device ───────────────────────────────────────────────────────
    std::unique_ptr<juce::MidiInput> midiInput;
    juce::String activeMidiDeviceName { "(none)" };

    void openFirstMidiInput();

    // ── UI ────────────────────────────────────────────────────────────────
    juce::TextButton playButton  { "START DRONE" };
    juce::Slider     bloomSlider;
    juce::Label      bloomLabel  { {}, "BLOOM" };
    juce::Label      rootLabel   { {}, "ROOT NOTE" };
    juce::Label      statusLabel;

    bool isPlaying = false;

    void updateRootFromMidi (int midiNote);
    void updateStatusLabel();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
