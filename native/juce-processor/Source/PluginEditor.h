/**
 * PluginEditor.h — Dronez AudioProcessorEditor
 *
 * UI for the DronezProcessor.
 *
 * Architectural difference from the spike's MainComponent:
 *
 *   Spike                           Processor
 *   ───────────────────────────     ─────────────────────────────────────
 *   AudioAppComponent owns audio    AudioProcessorEditor is UI only
 *   Manual slider onValueChange     SliderAttachment (APVTS-managed)
 *   Manual atomicBloom.store()      Parameter value written through APVTS
 *   MidiInput opened in component   MIDI routed by host or standalone wrapper
 *
 * SliderAttachment:
 *   Connecting the bloom slider to the APVTS parameter via SliderAttachment
 *   means the slider automatically reflects DAW automation and preset recalls,
 *   and any user gesture is thread-safely forwarded to the parameter.
 *   No manual onValueChange or atomic.store() needed.
 */

#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class DronezEditor  : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit DronezEditor (DronezProcessor& p);
    ~DronezEditor() override;

    void paint   (juce::Graphics& g) override;
    void resized () override;

private:
    void timerCallback() override;
    void updateStatusLabel();

    DronezProcessor& proc;

    // ── Controls ──────────────────────────────────────────────────────────────
    juce::TextButton playButton    { "START DRONE" };

    // Pattern ON/OFF toggle button.  Writes directly to proc.patternEnabled (atomic bool).
    // Visual toggle state is managed via setClickingTogglesState(true) + buttonOnColourId.
    juce::TextButton patternButton { "PATTERN OFF" };

    juce::Label  reverbLabel { {}, "REVERB" };
    juce::Slider reverbSlider;

    juce::Label  bloomLabel { {}, "BLOOM" };
    juce::Slider bloomSlider;

    juce::Slider patternVolSlider;

    juce::Label statusLabel;

    // SliderAttachment syncs reverbSlider to the APVTS "reverb" parameter.
    // Must be declared after reverbSlider (construction order matters).
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        reverbAttachment;

    // SliderAttachment syncs the slider to the APVTS "bloom" parameter.
    // Must be declared after bloomSlider.
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        bloomAttachment;

    // SliderAttachment syncs patternVolSlider to the APVTS "patternVol" parameter.
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        patternVolAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DronezEditor)
};
