/**
 * MainComponent.cpp — Dronez JUCE spike implementation.
 *
 * Audio architecture:
 *
 *   ┌─ Drone (3 sine OSCs) ─┐
 *   │                        ├──► monoBuffer ──► dsp::Reverb ──► stereo out
 *   └─ Pattern (1 sine OSC) ─┘
 *
 * Bloom affects:
 *   - reverb.wetLevel  rises  (0 → 0.7  at bloom=1)
 *   - patternGain      falls  (1 → 0.2  at bloom=1)
 *
 * Both are smoothed with a one-pole filter to avoid zipper noise when the
 * slider moves. The smoothing coefficient τ gives ~30 ms time constant.
 */

#include "MainComponent.h"

// ── Helper ─────────────────────────────────────────────────────────────────

static double midiNoteToHz (int note) noexcept
{
    return 440.0 * std::pow (2.0, (note - 69) / 12.0);
}

static const char* noteNameFromMidi (int note) noexcept
{
    static const char* names[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    return names[note % 12];
}

// ── Construction ────────────────────────────────────────────────────────────

constexpr int MainComponent::PATTERN_INTERVALS[4];  // out-of-class definition (C++14 compat)

MainComponent::MainComponent()
{
    setSize (440, 300);

    // Play button
    addAndMakeVisible (playButton);
    playButton.setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff2c3e50));
    playButton.setColour (juce::TextButton::textColourOffId,  juce::Colours::white);
    playButton.onClick = [this]
    {
        isPlaying = !isPlaying;
        playButton.setButtonText (isPlaying ? "STOP DRONE" : "START DRONE");
        updateStatusLabel();
    };

    // Bloom slider + label
    addAndMakeVisible (bloomLabel);
    bloomLabel.setFont (juce::Font (11.0f, juce::Font::bold));
    bloomLabel.setColour (juce::Label::textColourId, juce::Colour (0xff95a5a6));
    bloomLabel.setJustificationType (juce::Justification::centred);

    addAndMakeVisible (bloomSlider);
    bloomSlider.setRange (0.0, 1.0);
    bloomSlider.setValue (0.0);
    bloomSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    bloomSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    bloomSlider.setColour (juce::Slider::thumbColourId,           juce::Colour (0xff8e44ad));
    bloomSlider.setColour (juce::Slider::trackColourId,           juce::Colour (0xff8e44ad).withAlpha (0.4f));
    bloomSlider.setColour (juce::Slider::backgroundColourId,      juce::Colour (0xff2c3e50).withAlpha (0.3f));
    bloomSlider.onValueChange = [this]
    {
        atomicBloom.store ((float) bloomSlider.getValue(), std::memory_order_relaxed);
    };

    // Status label
    addAndMakeVisible (statusLabel);
    statusLabel.setFont (juce::Font (11.0f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff95a5a6));
    statusLabel.setJustificationType (juce::Justification::centredLeft);

    // MIDI — open the first available input
    openFirstMidiInput();

    // Audio — 0 inputs, 2 stereo outputs
    // This shows the JUCE device manager dialog on first run if needed.
    setAudioChannels (0, 2);

    // Low-rate timer for status label refresh (no need to redraw every sample)
    startTimerHz (4);

    updateStatusLabel();
}

MainComponent::~MainComponent()
{
    stopTimer();
    shutdownAudio();
    if (midiInput != nullptr)
        midiInput->stop();
}

// ── AudioAppComponent ────────────────────────────────────────────────────────

