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

    // FX Nodes
    this.filter = new Tone.Filter({ type: "lowpass", frequency: 1200, rolloff: -12 });
    this.dist = new Tone.Distortion({ distortion: 0, wet: 0 }); 
    this.vibrato = new Tone.Vibrato({ frequency: 0.5, depth: 0.15, wet: 0 }); // For Lofi tape wow
    this.eq = new Tone.EQ3(0, 0, 0); // For tone shaping presets
    this.chorus = new Tone.Chorus({ frequency: 0.1, delayTime: 5, depth: 0.5, wet: 0.2 });
    this.autoPanner = new Tone.AutoPanner({ frequency: 0.05, depth: 0.4 });
    this.widener = new Tone.StereoWidener(0.8);
    this.reverb = new Tone.Reverb({ decay: 25, preDelay: 0.2, wet: 0.7 });
    
    // Master Safety Stage
    this.masterGain = new Tone.Gain(0.3); // Conservative starting point
    this.limiter = new Tone.Limiter(-10); // Very strict limiter for safety

    // Routing - Safely inserted EQ and Vibrato into the chain
    this.filter.chain(this.dist, this.vibrato, this.eq, this.chorus, this.autoPanner, this.widener, this.reverb, this.masterGain, this.limiter, Tone.getDestination());

    // Gain stages - Reduced even further for safety
    this.layer1Gain = new Tone.Gain(0).connect(this.filter);
    this.layer2Gain = new Tone.Gain(0).connect(this.filter);
    this.subGain = new Tone.Gain(0).connect(this.filter);
    this.octaveGain = new Tone.Gain(0).connect(this.filter);
    this.powerFifthGain = new Tone.Gain(0).connect(this.filter);
    this.ghostGain = new Tone.Gain(0).connect(this.filter); // Dedicated ghost layer
  }

  get isLoaded() {
    return this.state === EngineState.READY || this.state === EngineState.PLAYING;
  }

  async start() {
    if (this.state !== EngineState.UNINITIALIZED && this.state !== EngineState.ERROR) return true;
    this.state = EngineState.LOADING;
    try {
      await Tone.start();
      
      // CRITICAL: Must include vibrato and eq in the actual connected chain
      this.filter.chain(this.dist, this.vibrato, this.eq, this.chorus, this.autoPanner, this.widener, this.reverb, this.masterGain, this.limiter, Tone.getDestination());
      
      [this.layer1Gain, this.layer2Gain, this.subGain, this.octaveGain, this.powerFifthGain, this.ghostGain].forEach(g => g.connect(this.filter));
      this.chorus.start();
      this.autoPanner.start();

      this.sampler = new Tone.Sampler({
        urls: { C2: "C2.mp3", G2: "G2.mp3", C3: "C3.mp3", G3: "G3.mp3", C4: "C4.mp3" },
        baseUrl: "https://raw.githubusercontent.com/nbrosowsky/tonejs-instruments/master/samples/cello/"
      });
      this.sampler.connect(this.layer1Gain);
      this.sampler.connect(this.layer2Gain);
      this.sampler.connect(this.subGain);
      this.sampler.connect(this.octaveGain);
      this.sampler.connect(this.powerFifthGain);
      this.sampler.connect(this.ghostGain);

      await Tone.loaded();
      this.state = EngineState.READY;
      return true;
    } catch (e) {
      this.state = EngineState.ERROR;
      return false;
    }
  }

  playDrone(note = "G2", useHarmonics = false, useGhosts = false) {
    if (this.state === EngineState.ERROR) this.state = EngineState.READY;
    if (this.state !== EngineState.READY && this.state !== EngineState.PLAYING) return;
    this.stopDrone();
    this.state = EngineState.PLAYING;

    // GAIN COMPENSATION: Lower master volume when adding layers to prevent clipping
    const compensation = useHarmonics ? 0.18 : 0.35;
    this.masterGain.gain.rampTo(compensation, 0.5);

    const baseFreq = Tone.Frequency(note);
    const fifth = baseFreq.transpose(7).toNote();
    const subNote = baseFreq.transpose(-12).toNote();
    const octavePlus = baseFreq.transpose(12).toNote();
    const powerFifth = baseFreq.transpose(19).toNote();

    try {
      this.loop = new Tone.Loop((time) => {
        this.triggerSampleCycle(time, note, fifth, subNote, octavePlus, powerFifth, useHarmonics);
      }, "2n").start(0);

      // Separate independent loop for unpredictable ghost notes
      this.ghostLoop = new Tone.Loop((time) => {
        if (useGhosts && Math.random() > 0.6) {
          const ghostNote = baseFreq.transpose(24 + (Math.random() > 0.5 ? 7 : 0)).toNote(); // 2 octaves up, sometimes +5th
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
      if (this.layer1Gain?.gain) lfos.push(new Tone.LFO(0.03, 0.1, 0.25).connect(this.layer1Gain.gain).start());
      if (this.layer2Gain?.gain) lfos.push(new Tone.LFO(0.045, 0.08, 0.2).connect(this.layer2Gain.gain).start());
      if (this.subGain?.gain) lfos.push(new Tone.LFO(0.025, 0.1, 0.25).connect(this.subGain.gain).start());
      if (this.octaveGain?.gain) lfos.push(new Tone.LFO(0.035, 0.05, 0.1).connect(this.octaveGain.gain).start());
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
    if (this.loop) { this.loop.stop().dispose(); this.loop = null; }
    if (this.ghostLoop) { this.ghostLoop.stop().dispose(); this.ghostLoop = null; }
    Tone.Transport.stop();
    Tone.Transport.cancel();
    if (this.sampler) this.sampler.releaseAll();
    const now = Tone.now();
    [this.layer1Gain, this.layer2Gain, this.subGain, this.octaveGain, this.powerFifthGain, this.ghostGain].forEach(gain => {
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

  setWash(val) {
    if (this.state === EngineState.UNINITIALIZED) return;
    this.reverb.wet.rampTo(0.3 + (val * 0.6), 0.1);
    this.reverb.decay = 10 + (val * 40);
    this.filter.frequency.rampTo(4000 - (val * 3700), 0.1); 
    this.chorus.wet.rampTo(val * 0.4, 0.1);
  }

  setGrit(val) {
    if (this.state === EngineState.UNINITIALIZED) return;
    // Use rampTo for everything to prevent that "split second" glitch
    this.dist.wet.rampTo(val * 0.6, 0.1);
    this.dist.distortion = val * 0.4;
  }

  setPreset(presetName) {
    if (this.state === EngineState.UNINITIALIZED) return;
    
    // Smooth 1-second transition between profiles
    const fade = 1; 
    
    switch (presetName) {
      case 'lush':
        // Default transparent EQ
        this.eq.low.rampTo(0, fade);
        this.eq.mid.rampTo(0, fade);
        this.eq.high.rampTo(0, fade);
        this.vibrato.wet.rampTo(0, fade);
        break;
      case 'lofi':
        // Thinned out lows, killed highs, tape wow active
        this.eq.low.rampTo(-15, fade);
        this.eq.mid.rampTo(2, fade);
        this.eq.high.rampTo(-20, fade); 
        this.vibrato.frequency.value = 0.5;
        this.vibrato.wet.rampTo(0.4, fade); 
        break;
      case 'radio':
        // Telephone bandpass effect: Killed lows and highs, boosted mids
        this.eq.low.rampTo(-40, fade); 
        this.eq.mid.rampTo(4, fade);   
        this.eq.high.rampTo(-30, fade);
        this.vibrato.wet.rampTo(0, fade);
        break;
    }
  }
}


export const droneEngine = new DroneEngine();
