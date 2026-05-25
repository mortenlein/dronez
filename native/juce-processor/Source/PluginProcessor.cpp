/**
 * PluginProcessor.cpp — Dronez AudioProcessor implementation.
 *
 * dronez-juce-sampler-sustain-v1 upgrade:
 *   juce::SamplerVoice (single-shot) → LoopingSamplerVoice (looping).
 *
 * dronez-juce-pattern-engine-v1 upgrade:
 *   - "patternVol" APVTS float parameter added (0–1, default 0.65, automatable).
 *   - patternEnabled (atomic bool, public) gates the pattern output.
 *   - patternGainSmooth target = patternVol × (1 – bloomSmooth × 0.8) when ON, else 0.
 *     A single IIR ramp handles both ON/OFF fades and bloom-driven dissolution.
 *   - Pattern phase/step counter runs continuously regardless of gate state so
 *     re-enabling lands at the next musical beat without a hard phase reset.
 *   - No heap allocation added; no new per-sample branches beyond existing loop.
 *
 * dronez-juce-midi-polish-v1 upgrade (surgical DSP improvements only):
 *
 *   1. Voice count 4 → 8
 *      Prevents voice stealing on rapid MIDI changes while previous voices are
 *      still in their 500 ms ADSR release.  Stolen voices trigger stopNote(false)
 *      (hard cut) — the extra headroom eliminates this in normal performance.
 *
 *   2. allNotesOff on stop: false → true  (tail-off)
 *      STOP DRONE now triggers the ADSR release envelope instead of cutting
 *      immediately.  The new masterGainSmooth ramp fades the audible output over
 *      ~200 ms so the tail is inaudible before voices self-clear.
 *
 *   3. masterGainSmooth — per-block gain ramp
 *      A one-pole IIR gain on the final output ramps 0→1 on play-start (~60 ms)
 *      and 1→0 on stop (~200 ms).  Applied via AudioBuffer::applyGainRamp for a
 *      click-free edge on both transitions.
 *
 *   4. samplerMidi promoted to member
 *      The previous code constructed `juce::MidiBuffer samplerMidi = midiMessages`
 *      inside processBlock on every callback — a heap allocation on the audio
 *      thread.  Now the member is cleared and populated in-place; after a few
 *      blocks its internal allocation stabilises and no further allocs occur.
 *      On normal (non-start-transition) blocks midiMessages is passed to the
 *      sampler directly (zero-copy path).
 *
 *   5. reverb.setParameters guard
 *      reverb.setParameters recalculates filter coefficients.  Calling it every
 *      block when bloom is held steady wastes CPU.  The call is now gated behind
 *      a |newWet − lastBloomWet| > 0.001 threshold.
 *
 * Sample loading path discovery: unchanged — see findSamplesDir() below.
 */

#include "PluginProcessor.h"
#include "PluginEditor.h"

// C++14 out-of-class definition for the constexpr array (no-op in C++17 but harmless)
constexpr int DronezProcessor::PATTERN_INTERVALS[4];

// ─────────────────────────────────────────────────────────────────────────────
// Helpers
// ─────────────────────────────────────────────────────────────────────────────

double DronezProcessor::midiNoteToHz (int note) noexcept
{
    return 440.0 * std::pow (2.0, (note - 69) / 12.0);
}

void DronezProcessor::applyMidiNote (int note) noexcept
{
    // Update root for the pattern oscillator.
    rootFrequency   = midiNoteToHz (note);
    currentMidiNote = note;

    // Derive transposed notes for the fifth/sub layers.
    // jlimit keeps them within the MIDI range covered by loaded samples.
    currentMidiFifth = juce::jlimit (0, 127, note + 7);   // perfect fifth up
    currentMidiSub   = juce::jlimit (0, 127, note - 12);  // octave down
}

// ─────────────────────────────────────────────────────────────────────────────
// Sample path discovery
// ─────────────────────────────────────────────────────────────────────────────
//
// Priority order — checked in sequence, first valid directory wins:
//
//  1. DRONEZ_SAMPLE_DIR environment variable
//       Explicit override.  Set to the folder containing the *.mp3 files.
//       Works in any host; useful during development and for custom installs.
//
//  2. Plugin-bundle Resources folder  (VST3 install path)
//       {plugin binary}/../../Resources/samples/cello
//       i.e.  Dronez.vst3/Contents/Resources/samples/cello
//       Populated by install_vst3.ps1 when copying the bundle to the system.
//       This is the primary hosted-plugin path.
//
//  3. %APPDATA%\Dronez\samples\cello  (manual user install)
//       Fallback for hand-copying samples on a machine where the install
//       script was not run (or the bundle Resources path is wrong).
//
//  4. Walk up from executable / application binary  (dev standalone build)
//       Still searches for "public/samples/cello" up the directory tree.
//       Works automatically for the standalone .exe in the build folder.

