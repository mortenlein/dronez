/**
 * LoopingSamplerVoice.h — Dronez JUCE: looping sampler voice + sound wrapper.
 *
 * Two classes are defined here:
 *
 *   DronezSamplerSound — thin juce::SamplerSound subclass that exposes
 *     the two fields needed for correct pitch-shifted looping:
 *       midiRootNote     (private in SamplerSound — no public getter in JUCE 7.0.9)
 *       sourceSampleRate (private in SamplerSound — needed for pitch ratio)
 *     Usage in PluginProcessor: substitute DronezSamplerSound for juce::SamplerSound
 *     wherever samples are added to the Synthesiser.
 *
 *   LoopingSamplerVoice — juce::SynthesiserVoice that loops a DronezSamplerSound
 *     buffer continuously with a linear crossfade at the loop boundary.
 *
 * Loop mechanics (see detailed note below the class declarations):
 *
 *   xfadeLen   = min(16384, nSrc / 3)   source samples ≈ 372 ms at 44.1 kHz
 *   crossStart = nSrc - xfadeLen
 *
 *   p < crossStart  →  normal interpolated read of buffer[p]
 *   p >= crossStart →  alpha = (p - crossStart) / xfadeLen
 *                      output = buffer[p] * (1-alpha)               (tail out)
 *                             + buffer[p - crossStart] * alpha       (head in)
 *   p >= nSrc       →  p -= crossStart   (land at ~xfadeLen, past the blended head)
 *
 * Pitch formula (matches juce::SamplerVoice internal logic):
 *   pitchRatio = 2^((midiNote - midiRoot) / 12)  ×  sourceSampleRate / outputSampleRate
 *
 * No heap allocation in renderNextBlock.
 * Works with juce_audio_basics already linked (juce::ADSR is there).
 *
 * dronez-juce-living-drone-v1 additions:
 *   setNextStartOffset (float 0–1) — PluginProcessor calls this on each voice
 *     before injecting a note-on.  The voice reads it in startNote() and advances
 *     sourceSamplePosition by that fraction of the non-crossfade region, so layers
 *     begin playing at different points in the sample buffer.  This staggers the
 *     loop-crossfade boundaries across layers, hiding the repeat perception.
 *     Resets to 0.0 after each use so normal MIDI note-ons are unaffected.
 *
 *   setNextADSR (float attack, float release) — allows per-layer ADSR shaping
 *     so the fifth/sub layers swell in more slowly than the root, giving the
 *     drone a breath-in feel.  Resets to defaults (20 ms / 500 ms) after use.
 *
 * dronez-sample-pack-v1 additions:
 *   setNextSoundOverride (DronezSamplerSound*) — allows PluginProcessor to
 *     pre-select a specific sample variation before injecting the note-on.
 *     The voice uses this sound instead of the one passed by the Synthesiser in
 *     startNote(), enabling random round-robin variation selection at spawn time.
 *     Resets to nullptr after each use.  No heap allocation.
 *     If nullptr (default), the Synthesiser-assigned sound is used as before.
 *
 * Audio-thread safety: all setters are called from processBlock (audio thread)
 * before renderNextBlock — no cross-thread access.
 */

#pragma once
#include <JuceHeader.h>


//==============================================================================
// DronezSamplerSound
//
// Wraps juce::SamplerSound and exposes the two values that juce::SamplerSound
// keeps private in JUCE 7.0.9 but that LoopingSamplerVoice needs for accurate
// pitch-shifted looping.
//==============================================================================

class DronezSamplerSound  : public juce::SamplerSound
{
public:
    DronezSamplerSound (const juce::String&       name,
                        juce::AudioFormatReader&  reader,
                        const juce::BigInteger&   midiNotes,
                        int                       midiRoot,
                        double                    attackTimeSecs,
                        double                    releaseTimeSecs,
                        double                    maxSampleLengthSeconds)
        : juce::SamplerSound (name, reader, midiNotes, midiRoot,
                               attackTimeSecs, releaseTimeSecs, maxSampleLengthSeconds),
          midiRootNote     (midiRoot),
          sourceSampleRate (reader.sampleRate)   // public double on AudioFormatReader; stable after ctor
    {}

