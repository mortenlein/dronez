import * as Tone from 'tone';

const EngineState = {
  UNINITIALIZED: 'UNINITIALIZED',
  LOADING: 'LOADING',
  READY: 'READY',
  PLAYING: 'PLAYING',
  ERROR: 'ERROR'
};

class DroneEngine {
  constructor() {
    this.state = EngineState.UNINITIALIZED;
    this.cleanupRegistry = [];
    this.sampler = null;
    this.loop = null;
    this.ghostLoop = null;

    // ── Core FX Nodes ───────────────────────────────────────────────────
    this.filter     = new Tone.Filter({ type: "lowpass", frequency: 1200, rolloff: -12 });
    this.dist       = new Tone.Distortion({ distortion: 0, wet: 0 });
    this.bitCrusher = new Tone.BitCrusher({ bits: 8, wet: 0 });
    this.phaser     = new Tone.Phaser({ frequency: 0.12, octaves: 3, baseFrequency: 350, wet: 0 });
    this.vibrato    = new Tone.Vibrato({ frequency: 0.5, depth: 0.15, wet: 0 });
    this.eq         = new Tone.EQ3(0, 0, 0);
    this.chorus     = new Tone.Chorus({ frequency: 0.1, delayTime: 5, depth: 0.5, wet: 0.2 });
    this.autoPanner = new Tone.AutoPanner({ frequency: 0.05, depth: 0.4 });
    this.widener    = new Tone.StereoWidener(0.8);
    this.chopGain   = new Tone.Gain(1);   // Gating point for chop / stutter mode
    this.pingPong   = new Tone.PingPongDelay({ delayTime: 0.3, feedback: 0.3, wet: 0 });
    this.reverb     = new Tone.Reverb({ decay: 25, preDelay: 0.2, wet: 0.7 });

    // ── Master Safety Stage ──────────────────────────────────────────────
    this.masterGain = new Tone.Gain(0.3);
    this.limiter    = new Tone.Limiter(-10);

    // ── Signal Chain ─────────────────────────────────────────────────────
    // chopGain sits before pingPong + reverb so stutter breathes through the wash
    this.filter.chain(
      this.dist,
      this.bitCrusher,
      this.phaser,
      this.vibrato,
      this.eq,
      this.chorus,
      this.autoPanner,
      this.widener,
      this.chopGain,
      this.pingPong,
      this.reverb,
      this.masterGain,
      this.limiter,
      Tone.getDestination()
    );

    // ── Layer Gain Stages ─────────────────────────────────────────────────
    this.layer1Gain     = new Tone.Gain(0).connect(this.filter);
    this.layer2Gain     = new Tone.Gain(0).connect(this.filter);
    this.subGain        = new Tone.Gain(0).connect(this.filter);
    this.octaveGain     = new Tone.Gain(0).connect(this.filter);
    this.powerFifthGain = new Tone.Gain(0).connect(this.filter);
    this.ghostGain      = new Tone.Gain(0).connect(this.filter);

    // ── Chop State ────────────────────────────────────────────────────────
    this.chopLFO      = null;
    this._chopTimeout = null;
    this.isChopping   = false;

    // ── Crescendo State ───────────────────────────────────────────────────
    this._crescendoTimeout      = null;
    this._crescendoDistInterval = null;
    this._crescendoFadeTimeout  = null;
    this.isCrescendoing         = false;
    this._crescendoStartGain    = 0.3;
  }

  get isLoaded() {
    return this.state === EngineState.READY || this.state === EngineState.PLAYING;
  }

