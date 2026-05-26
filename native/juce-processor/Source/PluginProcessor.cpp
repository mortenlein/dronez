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
 *      a |newWet − lastWetLevel| > 0.001 threshold.
 *
 * Sample loading path discovery: unchanged — see findSamplesDir() below.
 */

#include "PluginProcessor.h"
#include "PluginEditor.h"

// C++14 out-of-class definitions for constexpr arrays (no-op in C++17 but harmless)
constexpr int DronezProcessor::PATTERN_INTERVALS[4];
constexpr int DronezProcessor::kManglePool[];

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

    // Derive transposed notes for the fifth and octave layers.
    // jlimit keeps them within the MIDI range covered by loaded samples.
    // Harmonic stack: root + perfect fifth (+7) + octave (+12).
    // Octave replaces the old sub-octave (−12): it is brighter, more audible,
    // and consonant with the root+fifth stack.
    currentMidiFifth = juce::jlimit (0, 127, note + 7);   // perfect fifth up
    currentMidiOct   = juce::jlimit (0, 127, note + 12);  // octave up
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

// ─────────────────────────────────────────────────────────────────────────────
// Note-slot helper (dronez-sample-pack-v1)
// ─────────────────────────────────────────────────────────────────────────────
int DronezProcessor::getNoteSlot (int midiNote) noexcept
{
    // Mirrors the note ranges in loadCelloSamples().
    // Slots: 0=C2 (0–39), 1=G2 (40–45), 2=C3 (46–51), 3=G3 (52–57), 4=C4 (58+)
    if (midiNote <= 39) return 0;
    if (midiNote <= 45) return 1;
    if (midiNote <= 51) return 2;
    if (midiNote <= 57) return 3;
    return 4;
}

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

    // ── Note slot definitions ────────────────────────────────────────────────
    // Five note slots covering the cello range.
    // Note ranges split at midpoints between adjacent root notes:
    //   midpoint(C2=36, G2=43) = 39   → C2 covers 0–39
    //   midpoint(G2=43, C3=48) = 45   → G2 covers 40–45
    //   midpoint(C3=48, G3=55) = 51   → C3 covers 46–51
    //   midpoint(G3=55, C4=60) = 57   → G3 covers 52–57
    //                                 → C4 covers 58–127
    //
    // Each slot checks two layouts in order:
    //   1. Variation subdirectory: samplesDir/C2/  containing *.mp3 files
    //      Up to kMaxVariations files, sorted alphabetically (var1.mp3, var2.mp3, …)
    //      Any *.mp3 filenames work; sorting ensures deterministic ordering.
    //   2. Flat legacy file: samplesDir/C2.mp3
    //      Single sample per slot — backward-compatible with existing layout.
    // Both layouts can coexist: if a subdirectory exists and has files, it is
    // used; otherwise the flat file is the fallback.
    struct SlotDef
    {
        const char* name;      // subdirectory name AND flat filename stem (without .mp3)
        int         midiRoot;
        int         loNote;
        int         hiNote;
    };

    static constexpr SlotDef kSlots[] =
    {
        { "C2",  36,   0,  39 },
        { "G2",  43,  40,  45 },
        { "C3",  48,  46,  51 },
        { "G3",  55,  52,  57 },
        { "C4",  60,  58, 127 },
    };
    static_assert ((int)(sizeof(kSlots)/sizeof(kSlots[0])) == kNumNoteSlots,
                   "kSlots count must equal kNumNoteSlots");

    int totalLoaded = 0;

    for (int slot = 0; slot < kNumNoteSlots; ++slot)
    {
        const auto& def = kSlots[slot];

        // Build note-range bitmask (same for all variations of this slot).
        juce::BigInteger noteRange;
        noteRange.setRange (def.loNote, def.hiNote - def.loNote + 1, true);

        // ── Collect candidate files ──────────────────────────────────────────
        juce::Array<juce::File> candidates;

        // Layout 1: variation subdirectory
        const auto subdir = samplesDir.getChildFile (def.name);
        if (subdir.isDirectory())
        {
            subdir.findChildFiles (candidates, juce::File::findFiles, false, "*.mp3");
            candidates.sort();   // alphabetical → var1.mp3 before var2.mp3 etc.
            if (candidates.size() > kMaxVariations)
                candidates.resize (kMaxVariations);

            DBG ("DronezProcessor: " << def.name << "/ subdir — "
                 << candidates.size() << " variation(s) found");
        }

        // Layout 2: flat file fallback (or supplement if subdir was empty)
        if (candidates.isEmpty())
        {
            const auto flat = samplesDir.getChildFile (juce::String (def.name) + ".mp3");
            if (flat.existsAsFile())
            {
                candidates.add (flat);
                DBG ("DronezProcessor: " << def.name << ".mp3 flat file — 1 variation");
            }
        }

        if (candidates.isEmpty())
        {
            DBG ("DronezProcessor: slot " << def.name
                 << " — no files found (neither " << def.name
                 << "/ subdir nor " << def.name << ".mp3) — skipping");
            continue;
        }

        // ── Load each candidate ──────────────────────────────────────────────
        for (int vi = 0; vi < candidates.size(); ++vi)
        {
            const auto& f = candidates[vi];

            std::unique_ptr<juce::AudioFormatReader> reader (
                formatManager.createReaderFor (f));

            if (reader == nullptr)
            {
                DBG ("DronezProcessor: could not decode " << f.getFullPathName()
                     << " — skipping (check that Windows Media Foundation is available)");
                continue;
            }

            // DronezSamplerSound is ref-counted (SynthesiserSound → ReferenceCountedObject).
            // Create once, add to all three samplers so they share the decoded audio
            // without duplication.  Each addSound() increments the ref count.
            // variationSounds[slot][vi] stores a raw pointer; the object's lifetime
            // is managed by the Synthesisers' ref-counted Ptrs.
            juce::SynthesiserSound::Ptr soundPtr (new DronezSamplerSound (
                f.getFileName(),
                *reader,
                noteRange,
                def.midiRoot,  // root MIDI note (no pitch shift at this note)
                0.01,          // attack  — 10 ms
                0.5,           // release — 500 ms
                10.0));        // max sample length read from disk (seconds)

            // Store raw pointer before adding to Synthesisers (both hold a Ptr;
            // the raw pointer remains valid for the processor's lifetime).
            variationSounds[slot][vi] =
                dynamic_cast<DronezSamplerSound*> (soundPtr.get());
            ++variationCount[slot];

            samplerRoot.addSound   (soundPtr);
            samplerFifth.addSound  (soundPtr);
            samplerOct.addSound    (soundPtr);
            samplerMangle.addSound (soundPtr);   // ghost layer shares the same sounds

            ++totalLoaded;
            DBG ("DronezProcessor: loaded " << f.getFileName()
                 << "  slot=" << def.name << "[" << vi << "]"
                 << "  root=" << def.midiRoot
                 << "  range=" << def.loNote << "-" << def.hiNote);
        }

        DBG ("DronezProcessor: slot " << def.name << " — "
             << variationCount[slot] << " variation(s) active");
    }

    DBG ("DronezProcessor: " << totalLoaded << " total sounds loaded"
         << " across " << kNumNoteSlots << " note slots"
         << "  (shared across 3 sampler layers)");

    samplerReady = (totalLoaded > 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// Parameter layout
// ─────────────────────────────────────────────────────────────────────────────

juce::AudioProcessorValueTreeState::ParameterLayout
DronezProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Use the ParameterID + Attributes form (preferred in JUCE 7; avoids C4996)

    // Reverb: explicit wash/reverb level.  Default 0.70 gives a clearly wet
    // atmospheric drone without being over-processed.  At 0.0 the signal is dry.
    // Controls:  wet = reverb×0.85 + bloom×0.10
    //            dry = 1.0 − reverb×0.55 − bloom×0.15
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverb", 1 },
        "Reverb",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.70f));

    // Bloom: performance macro — intensifies the reverb wash and recedes the
    // direct/dry signal.  Adds only a small amount of wet on top of REVERB
    // so it feels like "more" rather than switching the reverb on.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bloom", 1 },
        "Bloom",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.0f));

    // Pattern volume: 0 = silent, 1 = full level.
    // Bloom reduces pattern by at most 20% (was 80%) so the pattern volume
    // slider has real authority; the user is not fighting bloom.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "patternVol", 1 },
        "Pattern Vol",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.65f));

    // Mangle: controlled musical destruction layer.
    // At 0: current behaviour unchanged.
    // At low: sparse harmonic ghost hits.
    // At mid: denser ghosts + pattern chop gate activates.
    // At high: very fragmented, ghost layer fires frequently, pattern heavily chopped.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mangle", 1 },
        "Mangle",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.0f));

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
    reverbParam = apvts.getRawParameterValue ("reverb");
    jassert (reverbParam != nullptr);

    bloomParam = apvts.getRawParameterValue ("bloom");
    jassert (bloomParam != nullptr);

    patternVolParam = apvts.getRawParameterValue ("patternVol");
    jassert (patternVolParam != nullptr);

    mangleParam = apvts.getRawParameterValue ("mangle");
    jassert (mangleParam != nullptr);

    // Register audio decoders — includes MP3 via Windows Media Foundation on Win,
    // Core Audio formats on macOS, plus WAV/AIFF everywhere.
    formatManager.registerBasicFormats();

    // dronez-juce-drone-cloud-v1: voice cycling means each layer holds several
    // overlapping voices at once (a fading-in spawn, 1–2 sustaining, a fading-out
    // tail).  With spawn intervals of ~3.7–5.1 s and lifetimes of ~9–12 s, each
    // layer needs ~3–4 simultaneous voices; the counts below give comfortable
    // headroom so a new spawn never steals a still-audible voice (which would
    // hard-cut it and click).
    for (int i = 0; i < 8; ++i)
        samplerRoot.addVoice (new LoopingSamplerVoice());

    for (int i = 0; i < 6; ++i)
    {
        samplerFifth.addVoice (new LoopingSamplerVoice());
        samplerOct.addVoice   (new LoopingSamplerVoice());
    }

    // Mangle ghost layer: 4 short-lived voices for harmonic-pool hit events.
    // Voices are expected to overlap by 1–2 at most (short lifetimes) so 4
    // gives comfortable headroom without wasting memory.
    for (int i = 0; i < 4; ++i)
        samplerMangle.addVoice (new LoopingSamplerVoice());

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

    // Tell all four samplers the playback rate.
    samplerRoot.setCurrentPlaybackSampleRate   (sampleRate);
    samplerFifth.setCurrentPlaybackSampleRate  (sampleRate);
    samplerOct.setCurrentPlaybackSampleRate    (sampleRate);
    samplerMangle.setCurrentPlaybackSampleRate (sampleRate);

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

    // dronez-juce-drone-wash-controls-v1: reverb room characteristics.
    // Wet/dry levels are now computed per-block from REVERB + BLOOM params.
    // Set the room shape here; wet/dry are updated in processBlock.
    // Default REVERB=0.70 gives: wet=0.595, dry=0.615 — nicely atmospheric.
    juce::Reverb::Parameters rp;
    rp.roomSize   = 0.92f;
    rp.damping    = 0.45f;
    rp.wetLevel   = 0.595f;   // REVERB=0.70 default at bloom=0
    rp.dryLevel   = 0.615f;
    rp.width      = 0.95f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);

    // Reset smoothed values and play-state tracking.
    // reverbSmooth initialised to default param value so no initial sweep.
    reverbSmooth      = 0.70f;
    bloomSmooth       = 0.0f;
    patternGainSmooth = 0.0f;
    wasPlaying        = false;

    // Polish additions
    masterGainSmooth = 0.0f;    // begin silent; ramps to 1 on first play block
    lastWetLevel     = -1.0f;   // force reverb.setParameters on the first block

    // Drone cloud: arm all three respawn countdowns to fire on the first
    // playing block so the cloud seeds immediately on START.
    respawnRoot = respawnFifth = respawnOct = 0;

    // Mangle: reset ghost and chop state
    mangleSmooth        = 0.0f;
    mangleGhostTimer    = 0;     // fires on first playing block (re-seeded immediately)
    mangleChopGate      = 1.0f;
    mangleChopGateSmooth= 1.0f;
    mangleChopTimer     = 0;
}

