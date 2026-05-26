/**
 * PatternEngine.js
 *
 * Plays melodic/rhythmic patterns over the drone using Tone.js.
 *
 * Runtime assumptions:
 *  - initSampler() must be called after Tone.start() (i.e. after a user gesture).
 *  - markReady() should be called once Tone.loaded() resolves so the engine
 *    knows samples are buffered and ready to play.
 *  - start() / stop() are safe to call at any time after initSampler().
 *  - PatternEngine shares Tone.Transport with DroneEngine.
 *    Stopping the drone (which calls Transport.stop()) will silence the pattern.
 *    Call restartPartIfPlaying() after the drone's Transport.start() to resume.
 *
 * JUCE migration note:
 *  - Pattern definition is data-only (patternPresets.js).
 *  - rootNote + interval model maps directly to MIDI note calculation.
 *  - volume/rate/humanize/bloom are named parameters for easy automation.
 */

import * as Tone from 'tone';
import { celloSamples }   from './sampleManifest.js';
import { patternPresets } from './patternPresets.js';

const State = { IDLE: 'IDLE', LOADING: 'LOADING', READY: 'READY', PLAYING: 'PLAYING' };

class PatternEngine {
  constructor() {
    this._state   = State.IDLE;
    this._sampler = null;
    this._part    = null;
    this._preset  = null;   // current preset key

    // ── Output chain: gain → chopGain → bloom reverb → destination ───────
    // _chopGain sits before _bloomVerb so chop gates the dry signal while
    // reverb tail breathes on between cuts (matches DroneEngine behaviour).
    this._gainNode  = new Tone.Gain(0.5);
    this._chopGain  = new Tone.Gain(1);   // Gating point for chop / stutter
    this._bloomVerb = new Tone.Reverb({ decay: 4, wet: 0.2 });
    this._gainNode.chain(this._chopGain, this._bloomVerb, Tone.getDestination());

    // ── Chop state ───────────────────────────────────────────────────────────
    this._chopLFO     = null;
    this._chopTimeout = null;
    this._isChopping  = false;

    // ── Named performance parameters ──────────────────────────────────────
    this.volume   = 0.5;   // 0–1
    this.rate     = 1.0;   // speed multiplier; 2 = twice as fast
    this.humanize = 0.0;   // 0–1 timing/velocity randomisation
    this.bloom    = 0.2;   // 0–1 → maps to reverb wet 0–0.8
    this.rootNote = 'G2';  // Tone.js note string
  }

  // ── State accessors ─────────────────────────────────────────────────────

  get isReady()   { return this._state === State.READY   || this._state === State.PLAYING; }
  get isPlaying() { return this._state === State.PLAYING; }

  // ── Init ────────────────────────────────────────────────────────────────

  /**
   * Create the sampler (no await needed — buffers load in background).
   * Tone.loaded() in the caller covers these buffers.
   */
  initSampler() {
    if (this._sampler) return;
    this._state   = State.LOADING;
    this._sampler = new Tone.Sampler({
      urls:    celloSamples.urls,
      baseUrl: celloSamples.baseUrl,
    });
    this._sampler.connect(this._gainNode);
  }

  /** Call once Tone.loaded() resolves to unlock start(). */
  markReady() {
    if (this._state === State.LOADING) this._state = State.READY;
  }

  // ── Playback ─────────────────────────────────────────────────────────────

  /**
   * Start a named preset.
   * @param {string} presetName  Key from patternPresets
   * @returns {boolean}          false if engine not ready or preset unknown
   */
  start(presetName) {
    if (!this.isReady) return false;
    const preset = patternPresets[presetName];
    if (!preset) return false;

    this._stopPart();
    this._preset = presetName;
    this._buildAndStartPart(preset);
    this._state  = State.PLAYING;
    return true;
  }

  /** Stop pattern playback and release held notes. */
  stop() {
    this._stopPart();
    if (this._sampler) {
      try { this._sampler.releaseAll(); } catch (_) {}
    }
    if (this._state === State.PLAYING) this._state = State.READY;
  }

  /**
   * Rebuild and restart the Part on the current Transport timeline.
   * Call this after DroneEngine restarts Tone.Transport, otherwise
   * previously cancelled events will leave the pattern silent.
   */
  restartPartIfPlaying() {
    if (this._state !== State.PLAYING || !this._preset) return;
    const preset = patternPresets[this._preset];
    if (preset) this._buildAndStartPart(preset);
  }

  // ── Parameter setters ────────────────────────────────────────────────────

  setRootNote(note) {
    this.rootNote = note;
    // rootNote is read inside the Part callback at trigger time; no rebuild needed.
  }

  setVolume(val) {
    this.volume = Math.max(0, Math.min(1, val));
    this._applyBloom(); // respects current bloom when volume changes
  }

  /** @param {number} val  0.25–4.0 */
  setRate(val) {
    this.rate = Math.max(0.25, Math.min(4, val));
    if (this._state === State.PLAYING && this._preset) {
      const preset = patternPresets[this._preset];
      if (preset) this._buildAndStartPart(preset);
    }
  }

  /** @param {number} val  0–1 */
  setHumanize(val) {
    this.humanize = Math.max(0, Math.min(1, val));
    // Applied at trigger time; no rebuild needed.
  }