  // ──────────────────────────────────────────────────────────────────────────
  async start() {
    if (this.state !== EngineState.UNINITIALIZED && this.state !== EngineState.ERROR) return true;
    this.state = EngineState.LOADING;
    try {
      await Tone.start();

      // Re-establish chain after AudioContext resumes
      this.filter.chain(
        this.dist,
        this.bitCrusher,
        this.phaser,
        this.vibrato,
        this.eq,
        this.chorus,
        this.autoPanner,
        this.widener,
        this.chopGain,
        this.pingPong,
        this.reverb,
        this.masterGain,
        this.limiter,
        Tone.getDestination()
      );

      [this.layer1Gain, this.layer2Gain, this.subGain, this.octaveGain, this.powerFifthGain, this.ghostGain]
        .forEach(g => g.connect(this.filter));

      this.chorus.start();
      this.autoPanner.start();
      // Note: Phaser has no .start() — its internal LFOs start automatically on construction

      this.sampler = new Tone.Sampler({
        urls: { C2: "C2.mp3", G2: "G2.mp3", C3: "C3.mp3", G3: "G3.mp3", C4: "C4.mp3" },
        baseUrl: "https://raw.githubusercontent.com/nbrosowsky/tonejs-instruments/master/samples/cello/"
      });

      [this.layer1Gain, this.layer2Gain, this.subGain, this.octaveGain, this.powerFifthGain, this.ghostGain]
        .forEach(g => this.sampler.connect(g));

      await Tone.loaded();
      this.state = EngineState.READY;
      return true;
    } catch (e) {
      this.state = EngineState.ERROR;
      return false;
    }
  }

  // ──────────────────────────────────────────────────────────────────────────
  playDrone(note = "G2", useHarmonics = false, useGhosts = false) {
    if (this.state === EngineState.ERROR) this.state = EngineState.READY;
    if (this.state !== EngineState.READY && this.state !== EngineState.PLAYING) return;
    this.stopDrone();
    this.state = EngineState.PLAYING;

    const compensation = useHarmonics ? 0.18 : 0.35;
    this.masterGain.gain.rampTo(compensation, 0.5);
    this._crescendoStartGain = compensation;

    const baseFreq   = Tone.Frequency(note);
    const fifth      = baseFreq.transpose(7).toNote();
    const subNote    = baseFreq.transpose(-12).toNote();
    const octavePlus = baseFreq.transpose(12).toNote();
    const powerFifth = baseFreq.transpose(19).toNote();

    try {
      this.loop = new Tone.Loop((time) => {
        this.triggerSampleCycle(time, note, fifth, subNote, octavePlus, powerFifth, useHarmonics);
      }, "2n").start(0);

      this.ghostLoop = new Tone.Loop((time) => {
        if (useGhosts && Math.random() > 0.6) {
          const ghostNote = baseFreq.transpose(24 + (Math.random() > 0.5 ? 7 : 0)).toNote();
          const delay = Math.random() * 2;
          this.sampler.triggerAttack(ghostNote, time + delay);
          this.ghostGain.gain.cancelScheduledValues(time);
          this.ghostGain.gain.setValueAtTime(0, time);
          this.ghostGain.gain.linearRampToValueAtTime(0.05 + Math.random() * 0.05, time + delay + 2);
          this.ghostGain.gain.linearRampToValueAtTime(0, time + delay + 6);
        }
      }, "4m").start(0);

      Tone.Transport.start();

      const lfos = [];
      if (this.layer1Gain?.gain)     lfos.push(new Tone.LFO(0.03, 0.1, 0.25).connect(this.layer1Gain.gain).start());
      if (this.layer2Gain?.gain)     lfos.push(new Tone.LFO(0.045, 0.08, 0.2).connect(this.layer2Gain.gain).start());
      if (this.subGain?.gain)        lfos.push(new Tone.LFO(0.025, 0.1, 0.25).connect(this.subGain.gain).start());
      if (this.octaveGain?.gain)     lfos.push(new Tone.LFO(0.035, 0.05, 0.1).connect(this.octaveGain.gain).start());
      if (this.powerFifthGain?.gain) lfos.push(new Tone.LFO(0.05, 0.05, 0.1).connect(this.powerFifthGain.gain).start());

      this.cleanupRegistry.push(...lfos);
    } catch (e) {
      this.state = EngineState.ERROR;
      this.stopDrone();
    }
  }

  triggerSampleCycle(time, note, fifth, subNote, octavePlus, powerFifth, useHarmonics) {
    if (!this.sampler || this.state !== EngineState.PLAYING) return;

    this.sampler.triggerAttack(note, time);
    this.sampler.triggerAttack(fifth, time + 0.1);
    this.sampler.triggerAttack(subNote, time + 0.2);
    if (useHarmonics) {
      this.sampler.triggerAttack(octavePlus, time + 0.3);
      this.sampler.triggerAttack(powerFifth, time + 0.4);
    }

    const fadeTime = 1;
    this.layer1Gain.gain.setTargetAtTime(0.2, time, fadeTime);
    this.layer2Gain.gain.setTargetAtTime(0.15, time, fadeTime);
    this.subGain.gain.setTargetAtTime(0.2, time, fadeTime);
    if (useHarmonics) {
      this.octaveGain.gain.setTargetAtTime(0.1, time, fadeTime);
      this.powerFifthGain.gain.setTargetAtTime(0.08, time, fadeTime);
    }
  }