juce::File DronezProcessor::findSamplesDir()
{
    // ── 1. DRONEZ_SAMPLE_DIR environment variable ─────────────────────────────
    {
        const auto envVal = juce::SystemStats::getEnvironmentVariable (
                                "DRONEZ_SAMPLE_DIR", {});
        if (envVal.isNotEmpty())
        {
            const juce::File envDir (envVal);
            if (envDir.isDirectory())
            {
                DBG ("DronezProcessor: samples found via DRONEZ_SAMPLE_DIR: "
                     << envDir.getFullPathName());
                return envDir;
            }
            DBG ("DronezProcessor: DRONEZ_SAMPLE_DIR is set but is not a valid "
                 "directory: " << envVal);
        }
    }

    // ── 2. Plugin bundle Resources  (VST3 hosted) ─────────────────────────────
    // When running as a VST3, currentApplicationFile returns the .vst3 binary:
    //   Dronez.vst3/Contents/x86_64-win/Dronez.vst3
    // Resources lives two levels up then into Resources/:
    //   Dronez.vst3/Contents/Resources/samples/cello
    {
        const auto appBin = juce::File::getSpecialLocation (
                                juce::File::currentApplicationFile);
        const auto candidate = appBin
                                   .getParentDirectory()   // x86_64-win  (or MacOS)
                                   .getParentDirectory()   // Contents
                                   .getChildFile ("Resources/samples/cello");
        if (candidate.isDirectory())
        {
            DBG ("DronezProcessor: samples found in bundle Resources: "
                 << candidate.getFullPathName());
            return candidate;
        }
    }

    // ── 3. %APPDATA%\Dronez\samples\cello ─────────────────────────────────────
    {
        const auto candidate = juce::File::getSpecialLocation (
                                   juce::File::userApplicationDataDirectory)
                                   .getChildFile ("Dronez/samples/cello");
        if (candidate.isDirectory())
        {
            DBG ("DronezProcessor: samples found in AppData: "
                 << candidate.getFullPathName());
            return candidate;
        }
    }

    // ── 4. Walk up from executable (dev standalone build) ─────────────────────
    // Standalone .exe lives 6 levels below the repo root; this finds
    // public/samples/cello by climbing the tree.
    const juce::File walkStarts[] = {
        juce::File::getSpecialLocation (juce::File::currentExecutableFile),
        juce::File::getSpecialLocation (juce::File::currentApplicationFile),
    };

    for (const auto& start : walkStarts)
    {
        auto dir = start.getParentDirectory();
        for (int depth = 0; depth < 10; ++depth)
        {
            const auto candidate = dir.getChildFile ("public/samples/cello");
            if (candidate.isDirectory())
            {
                DBG ("DronezProcessor: samples found via walk-up: "
                     << candidate.getFullPathName());
                return candidate;
            }
            const auto parent = dir.getParentDirectory();
            if (parent == dir) break;   // reached filesystem root
            dir = parent;
        }
    }

    DBG ("DronezProcessor: cello samples not found — all paths exhausted");
    return {};
}

// ─────────────────────────────────────────────────────────────────────────────
// Sample loading
// ─────────────────────────────────────────────────────────────────────────────