  /**
   * Set bloom amount (0–1).
   *
   * Bloom effects on PatternEngine:
   *  - Reverb wet rises (pattern blurs into wash)
   *  - Output volume fades toward 30 % of user-set volume (rhythm dissolves)
   *
   * Volume changes via setVolume() also call _applyBloom(), so moving the
   * volume slider while bloom is high gives a correctly scaled result.
   *
   * @param {number} val  0–1
   */
  setBloom(val) {
    this.bloom = Math.max(0, Math.min(1, val));
    this._applyBloom();
  }

  // ── Chop / Gate ──────────────────────────────────────────────────────────

  /**
   * Gate the pattern output at the given interval.
   * Mirrors DroneEngine.startChop() so both targets behave consistently.
   *
   * Fixed mode: square LFO drives _chopGain so the pattern stutters evenly.
   * Random mode: random on/off timing for irregular gating.
   *
   * _chopGain sits before _bloomVerb, so each cut lets the reverb tail
   * breathe on — same behaviour as the drone chop.
   *
   * @param {number} intervalSeconds  Base chop period in seconds (0.05–2.0)
   * @param {'fixed'|'random'} mode
   */
  startChop(intervalSeconds = 0.25, mode = 'fixed') {
    this.stopChop();
    if (!this.isReady) return;
    this._isChopping = true;

    if (mode === 'fixed') {
      const freq = 0.5 / Math.max(0.04, intervalSeconds);
      this._chopLFO = new Tone.LFO({ type: 'square', frequency: freq, min: 0, max: 1, phase: 90 })
        .connect(this._chopGain.gain)
        .start();
    } else {
      const minI = Math.max(0.04, intervalSeconds * 0.08);
      const maxI = intervalSeconds;
      let chopState = true;

      const reschedule = () => {
        if (!this._isChopping) return;
        chopState = !chopState;
        this._chopGain.gain.rampTo(chopState ? 1 : 0, 0.008);
        const nextMs = (minI + Math.random() * (maxI - minI)) * 1000;
        this._chopTimeout = setTimeout(reschedule, nextMs);
      };

      this._chopTimeout = setTimeout(
        reschedule,
        (minI + Math.random() * maxI) * 1000
      );
    }
  }

  /** Stop chop and restore full output gain. */
  stopChop() {
    if (this._chopLFO) {
      try { this._chopLFO.stop(); this._chopLFO.dispose(); } catch (_) {}
      this._chopLFO = null;
    }
    if (this._chopTimeout) {
      clearTimeout(this._chopTimeout);
      this._chopTimeout = null;
    }
    if (this._chopGain?.gain) {
      this._chopGain.gain.cancelScheduledValues(Tone.now());
      this._chopGain.gain.rampTo(1, 0.05);
    }
    this._isChopping = false;
  }

  // ── Private ────────────────────────────────────────────────────────────

  _applyBloom() {
    if (this._bloomVerb) {
      this._bloomVerb.wet.rampTo(this.bloom * 0.8, 0.3);
    }
    // At bloom = 1 pattern plays at 30 % of user volume; rhythm dissolves
    const volBlend = this.volume * (1 - this.bloom * 0.7);
    if (this._gainNode) {
      this._gainNode.gain.rampTo(Math.max(0.01, volBlend), 0.3);
    }
  }

  // ── Internal ─────────────────────────────────────────────────────────────

  _stopPart() {
    if (this._part) {
      try { this._part.stop(); this._part.dispose(); } catch (_) {}
      this._part = null;
    }
  }

  _buildAndStartPart(preset) {
    this._stopPart();

    // Scale step times by the rate multiplier (higher rate → shorter scaled times)
    const events = preset.steps.map(step => {
      const rawSecs    = Tone.Time(step.time).toSeconds();
      const scaledSecs = rawSecs / Math.max(0.1, this.rate);
      return [scaledSecs, step];
    });

    this._part = new Tone.Part((audioTime, step) => {
      if (!this._sampler) return;

      // Probability gate
      const prob = step.probability !== undefined ? step.probability : 1;
      if (Math.random() > prob) return;

      // Note = root + interval semitones + octave shift
      let note;
      try {
        const rootFreq = Tone.Frequency(this.rootNote);
        const semis    = (step.interval || 0) + (step.octave || 0) * 12;
        note           = rootFreq.transpose(semis).toNote();
      } catch (_) {
        note = this.rootNote; // fallback to root on parse error
      }

      // Humanize timing (±40 ms max, scaled by humanize amount)
      const jitter   = this.humanize > 0
        ? (Math.random() - 0.5) * this.humanize * 0.08
        : 0;
      const playTime = audioTime + jitter;

      // Humanize velocity (±20 % randomisation)
      const velBase  = step.velocity !== undefined ? step.velocity : 0.5;
      const velJit   = this.humanize * (Math.random() - 0.5) * 0.4;
      const vel      = Math.max(0.05, Math.min(1, velBase + velJit));

      const dur      = step.duration || '8n';

      try {
        this._sampler.triggerAttackRelease(note, dur, playTime, vel);
      } catch (_) { /* ignore timing edge cases */ }
    }, events);

    this._part.loop    = true;
    const loopSecs     = Tone.Time(preset.loopEnd || '2m').toSeconds() / Math.max(0.1, this.rate);
    this._part.loopEnd = loopSecs;
    this._part.start(0);
  }
}

export const patternEngine = new PatternEngine();