void DronezProcessor::releaseResources()
{
    // Nothing to release; reverb state reset on next prepareToPlay.
    // Sampler voices release their envelopes naturally.
}

// ─────────────────────────────────────────────────────────────────────────────
// Drone-cloud voice spawn (dronez-juce-drone-cloud-v1)
// ─────────────────────────────────────────────────────────────────────────────
//
// Called on the audio thread when a layer's respawn countdown reaches zero.
// Randomises the next voice's start offset, detune, gain and (fixed-per-layer)
// envelope/lifetime, queues a note-on at sample 0, and returns the number of
// samples until the next spawn (base interval ± 30 % jitter).
//
// No heap allocation: juce::Random::nextFloat is allocation-free, the pending
// setters write plain floats, and MidiBuffer::addEvent reuses the pre-allocated
// member buffer's storage in steady state.
int DronezProcessor::spawnLayerVoice (juce::Synthesiser& synth, juce::MidiBuffer& midi,
                                      int midiNote, const LayerCloud& cfg)
{
    // Randomised per-voice character.
    const float offset = rng.nextFloat() * 0.9f;                                  // 0–90 % into buffer
    const float detune = (rng.nextFloat() * 2.0f - 1.0f) * cfg.maxDetuneCents;    // ± cents
    const float gain   = cfg.minGain + rng.nextFloat() * (cfg.maxGain - cfg.minGain);

    // Randomise hold time ±25 % so voices release at different moments — no two
    // voices ever align their lifetime, further breaking any periodic identity.
    const float holdJitter = 1.0f + (rng.nextFloat() * 2.0f - 1.0f) * 0.25f;
    const float hold       = cfg.hold * holdJitter;

    // dronez-sample-pack-v1: pick a random variation for this note slot.
    // variationCount[slot] ≥ 1 (otherwise we would not be spawning).
    // With count == 1 this always picks index 0 — same as before this feature.
    // With count > 1 a new random variation is chosen each spawn, so consecutive
    // overlapping voices differ in timbre, further breaking sample identity.
    DronezSamplerSound* variationOverride = nullptr;
    {
        const int slot  = getNoteSlot (midiNote);
        const int count = variationCount[slot];
        if (count > 0)
        {
            const int varIdx = (count > 1)
                                   ? (int) (rng.nextFloat() * (float) count) % count
                                   : 0;
            variationOverride = variationSounds[slot][varIdx];
        }
    }

    // Decorate every voice; whichever voice the Synthesiser assigns the note-on
    // consumes these pending values in startNote() (the rest are overwritten at
    // the next spawn and never observed).
    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<LoopingSamplerVoice*> (synth.getVoice (i)))
        {
            if (variationOverride != nullptr)
                v->setNextSoundOverride (variationOverride);
            v->setNextStartOffset (offset);
            v->setNextDetuneCents (detune);
            v->setNextADSR        (cfg.attack, cfg.release);
            v->setNextLifetime    (hold);
        }

    const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) (gain * 127.0f));
    midi.addEvent (juce::MidiMessage::noteOn (1, midiNote, vel), 0);

    // Next interval: base ± 50 % jitter (was ±30 %) — wider spread means
    // respawn times are less periodic and sample identity is harder to lock onto.
    const float jitter = 1.0f + (rng.nextFloat() * 2.0f - 1.0f) * 0.50f;
    return juce::jmax (1, (int) (cfg.baseInterval * jitter * (float) currentSampleRate));
}