void DronezProcessor::loadCelloSamples()
{
    const auto samplesDir = findSamplesDir();

    if (!samplesDir.isDirectory())
    {
        DBG ("DronezProcessor: could not find public/samples/cello "
             "— sampler disabled, drone will be silent");
        return;
    }

    DBG ("DronezProcessor: loading cello samples from "
         << samplesDir.getFullPathName());

    // Five samples covering the cello range.
    // Note ranges are split at the midpoints between adjacent root notes:
    //   midpoint(C2=36, G2=43) = 39   → C2 covers 0–39
    //   midpoint(G2=43, C3=48) = 45   → G2 covers 40–45
    //   midpoint(C3=48, G3=55) = 51   → C3 covers 46–51
    //   midpoint(G3=55, C4=60) = 57   → G3 covers 52–57
    //                                 → C4 covers 58–127
    struct SampleDef
    {
        const char* filename;
        int         midiRoot;
        int         loNote;
        int         hiNote;
    };

    static const SampleDef kDefs[] =
    {
        { "C2.mp3",  36,   0,  39 },
        { "G2.mp3",  43,  40,  45 },
        { "C3.mp3",  48,  46,  51 },
        { "G3.mp3",  55,  52,  57 },
        { "C4.mp3",  60,  58, 127 },
    };

    int loaded = 0;

    for (const auto& def : kDefs)
    {
        const auto f = samplesDir.getChildFile (def.filename);

        if (! f.existsAsFile())
        {
            DBG ("DronezProcessor: missing " << f.getFullPathName() << " — skipping");
            continue;
        }

        std::unique_ptr<juce::AudioFormatReader> reader (
            formatManager.createReaderFor (f));

        if (reader == nullptr)
        {
            DBG ("DronezProcessor: could not decode " << f.getFullPathName()
                 << " — skipping (check that Windows Media Foundation is available)");
            continue;
        }

        // Build a bitmask covering the note range for this sample
        juce::BigInteger noteRange;
        noteRange.setRange (def.loNote, def.hiNote - def.loNote + 1, true);

        // DronezSamplerSound is ref-counted (SynthesiserSound → ReferenceCountedObject).
        // Create once, hold a Ptr, then add to all three samplers so they share
        // the same decoded audio data without any duplication in memory.
        // Each addSound() call increments the ref count; the object is freed when
        // all three Synthesisers are destroyed.
        juce::SynthesiserSound::Ptr soundPtr (new DronezSamplerSound (
            def.filename,
            *reader,
            noteRange,
            def.midiRoot,   // root MIDI note (no pitch shift at this note)
            0.01,           // attack  — 10 ms
            0.5,            // release — 500 ms
            10.0));         // max sample length read from disk (seconds)

        samplerRoot.addSound  (soundPtr);
        samplerFifth.addSound (soundPtr);
        samplerSub.addSound   (soundPtr);

        ++loaded;
        DBG ("DronezProcessor: loaded " << def.filename
             << "  root=" << def.midiRoot
             << "  range=" << def.loNote << "-" << def.hiNote);
    }

    DBG ("DronezProcessor: " << loaded << "/"
         << (int) (sizeof (kDefs) / sizeof (kDefs[0]))
         << " cello samples ready  (shared across 3 sampler layers)");

    samplerReady = (loaded > 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// Parameter layout
// ─────────────────────────────────────────────────────────────────────────────

juce::AudioProcessorValueTreeState::ParameterLayout
DronezProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Use the ParameterID + Attributes form (preferred in JUCE 7; avoids C4996)
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bloom", 1 },
        "Bloom",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.0f));

    // Pattern volume: 0 = silent, 1 = full level.
    // Combined with bloom in processBlock: gain = patternVol × (1 – bloom × 0.8).
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "patternVol", 1 },
        "Pattern Vol",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.65f));

    return layout;
}

// ─────────────────────────────────────────────────────────────────────────────
// Construction
// ─────────────────────────────────────────────────────────────────────────────

DronezProcessor::DronezProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DronezState", createParameterLayout())
{
    bloomParam = apvts.getRawParameterValue ("bloom");
    jassert (bloomParam != nullptr);

    patternVolParam = apvts.getRawParameterValue ("patternVol");
    jassert (patternVolParam != nullptr);

    // Register audio decoders — includes MP3 via Windows Media Foundation on Win,
    // Core Audio formats on macOS, plus WAV/AIFF everywhere.
    formatManager.registerBasicFormats();

    // samplerRoot — 8 voices: sustained drone + 7 overlapping release tails.
    // With a 500 ms ADSR release, back-to-back note changes at ~70 ms intervals
    // can accumulate up to 7 voices in release simultaneously.
    // 8 voices prevents voice stealing (stopNote(false) = hard click-inducing cut).
    for (int i = 0; i < 8; ++i)
        samplerRoot.addVoice (new LoopingSamplerVoice());

    // samplerFifth / samplerSub — 2 voices each (drone use rarely exceeds 1
    // active + 1 in release; 2 provides headroom for MIDI pitch changes).
    for (int i = 0; i < 2; ++i)
    {
        samplerFifth.addVoice (new LoopingSamplerVoice());
        samplerSub.addVoice   (new LoopingSamplerVoice());
    }

    // Load cello samples — must happen before audio starts (safe: UI thread,
    // before prepareToPlay).  Sets samplerReady = true if ≥1 sample loaded.
    loadCelloSamples();
}