  stopDrone() {
    this.stopChop();
    this.stopCrescendo();
    if (this.loop)      { this.loop.stop().dispose();      this.loop = null; }
    if (this.ghostLoop) { this.ghostLoop.stop().dispose(); this.ghostLoop = null; }
    Tone.Transport.stop();
    Tone.Transport.cancel();
    if (this.sampler) this.sampler.releaseAll();
    const now = Tone.now();
    [this.layer1Gain, this.layer2Gain, this.subGain, this.octaveGain, this.powerFifthGain, this.ghostGain]
      .forEach(gain => {
        if (gain?.gain) {
          gain.gain.cancelScheduledValues(now);
          gain.gain.rampTo(0.001, 8);
        }
      });
    const registryToClean = [...this.cleanupRegistry];
    this.cleanupRegistry = [];
    setTimeout(() => {
      registryToClean.forEach(node => { try { node.stop(); node.dispose(); } catch (e) {} });
    }, 8500);
    if (this.state === EngineState.PLAYING) this.state = EngineState.READY;
  }

  // ── Existing Controls ──────────────────────────────────────────────────

  setWash(val) {
    if (this.state === EngineState.UNINITIALIZED) return;
    this.reverb.wet.rampTo(0.3 + (val * 0.6), 0.1);
    this.reverb.decay = 10 + (val * 40);
    this.filter.frequency.rampTo(4000 - (val * 3700), 0.1);
    this.chorus.wet.rampTo(val * 0.4, 0.1);
  }

  setGrit(val) {
    if (this.state === EngineState.UNINITIALIZED) return;
    this.dist.wet.rampTo(val * 0.6, 0.1);
    this.dist.distortion = val * 0.4;
  }

  setPreset(presetName) {
    if (this.state === EngineState.UNINITIALIZED) return;
    const fade = 1;

    // Always reset new effect nodes first, presets re-enable what they need
    this.phaser.wet.rampTo(0, fade);
    this.bitCrusher.wet.rampTo(0, fade);

    switch (presetName) {
      case 'lush':
        this.eq.low.rampTo(0, fade);
        this.eq.mid.rampTo(0, fade);
        this.eq.high.rampTo(0, fade);
        this.vibrato.wet.rampTo(0, fade);
        break;

      case 'lofi':
        this.eq.low.rampTo(-15, fade);
        this.eq.mid.rampTo(2, fade);
        this.eq.high.rampTo(-20, fade);
        this.vibrato.frequency.value = 0.5;
        this.vibrato.wet.rampTo(0.4, fade);
        this.bitCrusher.bits = 8;
        this.bitCrusher.wet.rampTo(0.15, fade);
        break;

      case 'radio':
        this.eq.low.rampTo(-40, fade);
        this.eq.mid.rampTo(4, fade);
        this.eq.high.rampTo(-30, fade);
        this.vibrato.wet.rampTo(0, fade);
        break;

      // ── NEW PRESETS ──────────────────────────────────────────────────

      case 'space':
        // Scooped mids, phaser shimmer — deep cosmic field
        this.eq.low.rampTo(-4, fade);
        this.eq.mid.rampTo(-8, fade);
        this.eq.high.rampTo(-6, fade);
        this.vibrato.wet.rampTo(0.08, fade);
        this.phaser.frequency.value = 0.15;
        this.phaser.wet.rampTo(0.5, fade);
        break;

      case 'dark':
        // Heavy low-shelf, decimated highs, digital decay — subterranean menace
        this.eq.low.rampTo(5, fade);
        this.eq.mid.rampTo(-5, fade);
        this.eq.high.rampTo(-22, fade);
        this.vibrato.wet.rampTo(0, fade);
        this.bitCrusher.bits = 5;
        this.bitCrusher.wet.rampTo(0.4, fade);
        break;

      case 'bright':
        // Air shelf + low cut — clean overtone shimmer
        this.eq.low.rampTo(-12, fade);
        this.eq.mid.rampTo(2, fade);
        this.eq.high.rampTo(5, fade);
        this.vibrato.wet.rampTo(0, fade);
        break;
    }
  }