    int    getMidiRootNote()     const noexcept { return midiRootNote; }
    double getSourceSampleRate() const noexcept { return sourceSampleRate; }

private:
    int    midiRootNote;
    double sourceSampleRate;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DronezSamplerSound)
};


//==============================================================================
// LoopingSamplerVoice
//
// Replaces juce::SamplerVoice in the Dronez drone sampler.
// Reads audio data from a DronezSamplerSound and loops it continuously.
//==============================================================================

class LoopingSamplerVoice  : public juce::SynthesiserVoice
{
public:
    LoopingSamplerVoice() = default;

    //==========================================================================
    // Call BEFORE injecting the note-on MIDI event.  The voice will advance its
    // initial playback position by this fraction of the non-crossfade region so
    // layers begin at different loop offsets and their crossfades don't coincide.
    // Resets to 0.0f after each startNote() call.
    void setNextStartOffset (float normalised01) noexcept
    {
        pendingStartOffset01 = juce::jlimit (0.0f, 0.95f, normalised01);
    }

    // Call BEFORE injecting the note-on MIDI event.  Allows per-layer ADSR
    // shaping (e.g. a longer attack for the fifth/sub layers so the drone
    // breathes in rather than starting hard).  Resets to defaults after use.
    void setNextADSR (float attackSecs, float releaseSecs) noexcept
    {
        pendingAttack  = juce::jmax (0.001f, attackSecs);
        pendingRelease = juce::jmax (0.001f, releaseSecs);
    }

    // dronez-juce-drone-cloud-v1:
    // Call BEFORE injecting the note-on.  Gives this voice a finite lifetime:
    // after holdSecs from note start, the voice triggers its own ADSR release
    // and self-clears once the tail expires.  This is the heart of asynchronous
    // voice cycling — each voice plays a short overlapping span and disappears,
    // so no single sample-loop cycle is ever heard end-to-end.
    // Pass a negative value (the default) for an immortal sustain (legacy/MIDI).
    // Resets to immortal after each startNote().
    void setNextLifetime (float holdSecs) noexcept
    {
        pendingLifetimeSecs = holdSecs;
    }

    // Call BEFORE injecting the note-on.  Adds a small pitch offset in cents so
    // overlapping voices at the same MIDI note drift against each other, killing
    // any phase-locked "same sample restarting" perception and adding warmth.
    // Resets to 0 after each startNote().
    void setNextDetuneCents (float cents) noexcept
    {
        pendingDetuneCents = cents;
    }

    // dronez-sample-pack-v1:
    // Call BEFORE injecting the note-on.  Overrides which DronezSamplerSound this
    // voice plays, bypassing the Synthesiser's automatic sound-selection logic.
    // Used by PluginProcessor::spawnLayerVoice to pick a random variation from the
    // loaded set for this note slot — enabling round-robin variation selection
    // without any structural change to the Synthesiser's voice routing.
    //
    // The pointer must remain valid for the voice's lifetime (guaranteed: sounds
    // are owned by the Synthesiser via ref-counted Ptrs and outlive all voices).
    // Resets to nullptr after each startNote().
    void setNextSoundOverride (DronezSamplerSound* s) noexcept
    {
        pendingSoundOverride = s;
    }

    //==========================================================================
    bool canPlaySound (juce::SynthesiserSound* sound) override
    {
        // Accept any SamplerSound — DronezSamplerSound is a subclass of SamplerSound
        return dynamic_cast<juce::SamplerSound*>(sound) != nullptr;
    }

