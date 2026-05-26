/**
 * PluginEditor.cpp — Dronez AudioProcessorEditor implementation.
 *
 * The editor holds no audio state.  Everything audio-related lives in
 * DronezProcessor.  The editor reads/writes:
 *   - proc.isPlaying  (std::atomic<bool>)  — play toggle
 *   - proc.apvts      (APVTS)              — bloom parameter via SliderAttachment
 *
 * The timer fires at 4 Hz to refresh the status label (root note may have
 * changed via MIDI).  The editor does not poll audio state; it just pulls the
 * current rootFrequency from the processor.
 */

#include "PluginEditor.h"

// ── Construction ──────────────────────────────────────────────────────────────

DronezEditor::DronezEditor (DronezProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    // Expanded height to accommodate reverb + bloom + pattern controls.
    setSize (420, 460);

    // ── Play button ──────────────────────────────────────────────────────────
    addAndMakeVisible (playButton);
    playButton.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff2c3e50));
    playButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    playButton.onClick = [this]
    {
        const bool nowPlaying = !proc.isPlaying.load();
        proc.isPlaying.store (nowPlaying, std::memory_order_relaxed);
        playButton.setButtonText (nowPlaying ? "STOP DRONE" : "START DRONE");
        updateStatusLabel();
    };

    // ── Pattern ON/OFF button ─────────────────────────────────────────────────
    // setClickingTogglesState lets the button manage its own toggle state visually.
    // onClick reads the new toggle state and syncs proc.patternEnabled.
    addAndMakeVisible (patternButton);
    patternButton.setClickingTogglesState (true);
    patternButton.setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff1e2d3d));
    patternButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff27ae60));
    patternButton.setColour (juce::TextButton::textColourOffId,  juce::Colours::white.withAlpha (0.55f));
    patternButton.setColour (juce::TextButton::textColourOnId,   juce::Colours::white);
    patternButton.onClick = [this]
    {
        const bool nowOn = patternButton.getToggleState();
        proc.patternEnabled.store (nowOn, std::memory_order_relaxed);
        patternButton.setButtonText (nowOn ? "PATTERN ON" : "PATTERN OFF");
    };

    // ── Reverb slider ─────────────────────────────────────────────────────────
    // Teal/cyan colour — distinct from bloom (purple) and pattern (green).
    // REVERB is the explicit reverb/wash amount; default 0.70 gives a clearly
    // atmospheric drone.  BLOOM is a separate performance macro above this.
    addAndMakeVisible (reverbLabel);
    reverbLabel.setFont (juce::Font (11.0f, juce::Font::bold));
    reverbLabel.setColour (juce::Label::textColourId, juce::Colour (0xff95a5a6));
    reverbLabel.setJustificationType (juce::Justification::centred);

    addAndMakeVisible (reverbSlider);
    reverbSlider.setRange (0.0, 1.0);
    reverbSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    reverbSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    reverbSlider.setColour (juce::Slider::thumbColourId,       juce::Colour (0xff1abc9c));
    reverbSlider.setColour (juce::Slider::trackColourId,       juce::Colour (0xff1abc9c).withAlpha (0.4f));
    reverbSlider.setColour (juce::Slider::backgroundColourId,  juce::Colour (0xff2c3e50).withAlpha (0.3f));

    reverbAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, "reverb", reverbSlider);

    // ── Bloom slider ─────────────────────────────────────────────────────────
    // Performance macro: pushes extra wash on top of REVERB and backs off dry.
    addAndMakeVisible (bloomLabel);
    bloomLabel.setFont (juce::Font (11.0f, juce::Font::bold));
    bloomLabel.setColour (juce::Label::textColourId, juce::Colour (0xff95a5a6));
    bloomLabel.setJustificationType (juce::Justification::centred);

    addAndMakeVisible (bloomSlider);
    bloomSlider.setRange (0.0, 1.0);
    bloomSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    bloomSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    bloomSlider.setColour (juce::Slider::thumbColourId,       juce::Colour (0xff8e44ad));
    bloomSlider.setColour (juce::Slider::trackColourId,       juce::Colour (0xff8e44ad).withAlpha (0.4f));
    bloomSlider.setColour (juce::Slider::backgroundColourId,  juce::Colour (0xff2c3e50).withAlpha (0.3f));

    // SliderAttachment wires the slider to the APVTS parameter.
    bloomAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, "bloom", bloomSlider);

    // ── Pattern volume slider ─────────────────────────────────────────────────
    // Green accent to match the pattern button; distinct from bloom's purple.
    addAndMakeVisible (patternVolSlider);
    patternVolSlider.setRange (0.0, 1.0);
    patternVolSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    patternVolSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    patternVolSlider.setColour (juce::Slider::thumbColourId,       juce::Colour (0xff27ae60));
    patternVolSlider.setColour (juce::Slider::trackColourId,       juce::Colour (0xff27ae60).withAlpha (0.4f));
    patternVolSlider.setColour (juce::Slider::backgroundColourId,  juce::Colour (0xff2c3e50).withAlpha (0.3f));

    patternVolAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, "patternVol", patternVolSlider);

    // ── Status label ─────────────────────────────────────────────────────────
    addAndMakeVisible (statusLabel);
    statusLabel.setFont (juce::Font (10.5f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff95a5a6));
    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setMinimumHorizontalScale (0.6f);  // allow text to compress before clipping

    updateStatusLabel();
    startTimerHz (4);
}