// ─────────────────────────────────────────────────────────────────────────────
// Mangle ghost spawn (dronez-juce-mangle-engine-v1)
// ─────────────────────────────────────────────────────────────────────────────
//
// Spawns one short-lived voice into samplerMangle at a pitch drawn from the
// harmonic damage pool.  Called on the audio thread from processBlock.
//
// Pool: kManglePool[] = { +7, +12, 0, +5, +3, +14, +19, -5 } semitones.
//   Low mangle (<0.40):  first 3 entries (fifth, octave, root)  — consonant ghosts.
//   Mid mangle (0.40–0.70): first 5 (+ sus4, minor third)       — slight colour.
//   High mangle (≥0.70): all 8 (+ oct+M2, oct+5th, 4th below)  — full damage.
//
// Ghost character vs. drone cloud:
//   - Shorter attack (15–80 ms vs. 2.5–4.5 s) → sounds like a hit, not a swell.
//   - Shorter hold   (0.3–1.7 s  vs. 3.5–4.5 s) → transient rather than sustained.
//   - Wider detune   (±8–15 cents vs. ±4–6 cents) → ghost voices drift against each other.
//   - Lower gain at base level; scales up with mangle so ghosts rise with the control.
//
// No heap allocation: juce::Random::nextFloat is alloc-free; all setNext* calls write
// plain floats; samplerMangleMidi.addEvent reuses pre-allocated storage in steady state.