DronezProcessor::~DronezProcessor() {}

// ─────────────────────────────────────────────────────────────────────────────
// Bus layout
// ─────────────────────────────────────────────────────────────────────────────

bool DronezProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// AudioProcessor
// ─────────────────────────────────────────────────────────────────────────────

void DronezProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    // Tell all three samplers the playback rate.
    samplerRoot.setCurrentPlaybackSampleRate  (sampleRate);
    samplerFifth.setCurrentPlaybackSampleRate (sampleRate);
    samplerSub.setCurrentPlaybackSampleRate   (sampleRate);

    // Pattern timing: one step every 0.5 s
    patternIntervalSamples = (int) (sampleRate * 0.5);
    samplesUntilNextStep   = patternIntervalSamples;

    // Pre-allocate work buffers — never allocate inside processBlock.
    // monoBuffer   : final mono mix (root first, layers added in, then reverb).
    // monoLayerBuf : reused temp for fifth/sub renders before addFrom to mix.
    monoBuffer.setSize   (1, samplesPerBlock, false, true, false);
    monoLayerBuf.setSize (1, samplesPerBlock, false, true, false);

    // Prepare reverb
    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels      = 1;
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

    // Reset smoothed values and play-state tracking.
    // patternGainSmooth starts at 0 — pattern is OFF by default; IIR ramps it
    // up to the correct level once patternEnabled is set true by the user.
    bloomSmooth       = 0.0f;
    patternGainSmooth = 0.0f;
    wasPlaying        = false;

    // Polish additions
    masterGainSmooth = 0.0f;    // begin silent; ramps to 1 on first play block
    lastBloomWet     = -1.0f;   // force reverb.setParameters on the first block
}

void DronezProcessor::releaseResources()
{
    // Nothing to release; reverb state reset on next prepareToPlay.
    // Sampler voices release their envelopes naturally.
}

void DronezProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                     juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const bool  playing    = isPlaying.load (std::memory_order_relaxed);
    const float gainTarget = playing ? 1.0f : 0.0f;

    // ── Early exit: stopped and fully faded to silence ────────────────────────
    // masterGainSmooth approaches 0 asymptotically; once negligible, skip all
    // DSP and hard-clear any lingering voices (inaudible at this point).
    if (! playing && masterGainSmooth < 0.0002f)
    {
        samplerRoot.allNotesOff  (0, false);
        samplerFifth.allNotesOff (0, false);
        samplerSub.allNotesOff   (0, false);
        wasPlaying = false;
        return;
    }

    // ── Stop transition: trigger ADSR tail-off on all sampler layers ──────────
    // Called once — wasPlaying becomes false at end of this block, preventing
    // repeated tail-off triggers on subsequent stopped blocks.
    if (wasPlaying && ! playing)
    {
        samplerRoot.allNotesOff  (0, true);   // 800 ms release; masterGainSmooth
        samplerFifth.allNotesOff (0, true);   // fades output to silence before
        samplerSub.allNotesOff   (0, true);   // tails expire
    }

    const int numSamples = buffer.getNumSamples();

    // ── MIDI ──────────────────────────────────────────────────────────────────
    // Parse note-ons for the pattern oscillator pitch; the full midiMessages
    // buffer is forwarded to the sampler below for voice management.
    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn() && msg.getVelocity() > 0)
            applyMidiNote (msg.getNoteNumber());
    }

    // ── Bloom: one-pole IIR smoothing ─────────────────────────────────────────
    // tau = 0.995 → time constant ≈ 200 samples ≈ 4.5 ms at 44100 Hz.
    // Smooth enough to prevent zipper noise; fast enough to feel responsive.
    const float bloomTarget = bloomParam->load (std::memory_order_relaxed);
    const float tau         = 0.995f;

    // ── Mono work buffers ─────────────────────────────────────────────────────
    // avoidReallocating=true: no heap alloc after prepareToPlay has sized these.
    monoBuffer.setSize   (1, numSamples, false, false, true);
    monoBuffer.clear();
    monoLayerBuf.setSize (1, numSamples, false, false, true);

    // ── Per-block LFO update ──────────────────────────────────────────────────
    // Each layer has an independent slow-sine LFO (< 0.05 Hz).  Phases were
    // initialised staggered at 0 / 1/3 / 2/3, so peaks never align.
    // Updated once per block — error at these rates is < 0.001 dB per block.
    {
        const double lfoStep = (double) numSamples / currentSampleRate;
        lfoPhaseRoot += kLfoRateRoot * lfoStep;  if (lfoPhaseRoot >= 1.0) lfoPhaseRoot -= 1.0;
        lfoPhaseF5th += kLfoRateF5th * lfoStep;  if (lfoPhaseF5th >= 1.0) lfoPhaseF5th -= 1.0;
        lfoPhaseSubO += kLfoRateSubO * lfoStep;  if (lfoPhaseSubO >= 1.0) lfoPhaseSubO -= 1.0;
    }

    // Combined per-layer gain = base × (1 + depth × sin(phase))
    //   Root:  base 0.80, depth ±12%  → slow gentle swell around unity
    //   Fifth: base 0.45, depth ±18%  → wider swell; wider pitch variation feels natural
    //   Sub:   base 0.22, depth ±15%  → very quiet sub warmth
    // These three at typical cello amplitudes sum to roughly the same RMS as the
    // original single-layer drone, so no output level shock on first use.
    const double twoPi = juce::MathConstants<double>::twoPi;
    const float lfoGainRoot  = 0.80f * (1.0f + 0.12f * (float) std::sin (lfoPhaseRoot * twoPi));
    const float lfoGainFifth = 0.45f * (1.0f + 0.18f * (float) std::sin (lfoPhaseF5th * twoPi));
    const float lfoGainSub   = 0.22f * (1.0f + 0.15f * (float) std::sin (lfoPhaseSubO * twoPi));

    // ── Sampler drone — three layers ──────────────────────────────────────────
    if (samplerReady)
    {
        if (! wasPlaying && playing)
        {
            // ── Start transition ──────────────────────────────────────────────
            // Set per-layer ADSR and loop-start offsets on all voices BEFORE the
            // note-on is injected.  startNote() consumes and resets these values.
            //
            //  Root:  offset 0.00 (loop head), attack 50 ms  — enters immediately
            //  Fifth: offset 0.33 (1/3 in),   attack 250 ms — swells in behind root
            //  Sub:   offset 0.67 (2/3 in),   attack 400 ms — arrives last, slowly
            //
            // Staggering offsets means the three crossfade boundaries land at
            // different times, hiding the periodic loop artefact.

            // ROOT — offset 0, fast attack
            for (int i = 0; i < samplerRoot.getNumVoices(); ++i)
                if (auto* v = dynamic_cast<LoopingSamplerVoice*> (samplerRoot.getVoice (i)))
                    v->setNextADSR (0.05f, 0.8f);

            samplerMidi.clear();
            samplerMidi.addEvents (midiMessages, 0, numSamples, 0);
            samplerMidi.addEvent (juce::MidiMessage::noteOn (1, currentMidiNote, (juce::uint8) 100), 0);
            samplerRoot.renderNextBlock (monoBuffer, samplerMidi, 0, numSamples);
            monoBuffer.applyGain (lfoGainRoot);

            // FIFTH — offset 1/3, medium attack
            for (int i = 0; i < samplerFifth.getNumVoices(); ++i)
                if (auto* v = dynamic_cast<LoopingSamplerVoice*> (samplerFifth.getVoice (i)))
                    { v->setNextStartOffset (0.33f); v->setNextADSR (0.25f, 0.8f); }

            samplerFifthMidi.clear();
            samplerFifthMidi.addEvent (juce::MidiMessage::noteOn (1, currentMidiFifth, (juce::uint8) 100), 0);
            monoLayerBuf.clear();
            samplerFifth.renderNextBlock (monoLayerBuf, samplerFifthMidi, 0, numSamples);
            monoBuffer.addFrom (0, 0, monoLayerBuf, 0, 0, numSamples, lfoGainFifth);

            // SUB — offset 2/3, slow attack
            for (int i = 0; i < samplerSub.getNumVoices(); ++i)
                if (auto* v = dynamic_cast<LoopingSamplerVoice*> (samplerSub.getVoice (i)))
                    { v->setNextStartOffset (0.67f); v->setNextADSR (0.40f, 1.0f); }

            samplerSubMidi.clear();
            samplerSubMidi.addEvent (juce::MidiMessage::noteOn (1, currentMidiSub, (juce::uint8) 100), 0);
            monoLayerBuf.clear();
            samplerSub.renderNextBlock (monoLayerBuf, samplerSubMidi, 0, numSamples);
            monoBuffer.addFrom (0, 0, monoLayerBuf, 0, 0, numSamples, lfoGainSub);
        }
        else
        {
            // ── Normal playback / fade-out ─────────────────────────────────────
            // Root receives midiMessages directly (zero-copy path, same as before).
            // Fifth/sub get transposed note-ons/offs derived from the same events.
            // The MidiBuffer members stabilise their allocation after a few blocks
            // of MIDI events — no steady-state heap alloc on the audio thread.

            samplerFifthMidi.clear();
            samplerSubMidi.clear();

            for (const auto md : midiMessages)
            {
                const auto msg = md.getMessage();
                if (msg.isNoteOn() && msg.getVelocity() > 0)
                {
                    const int fn = juce::jlimit (0, 127, msg.getNoteNumber() + 7);
                    const int sn = juce::jlimit (0, 127, msg.getNoteNumber() - 12);
                    samplerFifthMidi.addEvent (
                        juce::MidiMessage::noteOn (1, fn, msg.getVelocity()), md.samplePosition);
                    samplerSubMidi.addEvent (
                        juce::MidiMessage::noteOn (1, sn, msg.getVelocity()), md.samplePosition);
                }
                else if (msg.isNoteOff())
                {
                    const int fn = juce::jlimit (0, 127, msg.getNoteNumber() + 7);
                    const int sn = juce::jlimit (0, 127, msg.getNoteNumber() - 12);
                    samplerFifthMidi.addEvent (
                        juce::MidiMessage::noteOff (1, fn), md.samplePosition);
                    samplerSubMidi.addEvent (
                        juce::MidiMessage::noteOff (1, sn), md.samplePosition);
                }
                else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                {
                    samplerFifthMidi.addEvent (msg, md.samplePosition);
                    samplerSubMidi.addEvent   (msg, md.samplePosition);
                }
            }

            // ROOT — direct midiMessages pass-through
            samplerRoot.renderNextBlock (monoBuffer, midiMessages, 0, numSamples);
            monoBuffer.applyGain (lfoGainRoot);

            // FIFTH
            monoLayerBuf.clear();
            samplerFifth.renderNextBlock (monoLayerBuf, samplerFifthMidi, 0, numSamples);
            monoBuffer.addFrom (0, 0, monoLayerBuf, 0, 0, numSamples, lfoGainFifth);

            // SUB
            monoLayerBuf.clear();
            samplerSub.renderNextBlock (monoLayerBuf, samplerSubMidi, 0, numSamples);
            monoBuffer.addFrom (0, 0, monoLayerBuf, 0, 0, numSamples, lfoGainSub);
        }
    }

    wasPlaying = playing;

    // ── Pattern oscillator (4-step sine cell) ─────────────────────────────────
    // Read block-stable control values once before the per-sample loop.
    // patternEnabled is written only from the UI thread; a relaxed load is safe.
    // patternVolParam is an APVTS atomic float — same guarantee as bloomParam.
    //
    // patternGainSmooth target = patternVol × (1 – bloomSmooth × 0.8)  when ON
    //                          = 0.0                                    when OFF
    //
    // Bloom at full sweep (1.0) reduces the pattern to 20% of its volume, which
    // dissolves it into the reverb wash — consistent with the original sine behaviour.
    // Turning pattern OFF drives the same envelope to 0, click-free via IIR.
    //
    // The step/phase counter continues running regardless of gate state so that
    // re-enabling the pattern always lands on the next musical beat without a phase jump.
    const bool  patternOn     = patternEnabled.load (std::memory_order_relaxed);
    const float patternVolRaw = patternVolParam->load (std::memory_order_relaxed);

    auto* mono = monoBuffer.getWritePointer (0);

    for (int i = 0; i < numSamples; ++i)
    {
        bloomSmooth = tau * bloomSmooth + (1.0f - tau) * bloomTarget;

        // Gain target: 0 when OFF, otherwise vol × bloom-gate.
        const float gainTarget_i = patternOn
                                       ? patternVolRaw * (1.0f - bloomSmooth * 0.8f)
                                       : 0.0f;
        patternGainSmooth = tau * patternGainSmooth + (1.0f - tau) * gainTarget_i;

        // Step counter always ticks — pattern runs internally whether gated or not.
        if (--samplesUntilNextStep <= 0)
        {
            const int semitones  = PATTERN_INTERVALS[patternStep % 4];
            patternFrequency     = rootFrequency * std::pow (2.0, semitones / 12.0);
            patternPhase         = 0.0;
            patternNoteSamples   = (int) (currentSampleRate * 0.12);  // 120 ms note
            samplesUntilNextStep = patternIntervalSamples;
            ++patternStep;
        }

        if (patternNoteSamples > 0)
        {
            const int   fadeLen = (int) (currentSampleRate * 0.01);  // 10 ms release
            const float env     = (patternNoteSamples < fadeLen)
                                      ? (float) patternNoteSamples / (float) fadeLen
                                      : 1.0f;

            mono[i] += 0.35f * env * patternGainSmooth
                     * (float) std::sin (patternPhase * juce::MathConstants<double>::twoPi);

            patternPhase += patternFrequency / currentSampleRate;
            if (patternPhase >= 1.0) patternPhase -= 1.0;
            --patternNoteSamples;
        }
    }

    // ── Reverb: update params only when wet level changes meaningfully ─────────
    // reverb.setParameters() recalculates IIR coefficients — skip it when bloom
    // is stable to avoid unnecessary CPU work on every block.
    // Threshold 0.001 on wet level is inaudible; bloomSmooth changes continuously
    // during automation so the guard won't suppress updates during active sweeps.
    {
        const float newWet = bloomSmooth * 0.7f;
        if (std::abs (newWet - lastBloomWet) > 0.001f)
        {
            auto rp     = reverb.getParameters();
            rp.wetLevel = newWet;
            rp.dryLevel = 1.0f;
            reverb.setParameters (rp);
            lastBloomWet = newWet;
        }
    }

    juce::dsp::AudioBlock<float>              block (monoBuffer);
    juce::dsp::ProcessContextReplacing<float> ctx   (block);
    reverb.process (ctx);

    // ── Copy mono → stereo with master gain ramp ──────────────────────────────
    // masterGainSmooth uses different time constants for start (fast, ~60 ms)
    // and stop (slower, ~200 ms) for a responsive attack and a musical fade-out.
    //
    //   gainTau (start) = 0.999  → TC ≈ 1000 samples ≈ 23 ms at 44100 Hz
    //   gainTau (stop)  = 0.9997 → TC ≈ 3333 samples ≈ 76 ms at 44100 Hz
    //   Per-block batch coefficient = 1 − gainTau^numSamples
    //
    // applyGainRamp interpolates between gainStart and gainEnd linearly across
    // the block, which is perceptually indistinguishable from a per-sample ramp
    // at typical buffer sizes.
    {
        const float gainTau   = playing ? 0.999f : 0.9997f;
        const float gainStart = masterGainSmooth;
        const float gainBatch = 1.0f - std::pow (gainTau, (float) numSamples);
        masterGainSmooth += (gainTarget - masterGainSmooth) * gainBatch;
        masterGainSmooth  = juce::jlimit (0.0f, 1.0f, masterGainSmooth);
        const float gainEnd = masterGainSmooth;

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            buffer.addFrom (ch, 0, monoBuffer, 0, 0, numSamples);
            buffer.applyGainRamp (ch, 0, numSamples, gainStart, gainEnd);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Preset persistence (unchanged)
// ─────────────────────────────────────────────────────────────────────────────

void DronezProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, dest);
}

void DronezProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

// ─────────────────────────────────────────────────────────────────────────────
// Editor factory (unchanged)
// ─────────────────────────────────────────────────────────────────────────────

juce::AudioProcessorEditor* DronezProcessor::createEditor()
{
    return new DronezEditor (*this);
}

// ─────────────────────────────────────────────────────────────────────────────
// VST3 / Standalone entry point
// ─────────────────────────────────────────────────────────────────────────────

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DronezProcessor();
}