void MainComponent::prepareToPlay (int samplesPerBlock, double sampleRate)
{
    currentSampleRate = sampleRate;

    // Drone frequencies from G2 root
    droneFreqs[0] = rootFrequency;
    droneFreqs[1] = rootFrequency * 1.5;   // perfect fifth
    droneFreqs[2] = rootFrequency * 2.0;   // octave

    // Pattern: retrigger every ~0.5 s
    patternIntervalSamples = (int) (sampleRate * 0.5);
    samplesUntilNextStep   = patternIntervalSamples;

    // Pre-allocate mono work buffer (never allocate in getNextAudioBlock)
    monoBuffer.setSize (1, samplesPerBlock, false, true, false);

    // Prepare reverb DSP
    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels      = 1;  // mono processing — copy to stereo at output
    reverb.prepare (spec);
    reverb.reset();

    juce::Reverb::Parameters rp;
    rp.roomSize   = 0.85f;
    rp.damping    = 0.3f;
    rp.wetLevel   = 0.0f;
    rp.dryLevel   = 1.0f;
    rp.width      = 0.8f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);

    bloomSmooth      = 0.0f;
    patternGainSmooth = 1.0f;
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& info)
{
    info.clearActiveBufferRegion();
    if (!isPlaying) return;

    const int numSamples  = info.numSamples;
    const int startSample = info.startSample;

    // Ensure work buffer is large enough (avoids realloc; setSize with
    // avoidReallocating=true is a no-op when already large enough)
    monoBuffer.setSize (1, numSamples, false, false, true);
    monoBuffer.clear();
    auto* mono = monoBuffer.getWritePointer (0);

    // ── Pull atomic state from UI thread ──────────────────────────────────

    // Bloom: one-pole smooth (~30 ms at 44100 Hz)
    // tau = 0.999 gives slower convergence; 0.99 is about 22 ms at 44100.
    const float bloomTarget = atomicBloom.load (std::memory_order_relaxed);
    const float tau         = 0.995f;

    // MIDI root note change (exchange resets pending to -1)
    const int pendingNote = pendingMidiNote.exchange (-1, std::memory_order_relaxed);
    if (pendingNote >= 0)
    {
        rootFrequency = midiNoteToHz (pendingNote);
        droneFreqs[0] = rootFrequency;
        droneFreqs[1] = rootFrequency * 1.5;
        droneFreqs[2] = rootFrequency * 2.0;
    }

    // ── Drone oscillators ─────────────────────────────────────────────────
    // Three sine waves: root, fifth, octave — sustained, always playing.
    // JUCE migration: replace with Sampler voice + AudioFormatReader.

    for (int i = 0; i < numSamples; ++i)
    {
        float sample = 0.0f;
        for (int osc = 0; osc < 3; ++osc)
        {
            sample += droneAmps[osc]
                    * (float) std::sin (dronePhase[osc] * juce::MathConstants<double>::twoPi);
            dronePhase[osc] += droneFreqs[osc] / currentSampleRate;
            if (dronePhase[osc] >= 1.0) dronePhase[osc] -= 1.0;
        }
        mono[i] = sample;
    }

    // ── Pattern oscillator ────────────────────────────────────────────────
    // 4-step cell: retriggers every patternIntervalSamples.
    // Bloom fades patternGainSmooth toward 0.2 (dissolves rhythm into wash).
    // JUCE migration: replace with a Tone.Part equivalent — a scheduled
    //                 MidiMessageSequence on a custom PositionableSource.

    for (int i = 0; i < numSamples; ++i)
    {
        // Advance bloom smoothing per sample (slow enough not to matter much here)
        bloomSmooth       = tau * bloomSmooth       + (1.0f - tau) * bloomTarget;
        patternGainSmooth = tau * patternGainSmooth + (1.0f - tau) * (1.0f - bloomSmooth * 0.8f);

        if (--samplesUntilNextStep <= 0)
        {
            const int semitones   = PATTERN_INTERVALS[patternStep % 4];
            patternFrequency      = rootFrequency * std::pow (2.0, semitones / 12.0);
            patternPhase          = 0.0;
            // 120 ms note — JUCE migration: map to NoteLength param
            patternNoteSamples    = (int) (currentSampleRate * 0.12);
            samplesUntilNextStep  = patternIntervalSamples;
            ++patternStep;
        }

        if (patternNoteSamples > 0)
        {
            // 10 ms linear fade-out at tail of note (zipper-free release)
            const int  fadeLen = (int) (currentSampleRate * 0.01);
            const float env    = (patternNoteSamples < fadeLen)
                                     ? (float) patternNoteSamples / (float) fadeLen
                                     : 1.0f;

            mono[i] += 0.35f * env * patternGainSmooth
                     * (float) std::sin (patternPhase * juce::MathConstants<double>::twoPi);

            patternPhase += patternFrequency / currentSampleRate;
            if (patternPhase >= 1.0) patternPhase -= 1.0;
            --patternNoteSamples;
        }
    }

    // ── Bloom reverb ──────────────────────────────────────────────────────
    // Update reverb wet level from bloom smooth value.
    // Only called here (audio thread) — no data race with UI thread.
    {
        auto rp       = reverb.getParameters();
        rp.wetLevel   = bloomSmooth * 0.7f;
        rp.dryLevel   = 1.0f;
        reverb.setParameters (rp);
    }

    juce::dsp::AudioBlock<float>              block (monoBuffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    reverb.process (ctx);

    // ── Copy mono → all output channels ──────────────────────────────────
    for (int ch = 0; ch < info.buffer->getNumChannels(); ++ch)
        info.buffer->addFrom (ch, startSample, monoBuffer, 0, 0, numSamples);
}

void MainComponent::releaseResources()
{
    // Oscillators have no resources; reverb reset handled by next prepareToPlay
}

// ── MIDI ─────────────────────────────────────────────────────────────────────

void MainComponent::openFirstMidiInput()
{
    const auto devices = juce::MidiInput::getAvailableDevices();
    if (devices.isEmpty())
    {
        activeMidiDeviceName = "(no MIDI devices)";
        return;
    }

    midiInput = juce::MidiInput::openDevice (devices[0].identifier, this);
    if (midiInput != nullptr)
    {
        midiInput->start();
        activeMidiDeviceName = devices[0].name;
    }
    else
    {
        activeMidiDeviceName = "(could not open: " + devices[0].name + ")";
    }
}

void MainComponent::handleIncomingMidiMessage (juce::MidiInput*,
                                                const juce::MidiMessage& msg)
{
    // Called on the MIDI thread — store note for audio thread to pick up.
    // Note-on with velocity 0 is implicit note-off; ignore it.
    if (msg.isNoteOn() && msg.getVelocity() > 0)
        pendingMidiNote.store (msg.getNoteNumber(), std::memory_order_relaxed);
}

// ── UI ────────────────────────────────────────────────────────────────────────

void MainComponent::paint (juce::Graphics& g)
{
    // Background
    g.fillAll (juce::Colour (0xff1a2433));

    // Header bar
    g.setColour (juce::Colour (0xff2c3e50));
    g.fillRect (0, 0, getWidth(), 52);

    // Title
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.setFont (juce::Font (20.0f, juce::Font::bold));
    g.drawText ("DRONEZ", 20, 8, 140, 26, juce::Justification::centredLeft);

    g.setFont (juce::Font (11.0f));
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawText ("JUCE SPIKE  \xe2\x80\x94  PROOF OF CONCEPT",
                20, 30, 300, 16, juce::Justification::centredLeft);

    // Section label for bloom
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xff7f8c8d));
    g.drawText ("BLOOM", 20, 130, 60, 16, juce::Justification::centredLeft);
}