void DronezProcessor::spawnMangleGhost (int rootMidiNote) noexcept
{
    // Pool size expands with mangle amount.
    const int poolSize = (mangleSmooth < 0.40f) ? 3
                       : (mangleSmooth < 0.70f) ? 5
                       : kManglePoolSize;

    const int poolIdx   = juce::jlimit (0, poolSize - 1,
                                        (int) (rng.nextFloat() * (float) poolSize));
    const int semitones = kManglePool[poolIdx];
    const int ghostNote = juce::jlimit (0, 127, rootMidiNote + semitones);

    // Ghost voice character — more unstable than the drone cloud
    const float offset  = rng.nextFloat() * 0.9f;                                      // 0–90 % into buffer
    const float detune  = (rng.nextFloat() * 2.0f - 1.0f) * (8.0f + mangleSmooth * 7.0f);  // ±8–15 cents
    const float gain    = 0.18f + rng.nextFloat() * (0.20f + mangleSmooth * 0.32f);    // 0.18–0.70 by mangle
    const float attack  = 0.015f + rng.nextFloat() * 0.065f;                           // 15–80 ms
    const float hold    = 0.3f   + rng.nextFloat() * (0.5f + mangleSmooth * 0.9f);     // 0.3–1.7 s
    const float release = 0.25f  + rng.nextFloat() * 0.55f;                            // 0.25–0.8 s

    // Pick a sample variation for the ghost note slot (same round-robin as cloud)
    DronezSamplerSound* variationOverride = nullptr;
    {
        const int slot  = getNoteSlot (ghostNote);
        const int count = variationCount[slot];
        if (count > 0)
            variationOverride = variationSounds[slot][
                (count > 1) ? (int) (rng.nextFloat() * (float) count) % count : 0];
    }

    // Decorate all mangle voices — the one that gets the note-on consumes the pendings
    for (int i = 0; i < samplerMangle.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<LoopingSamplerVoice*> (samplerMangle.getVoice (i)))
        {
            if (variationOverride != nullptr) v->setNextSoundOverride (variationOverride);
            v->setNextStartOffset  (offset);
            v->setNextDetuneCents  (detune);
            v->setNextADSR         (attack, release);
            v->setNextLifetime     (hold);
        }

    const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) (gain * 127.0f));
    samplerMangleMidi.addEvent (juce::MidiMessage::noteOn (1, ghostNote, vel), 0);
}