    //==========================================================================
    void startNote (int                     midiNoteNumber,
                    float                   velocity,
                    juce::SynthesiserSound* sound,
                    int  /*currentPitchWheelPosition*/) override
    {
        // dronez-sample-pack-v1: if a sound override was pre-set by the spawner,
        // use it instead of the Synthesiser-assigned sound.  This is how random
        // variation selection works — the spawner picks a variation and sets it on
        // all voices; the one that receives this startNote() uses it.
        if (pendingSoundOverride != nullptr)
        {
            playingSound        = pendingSoundOverride;
            pendingSoundOverride = nullptr;
        }
        else
        {
            playingSound = dynamic_cast<DronezSamplerSound*>(sound);
        }

        if (playingSound == nullptr) return;

        noteGain = velocity;

        // ── Start position ────────────────────────────────────────────────────
        // If a start offset was requested (by PluginProcessor for layer stagger),
        // advance into the non-crossfade region of the buffer so this layer's
        // loop boundary is displaced from other layers.
        sourceSamplePosition = 0.0;
        if (pendingStartOffset01 > 0.0f)
        {
            const auto* audioBuf = playingSound->getAudioData();
            if (audioBuf != nullptr)
            {
                const int nSrc       = audioBuf->getNumSamples();
                const int xfadeLen   = std::min (16384, nSrc / 3);
                const int crossStart = nSrc - xfadeLen;
                sourceSamplePosition = (double) (int) (pendingStartOffset01 * (float) crossStart);
            }
        }
        pendingStartOffset01 = 0.0f;   // consume and reset

        // ── Pitch ratio ────────────────────────────────────────────────────────
        // Mirrors the formula used inside juce::SamplerVoice:
        //   pow(2, (note - root) / 12) × sourceSR / outputSR
        const double semitones = (double) (midiNoteNumber - playingSound->getMidiRootNote());
        const double srcRate   = playingSound->getSourceSampleRate();
        const double outRate   = getSampleRate();
        pitchRatio = std::pow (2.0, semitones / 12.0)
                     * ((outRate > 0.0 && srcRate > 0.0) ? (srcRate / outRate) : 1.0);

        // Per-voice detune (cents) — applied multiplicatively to the pitch ratio.
        if (pendingDetuneCents != 0.0f)
            pitchRatio *= std::pow (2.0, (double) pendingDetuneCents / 1200.0);
        pendingDetuneCents = 0.0f;   // consume and reset

        // Finite lifetime: convert holdSecs to a sample countdown.
        // Negative → immortal (legacy MIDI sustain).  Counted from note start;
        // when it reaches zero the voice releases itself in renderNextBlock.
        lifeSamples = (pendingLifetimeSecs >= 0.0f)
                          ? (int) (pendingLifetimeSecs * getSampleRate())
                          : -1;
        pendingLifetimeSecs = -1.0f;   // consume and reset to immortal

        // ── ADSR ───────────────────────────────────────────────────────────────
        juce::ADSR::Parameters ep;
        ep.attack  = pendingAttack;    // defaults 20 ms; overridden per layer
        ep.decay   = 0.0f;
        ep.sustain = 1.0f;
        ep.release = pendingRelease;   // defaults 500 ms
        adsr.setParameters (ep);
        adsr.setSampleRate (getSampleRate());
        adsr.noteOn();

        // Reset pending ADSR to defaults so undecorated note-ons work normally
        pendingAttack  = 0.02f;
        pendingRelease = 0.5f;
    }