  // ── New FX Controls ───────────────────────────────────────────────────

  setPhaser(wet) {
    if (this.state === EngineState.UNINITIALIZED) return;
    this.phaser.wet.rampTo(wet, 0.2);
  }

  /** bits: 1–16  wet: 0–1 */
  setBitCrusher(bits, wet) {
    if (this.state === EngineState.UNINITIALIZED) return;
    this.bitCrusher.bits = Math.max(1, Math.min(16, Math.round(bits)));
    this.bitCrusher.wet.rampTo(wet, 0.1);
  }

  /** delayTime: seconds  feedback: 0–1  wet: 0–1 */
  setPingPongDelay(delayTime, feedback, wet) {
    if (this.state === EngineState.UNINITIALIZED) return;
    this.pingPong.delayTime.rampTo(delayTime, 0.2);
    this.pingPong.feedback.rampTo(feedback, 0.2);
    this.pingPong.wet.rampTo(wet, 0.2);
  }

  // ── Chop / Stutter Mode ────────────────────────────────────────────────

  /**
   * Activates chop (stutter/gate) mode.
   * @param {number} intervalSeconds  Base chop period in seconds (0.05–2.0)
   * @param {'fixed'|'random'} mode
   *
   * chopGain sits before pingPong+reverb so each chop gate spawns a new reverb
   * breath — the wash continues between cuts rather than hard-gating to silence.
   */
  startChop(intervalSeconds = 0.25, mode = 'fixed') {
    this.stopChop();
    if (this.state === EngineState.UNINITIALIZED) return;
    this.isChopping = true;

    if (mode === 'fixed') {
      // Square LFO: 0→1 at double frequency so each half-cycle = one interval
      const freq = 0.5 / Math.max(0.04, intervalSeconds);
      this.chopLFO = new Tone.LFO({ type: 'square', frequency: freq, min: 0, max: 1, phase: 90 })
        .connect(this.chopGain.gain)
        .start();
    } else {
      // Random mode: unpredictable on/off timing
      const minI = Math.max(0.04, intervalSeconds * 0.08);
      const maxI = intervalSeconds;
      let chopState = true;

      const reschedule = () => {
        if (!this.isChopping) return;
        chopState = !chopState;
        this.chopGain.gain.rampTo(chopState ? 1 : 0, 0.008);
        const nextMs = (minI + Math.random() * (maxI - minI)) * 1000;
        this._chopTimeout = setTimeout(reschedule, nextMs);
      };

      this._chopTimeout = setTimeout(reschedule, (minI + Math.random() * maxI) * 1000);
    }
  }

  stopChop() {
    if (this.chopLFO) {
      try { this.chopLFO.stop(); this.chopLFO.dispose(); } catch (e) {}
      this.chopLFO = null;
    }
    if (this._chopTimeout) {
      clearTimeout(this._chopTimeout);
      this._chopTimeout = null;
    }
    if (this.chopGain?.gain) {
      this.chopGain.gain.cancelScheduledValues(Tone.now());
      this.chopGain.gain.rampTo(1, 0.05);
    }
    this.isChopping = false;
  }

  // ── Crescendo / Overdrive Arc ─────────────────────────────────────────