// ─────────────────────────────────────────────────────────────────────────────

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
        samplerRoot.allNotesOff   (0, false);
        samplerFifth.allNotesOff  (0, false);
        samplerOct.allNotesOff    (0, false);
        samplerMangle.allNotesOff (0, false);
        respawnRoot = respawnFifth = respawnOct = 0;   // re-seed cloud on next START
        mangleGhostTimer = 0;                          // re-seed ghost on next START
        mangleChopGate   = 1.0f;                       // open gate for next START
        wasPlaying = false;
        return;
    }

    // ── Stop transition: trigger ADSR tail-off on all sampler layers ──────────
    // Called once — wasPlaying becomes false at end of this block, preventing
    // repeated tail-off triggers on subsequent stopped blocks.
    if (wasPlaying && ! playing)
    {
        samplerRoot.allNotesOff   (0, true);   // 800 ms release; masterGainSmooth
        samplerFifth.allNotesOff  (0, true);   // fades output to silence before
        samplerOct.allNotesOff    (0, true);   // tails expire
        samplerMangle.allNotesOff (0, true);   // let ghost tails ring out naturally
    }

    const int numSamples = buffer.getNumSamples();

    // ── MIDI ──────────────────────────────────────────────────────────────────
    // Parse note-ons for the pattern oscillator pitch; the full midiMessages
    // buffer is forwarded to the sampler below for voice management.
    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn() && msg.getVelocity() > 0)
        {
            applyMidiNote (msg.getNoteNumber());
            // Drone cloud: a new root note arms an immediate respawn on every
            // layer so fresh voices enter at the new pitch within this block;
            // the existing voices keep ringing and fade out naturally, giving a
            // smooth pitch transition rather than a hard retrigger.
            if (playing)
                respawnRoot = respawnFifth = respawnOct = 0;
        }
    }

    // ── Parameter targets: loaded once per block, smoothed per-sample ────────
    // tau = 0.995 → TC ≈ 200 samples ≈ 4.5 ms at 44100 Hz.
    const float reverbTarget  = reverbParam->load  (std::memory_order_relaxed);
    const float bloomTarget   = bloomParam->load   (std::memory_order_relaxed);
    const float mangleTarget  = mangleParam->load  (std::memory_order_relaxed);
    const float tau           = 0.995f;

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
        lfoPhaseOct  += kLfoRateOct  * lfoStep;  if (lfoPhaseOct  >= 1.0) lfoPhaseOct  -= 1.0;
    }

    // Combined per-layer gain = base × (1 + depth × sin(phase))
    // dronez-juce-drone-wash-controls-v1: gains rebalanced so fifth and octave
    // are clearly audible relative to the root.  Root reduced slightly to give
    // harmonics space; fifth and octave raised.  Typical 3–4 voice overlap per
    // layer is accounted for in these bases so the summed drone stays below clip.
    // Harmonic stack: root + fifth (+7) + octave (+12) — consonant and bright.
    const double twoPi = juce::MathConstants<double>::twoPi;
    const float lfoGainRoot  = 0.22f * (1.0f + 0.12f * (float) std::sin (lfoPhaseRoot * twoPi));
    const float lfoGainFifth = 0.24f * (1.0f + 0.18f * (float) std::sin (lfoPhaseF5th * twoPi));
    const float lfoGainOct   = 0.22f * (1.0f + 0.15f * (float) std::sin (lfoPhaseOct  * twoPi));

    // ── Mangle: chop gate state machine (per-block) ──────────────────────────
    // Toggles mangleChopGate between 1.0 (open) and 0.0 (closed) according to
    // mangle level.  The per-sample IIR in the pattern loop smooths the gate into
    // a fast-but-click-free chop (~5 ms TC).
    // Below mangle 0.30: gate held open, timer resets to a 2 s check.
    // Above 0.30:  closed (chop) 50–300 ms, open 300–2000 ms (scaled by mangle).
    {
        mangleChopTimer -= numSamples;
        if (mangleChopTimer <= 0)
        {
            if (mangleSmooth > 0.30f && playing)
            {
                // Toggle state
                mangleChopGate = (mangleChopGate > 0.5f) ? 0.0f : 1.0f;

                if (mangleChopGate < 0.5f)
                {
                    // Entering chop: 50–300 ms, scales up with mangle
                    const float ms = (50.0f + mangleSmooth * 250.0f)
                                   * (0.7f + rng.nextFloat() * 0.6f);
                    mangleChopTimer = juce::jmax (1, (int) (ms * 0.001f * (float) currentSampleRate));
                }
                else
                {
                    // Entering open: 300–2000 ms, shortens at high mangle (more frequent chops)
                    const float ms = (2000.0f - mangleSmooth * 1600.0f)
                                   * (0.5f + rng.nextFloat() * 1.0f);
                    mangleChopTimer = juce::jmax (1, (int) (ms * 0.001f * (float) currentSampleRate));
                }
            }
            else
            {
                // Below threshold or stopped: keep gate open, re-check in 2 s
                mangleChopGate  = 1.0f;
                mangleChopTimer = juce::jmax (1, (int) (currentSampleRate * 2.0));
            }
        }
    }

    // ── Sampler drone — asynchronous voice cloud (dronez-juce-drone-cloud-v1) ──
    // While playing, each layer counts down to its next spawn; when due we queue
    // a single note-on for that layer (spawnLayerVoice sets a randomised offset /
    // detune / gain / finite lifetime on the voices first).  We always render all
    // three layers so that, during the stop fade-out, the still-releasing voices
    // ring out cleanly.  The three layers use incommensurate base intervals so
    // their spawns never lock into a common cycle.
    if (samplerReady && (playing || masterGainSmooth >= 0.0002f))
    {
        samplerMidi.clear();
        samplerFifthMidi.clear();
        samplerOctMidi.clear();
        samplerMangleMidi.clear();

        if (playing)
        {
            respawnRoot  -= numSamples;
            respawnFifth -= numSamples;
            respawnOct   -= numSamples;

            if (respawnRoot  <= 0) respawnRoot  += spawnLayerVoice (samplerRoot,  samplerMidi,      currentMidiNote,  kCloudRoot);
            if (respawnFifth <= 0) respawnFifth += spawnLayerVoice (samplerFifth, samplerFifthMidi, currentMidiFifth, kCloudFifth);
            if (respawnOct   <= 0) respawnOct   += spawnLayerVoice (samplerOct,   samplerOctMidi,   currentMidiOct,   kCloudOct);

            // ── Mangle ghost spawn ─────────────────────────────────────────────
            // mangleGhostTimer always counts down; spawn only when mangle > 0.02
            // so the layer is fully silent at mangle=0 (timer resets keep it
            // firing at the long-interval end but never emit a voice).
            mangleGhostTimer -= numSamples;
            if (mangleGhostTimer <= 0)
            {
                // Interval: 15 s at mangle≈0 → 0.4 s at mangle=1
                const float baseInterval = juce::jmax (0.4f, 15.0f - mangleSmooth * 14.6f);
                const float jitter = 1.0f + (rng.nextFloat() * 2.0f - 1.0f) * 0.50f;
                mangleGhostTimer = juce::jmax (1, (int) (baseInterval * jitter * (float) currentSampleRate));

                if (mangleSmooth > 0.02f)
                    spawnMangleGhost (currentMidiNote);
            }
        }

        // ROOT
        samplerRoot.renderNextBlock (monoBuffer, samplerMidi, 0, numSamples);
        monoBuffer.applyGain (lfoGainRoot);

        // FIFTH (+7 semitones)
        monoLayerBuf.clear();
        samplerFifth.renderNextBlock (monoLayerBuf, samplerFifthMidi, 0, numSamples);
        monoBuffer.addFrom (0, 0, monoLayerBuf, 0, 0, numSamples, lfoGainFifth);

        // OCTAVE (+12 semitones)
        monoLayerBuf.clear();
        samplerOct.renderNextBlock (monoLayerBuf, samplerOctMidi, 0, numSamples);
        monoBuffer.addFrom (0, 0, monoLayerBuf, 0, 0, numSamples, lfoGainOct);

        // MANGLE ghost layer — short-lived harmonic hits from the damage pool.
        // Per-voice gain is set inside spawnMangleGhost() via MIDI velocity, so
        // render at unity gain (1.0f) and let the ADSR envelope handle shaping.
        // Voices ring out naturally through the reverb even when mangle is reduced,
        // so we always render this layer while the output is audible.
        monoLayerBuf.clear();
        samplerMangle.renderNextBlock (monoLayerBuf, samplerMangleMidi, 0, numSamples);
        monoBuffer.addFrom (0, 0, monoLayerBuf, 0, 0, numSamples, 1.0f);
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
        reverbSmooth = tau * reverbSmooth + (1.0f - tau) * reverbTarget;
        bloomSmooth  = tau * bloomSmooth  + (1.0f - tau) * bloomTarget;
        mangleSmooth = tau * mangleSmooth + (1.0f - tau) * mangleTarget;

        // Chop gate IIR — TC ≈ 5 ms (fast enough for a crisp chop, no DC click).
        // tau_chop = 1 − (1/220) ≈ 0.9955 at 44100 Hz.
        mangleChopGateSmooth = 0.9955f * mangleChopGateSmooth
                             + 0.0045f * mangleChopGate;

        // Gain target: 0 when OFF, otherwise vol with minimal bloom reduction.
        // dronez-juce-drone-wash-controls-v1: was × (1 – bloom×0.8) = 80% reduction.
        // Now × (1 – bloom×0.20) = 20% max reduction — pattern volume slider has authority.
        const float gainTarget_i = patternOn
                                       ? patternVolRaw * (1.0f - bloomSmooth * 0.20f)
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

            // mangleChopGateSmooth gates the pattern output:
            //   1.0 = fully open (normal); 0.0 = silent (chopped).
            // At mangle < 0.30 the gate stays open; above 0.30 it rhythmically
            // closes for 50–300 ms, fragmenting the melodic pulse while leaving
            // the drone bed untouched.
            mono[i] += 0.22f * env * patternGainSmooth * mangleChopGateSmooth
                     * (float) std::sin (patternPhase * juce::MathConstants<double>::twoPi);

            patternPhase += patternFrequency / currentSampleRate;
            if (patternPhase >= 1.0) patternPhase -= 1.0;
            --patternNoteSamples;
        }
    }

    // ── Reverb: update wet/dry from REVERB param + BLOOM macro ───────────────
    // reverb.setParameters() recalculates IIR coefficients — skip it when both
    // reverbSmooth and bloomSmooth are stable to avoid unnecessary CPU per block.
    // Threshold 0.001 on wet level is inaudible; both params change continuously
    // during sweeps so the guard won't suppress updates during active automation.
    //
    // dronez-juce-drone-wash-controls-v1 reverb formula:
    //   wet = reverbSmooth × 0.85 + bloomSmooth × 0.10
    //   dry = 1.0 − reverbSmooth × 0.55 − bloomSmooth × 0.15  (clamped ≥ 0.10)
    //
    // At REVERB=0.70, BLOOM=0:  wet=0.595, dry=0.615  — clearly atmospheric
    // At REVERB=1.00, BLOOM=0:  wet=0.850, dry=0.450  — very wet
    // At REVERB=0.00, BLOOM=0:  wet=0.000, dry=1.000  — completely dry
    // At REVERB=0.70, BLOOM=1:  wet=0.695, dry=0.465  — bloom deepens wash
    // At REVERB=1.00, BLOOM=1:  wet=0.950, dry=0.300  — fully washed
    {
        const float newWet = reverbSmooth * 0.85f + bloomSmooth * 0.10f;
        const float newDry = juce::jmax (0.10f, 1.0f - reverbSmooth * 0.55f - bloomSmooth * 0.15f);
        if (std::abs (newWet - lastWetLevel) > 0.001f)
        {
            auto rp     = reverb.getParameters();
            rp.wetLevel = newWet;
            rp.dryLevel = newDry;
            reverb.setParameters (rp);
            lastWetLevel = newWet;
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