void MainComponent::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (52);          // header

    area.removeFromTop (12);
    playButton.setBounds (area.removeFromTop (46));

    area.removeFromTop (20);
    area.removeFromTop (16);          // "BLOOM" painted label space
    area.removeFromTop (4);
    bloomSlider.setBounds (area.removeFromTop (32));

    area.removeFromTop (16);
    statusLabel.setBounds (area.removeFromTop (50));
}

void MainComponent::updateStatusLabel()
{
    const int    midiNote  = (int) std::round (69.0 + 12.0 * std::log2 (rootFrequency / 440.0));
    const int    octave    = (midiNote / 12) - 1;
    const juce::String noteName = juce::String (noteNameFromMidi (midiNote))
                                + juce::String (octave)
                                + "  (" + juce::String ((int) rootFrequency) + " Hz)";

    statusLabel.setText (
        (isPlaying ? juce::String ("\xe2\x96\xb6 DRONE PLAYING") : juce::String ("\xe2\x96\xa0 STOPPED"))
        + "\n"
        + "Root: " + noteName
        + "\n"
        + "MIDI: " + activeMidiDeviceName,
        juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    // Refresh status label at 4 Hz — root note may have changed via MIDI
    updateStatusLabel();
    repaint();  // redraw bloom glow effect (simple repaint — not expensive at 4 Hz)
}