  /**
   * Begins a three-phase build toward a peak overdrive crack, followed by a
   * dramatic fade-out.
   *
   * Phase 1 (0→50%):  slow swell, filter opens, gentle dist creep
   * Phase 2 (50→75%): pressure builds, dist thickens, gain climbs
   * Phase 3 (75→100%): full overdrive, filter wide open, master clips into limiter
   * PEAK:             slam to 1.0, then 3.5s linear fade-out
   *
   * @param {number}   durationSeconds  Total ramp time before the peak crack (5–120)
   * @param {Function} onPeak           Called at the moment of peak crack
   * @param {Function} onComplete       Called after the fade-out finishes
   * @returns {boolean} false if drone is not currently playing
   */
  startCrescendo(durationSeconds = 30, onPeak = null, onComplete = null) {
    if (this.state !== EngineState.PLAYING) return false;
    this.stopCrescendo(true); // clear any previous schedule silently
    this.isCrescendoing = true;

    const startTime = Tone.now();
    const midPoint  = durationSeconds * 0.5;
    const threeQ    = durationSeconds * 0.75;
    const sg        = this.masterGain.gain.value;
    this._crescendoStartGain = sg;

    // ── Anchor all parameters at their current values before automating ──
    this.masterGain.gain.setValueAtTime(sg, startTime);
    this.dist.wet.setValueAtTime(this.dist.wet.value, startTime);

    // ── Multi-segment ramp: masterGain ───────────────────────────────────
    this.masterGain.gain.linearRampToValueAtTime(sg * 1.6,  startTime + midPoint);
    this.masterGain.gain.linearRampToValueAtTime(sg * 2.4,  startTime + threeQ);
    this.masterGain.gain.linearRampToValueAtTime(0.88,      startTime + durationSeconds);

    // ── Multi-segment ramp: filter (crescendo opens it wide) ─────────────
    this.filter.frequency.setValueAtTime(this.filter.frequency.value, startTime);
    this.filter.frequency.linearRampToValueAtTime(5500,  startTime + midPoint);
    this.filter.frequency.linearRampToValueAtTime(10000, startTime + threeQ);
    this.filter.frequency.linearRampToValueAtTime(15000, startTime + durationSeconds);

    // ── Multi-segment ramp: dist.wet ─────────────────────────────────────
    this.dist.wet.linearRampToValueAtTime(0.18, startTime + midPoint);
    this.dist.wet.linearRampToValueAtTime(0.55, startTime + threeQ);
    this.dist.wet.linearRampToValueAtTime(0.98, startTime + durationSeconds);

    // ── dist.distortion is not an AudioParam — interpolate via interval ───
    const startDist = this.dist.distortion;
    const steps     = 80;
    let   step      = 0;
    this._crescendoDistInterval = setInterval(() => {
      if (!this.isCrescendoing) { clearInterval(this._crescendoDistInterval); return; }
      step++;
      const eased = (step / steps) ** 2; // ease-in: slow start, aggressive finish
      this.dist.distortion = startDist + (0.95 - startDist) * eased;
      if (step >= steps) clearInterval(this._crescendoDistInterval);
    }, (durationSeconds * 1000) / steps);

    // ── PEAK CRACK ────────────────────────────────────────────────────────
    this._crescendoTimeout = setTimeout(() => {
      if (!this.isCrescendoing) return;
      if (onPeak) onPeak();

      const now = Tone.now();
      this.masterGain.gain.cancelScheduledValues(now);
      this.masterGain.gain.setValueAtTime(1.0, now);
      this.masterGain.gain.linearRampToValueAtTime(0.001, now + 3.5);

      this._crescendoFadeTimeout = setTimeout(() => {
        if (!this.isCrescendoing) return;
        this.isCrescendoing = false;
        this._resetAfterCrescendo();
        if (onComplete) onComplete();
      }, 4000);
    }, durationSeconds * 1000);

    return true;
  }

  /**
   * Abort and clean up.
   * @param {boolean} silent  If true, don't snap back effects (caller is restarting)
   */
  stopCrescendo(silent = false) {
    if (this._crescendoTimeout)     { clearTimeout(this._crescendoTimeout);      this._crescendoTimeout = null; }
    if (this._crescendoFadeTimeout) { clearTimeout(this._crescendoFadeTimeout);  this._crescendoFadeTimeout = null; }
    if (this._crescendoDistInterval){ clearInterval(this._crescendoDistInterval); this._crescendoDistInterval = null; }
    this.isCrescendoing = false;
    if (!silent) {
      const now = Tone.now();
      this.masterGain.gain.cancelScheduledValues(now);
      this.masterGain.gain.setValueAtTime(this.masterGain.gain.value, now);
      this.filter.frequency.cancelScheduledValues(now);
      this.filter.frequency.setValueAtTime(this.filter.frequency.value, now);
      this.dist.wet.cancelScheduledValues(now);
      this.dist.wet.setValueAtTime(this.dist.wet.value, now);
      this._resetAfterCrescendo();
    }
  }

  _resetAfterCrescendo() {
    const gain = this._crescendoStartGain || 0.3;
    this.masterGain.gain.rampTo(gain, 1.5);
    this.filter.frequency.rampTo(1200, 1.5);
    this.dist.wet.rampTo(0, 1.5);
    setTimeout(() => { this.dist.distortion = 0; }, 1700);
  }
}

export const droneEngine = new DroneEngine();