DronezEditor::~DronezEditor()
{
    stopTimer();
}

// ── Status ────────────────────────────────────────────────────────────────────

void DronezEditor::updateStatusLabel()
{
    const double freq    = proc.getRootFrequency();  // see getter comment in PluginProcessor.h
    const int    note    = (int) std::round (69.0 + 12.0 * std::log2 (freq / 440.0));
    const int    octave  = (note / 12) - 1;

    static const char* noteNames[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    const juce::String noteName    = juce::String (noteNames[note % 12])
                                   + juce::String (octave)
                                   + "  (" + juce::String ((int) freq) + " Hz)";

    const bool playing = proc.isPlaying.load (std::memory_order_relaxed);

    if (! proc.isSamplerReady())
    {
        // Samples not found — show a clear actionable message so the user
        // knows exactly what to fix.  getSamplesMissingHint() returns either
        // a "copy here" path or an env-var error based on current state.
        statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe67e22));
        statusLabel.setText (
            juce::String ("\xe2\x96\xa0 SAMPLES NOT FOUND\n")
            + DronezProcessor::getSamplesMissingHint(),
            juce::dontSendNotification);
        return;
    }

    // Normal status — samples loaded
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff95a5a6));
    const bool patternOn = proc.patternEnabled.load (std::memory_order_relaxed);

    statusLabel.setText (
        (playing ? juce::String ("\xe2\x96\xb6 DRONE PLAYING") : juce::String ("\xe2\x96\xa0 STOPPED"))
        + "\nRoot: " + noteName
        + "\nLayers: root + fifth (+7) + octave (+12)"
        + "\nPattern: " + (patternOn ? "ON" : "OFF"),
        juce::dontSendNotification);
}

void DronezEditor::timerCallback()
{
    updateStatusLabel();
    repaint();
}

// ── Paint ─────────────────────────────────────────────────────────────────────

void DronezEditor::paint (juce::Graphics& g)
{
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
    g.drawText ("AUDIO PROCESSOR  \xe2\x80\x94  STAGE 2",
                20, 30, 300, 16, juce::Justification::centredLeft);

    // Section labels (y values match the removeFromTop reservation in resized())
    // Layout trace (window 460, reduced 16, header 52):
    //   after patternButton: area.top = 158
    //   +12 space → 170 = REVERB label y
    //   +16+4+28 = reverb slider done → 218
    //   +10 space → 228 = BLOOM label y
    //   +16+4+28 = bloom slider done → 276
    //   +10 space → 286 = PATTERN VOL label y
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xff7f8c8d));
    g.drawText ("REVERB",      20, 170, 70, 16, juce::Justification::centredLeft);
    g.drawText ("BLOOM",       20, 228, 60, 16, juce::Justification::centredLeft);
    g.drawText ("PATTERN VOL", 20, 286, 90, 16, juce::Justification::centredLeft);
}

// ── Resize ────────────────────────────────────────────────────────────────────

void DronezEditor::resized()
{
    // Window is 420 × 460.
    // reduced(16) → inner area (16, 16, 388, 428).
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (52);       // header bar

    // ── Transport ─────────────────────────────────────────────────────────────
    area.removeFromTop (10);
    playButton.setBounds (area.removeFromTop (40));    // y ≈ 78

    // ── Pattern toggle ────────────────────────────────────────────────────────
    area.removeFromTop (8);
    patternButton.setBounds (area.removeFromTop (32)); // y ≈ 126

    // ── Reverb ────────────────────────────────────────────────────────────────
    area.removeFromTop (12);
    area.removeFromTop (16);       // painted "REVERB" label at y ≈ 170
    area.removeFromTop (4);
    reverbSlider.setBounds (area.removeFromTop (28));  // y ≈ 190

    // ── Bloom ─────────────────────────────────────────────────────────────────
    area.removeFromTop (10);
    area.removeFromTop (16);       // painted "BLOOM" label at y ≈ 228
    area.removeFromTop (4);
    bloomSlider.setBounds (area.removeFromTop (28));   // y ≈ 248

    // ── Pattern vol ───────────────────────────────────────────────────────────
    area.removeFromTop (10);
    area.removeFromTop (16);       // painted "PATTERN VOL" label at y ≈ 286
    area.removeFromTop (4);
    patternVolSlider.setBounds (area.removeFromTop (28)); // y ≈ 306

    // ── Status ────────────────────────────────────────────────────────────────
    area.removeFromTop (12);
    statusLabel.setBounds (area.removeFromTop (80));   // y ≈ 346; 4 lines at 10.5 pt
}