    //==========================================================================
    void stopNote (float /*velocity*/, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            adsr.noteOff();   // release phase; voice self-clears when envelope expires
        }
        else
        {
            clearCurrentNote();
            playingSound         = nullptr;
            sourceSamplePosition = 0.0;
            lifeSamples          = -1;
            adsr.reset();
        }
    }

    //==========================================================================
    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                          int startSample,
                          int numSamples) override
    {
        if (playingSound == nullptr) return;

        const auto* audioBuf = playingSound->getAudioData();
        if (audioBuf == nullptr) return;

        const int nSrc = audioBuf->getNumSamples();
        const int nCh  = audioBuf->getNumChannels();
        if (nSrc < 4) return;

        // Crossfade window: last xfadeLen source samples blend into the first xfadeLen.
        // min(16384, nSrc/3) ≈ 372 ms at 44.1 kHz — long enough to mask loop seams
        // in sustained cello material without consuming more than 1/3 of the buffer.
        const int xfadeLen   = std::min (16384, nSrc / 3);
        const int crossStart = nSrc - xfadeLen;
        const int outCh      = outputBuffer.getNumChannels();

        const float* chL = audioBuf->getReadPointer (0);
        const float* chR = (nCh > 1) ? audioBuf->getReadPointer (1) : chL;

        while (--numSamples >= 0)
        {
            // Finite-lifetime auto-release: once the hold span elapses, begin the
            // ADSR release so this voice fades out and self-clears.  Decorrelated
            // spawn timing means each layer's voices release at different moments.
            if (lifeSamples > 0)
            {
                if (--lifeSamples == 0)
                    adsr.noteOff();
            }

            const float envGain = adsr.getNextSample() * noteGain;
            float sL, sR;

            if (sourceSamplePosition < (double) crossStart)
            {
                // ── Normal region ────────────────────────────────────────────
                sL = interp (chL, nSrc, sourceSamplePosition);
                sR = interp (chR, nSrc, sourceSamplePosition);
            }
            else
            {
                // ── Crossfade region ─────────────────────────────────────────
                // alpha: 0 at crossStart → 1 at nSrc
                const float  alpha   = (float) ((sourceSamplePosition - crossStart)
                                                 / (double) xfadeLen);
                const float  fadeOut = 1.0f - alpha;
                const float  fadeIn  = alpha;
                const double headPos = sourceSamplePosition - (double) crossStart;

                sL = interp (chL, nSrc, sourceSamplePosition) * fadeOut
                   + interp (chL, nSrc, headPos)               * fadeIn;
                sR = interp (chR, nSrc, sourceSamplePosition) * fadeOut
                   + interp (chR, nSrc, headPos)               * fadeIn;
            }

            sL *= envGain;
            sR *= envGain;

            if (outCh >= 1) outputBuffer.addSample (0, startSample, sL);
            if (outCh >= 2) outputBuffer.addSample (1, startSample, sR);
            ++startSample;

            // Advance and loop.
            // Wrap condition: position has consumed the entire source buffer.
            // New position = xfadeLen + overshoot — we skip the head that was
            // already faded in during the crossfade region.
            sourceSamplePosition += pitchRatio;
            if (sourceSamplePosition >= (double) nSrc)
                sourceSamplePosition -= (double) crossStart;

            // Release envelope expired — self-clear
            if (! adsr.isActive())
            {
                clearCurrentNote();
                playingSound = nullptr;
                break;
            }
        }
    }

    //==========================================================================
    void pitchWheelMoved (int) override {}
    void controllerMoved  (int, int) override {}

private:
    // Linear interpolation at fractional source position pos.
    // Upper bound is clamped to avoid out-of-range reads at the very end of the buffer.
    static float interp (const float* data, int len, double pos) noexcept
    {
        const int   i0 = (int) pos;
        const int   i1 = (i0 + 1 < len) ? (i0 + 1) : (len - 1);
        const float f  = (float) (pos - (double) i0);
        return data[i0] + f * (data[i1] - data[i0]);
    }

    DronezSamplerSound*  playingSound         = nullptr;
    double               sourceSamplePosition = 0.0;
    double               pitchRatio           = 1.0;
    float                noteGain             = 1.0f;
    juce::ADSR           adsr;

    // Pending one-shot overrides consumed in startNote() and reset to defaults.
    float               pendingStartOffset01  = 0.0f;    // 0 = head of buffer
    float               pendingAttack         = 0.02f;   // seconds
    float               pendingRelease        = 0.5f;    // seconds
    float               pendingDetuneCents    = 0.0f;    // cents
    float               pendingLifetimeSecs   = -1.0f;   // <0 = immortal
    // dronez-sample-pack-v1: nullptr = use Synthesiser-assigned sound (default path)
    DronezSamplerSound* pendingSoundOverride  = nullptr;

    // Active-voice finite lifetime countdown (samples).  -1 = immortal.
    int   lifeSamples          = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopingSamplerVoice)
};
