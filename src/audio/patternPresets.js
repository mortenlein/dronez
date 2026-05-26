/**
 * patternPresets.js
 *
 * Data-driven pattern definitions for PatternEngine.
 *
 * Each step:
 *   interval   — semitone offset from root (integer, 0 = root)
 *   octave     — octave shift (0 = same octave as root, 1 = one octave up, -1 = down)
 *   time       — Tone.js time string: "bars:beats:sixteenths" at 120 BPM default
 *   duration   — Tone.js duration string ("8n", "4n", "2n", etc.)
 *   velocity   — 0–1
 *   probability — optional 0–1, defaults to 1 (always play)
 *
 * loopEnd — when the pattern loops back; must be >= last step.time + duration
 *
 * These definitions are intentionally kept as plain data so they can later be
 * serialised to presets/scenes or ported to the JUCE layer.
 */

export const patternPresets = {

  'pulse-root-fifth': {
    name: 'Pulse Root/Fifth',
    description: 'Steady two-note pulse on root and fifth.',
    loopEnd: '1m',
    steps: [
      { interval:  0, octave:  0, time: '0:0:0', duration: '8n',  velocity: 0.60 },
      { interval:  7, octave:  0, time: '0:2:0', duration: '8n',  velocity: 0.45 },
    ],
  },

  'slow-triplet': {
    name: 'Slow Triplet',
    description: 'Gentle triplet figure — root, major third, fifth.',
    loopEnd: '2m',
    steps: [
      { interval:  0, octave:  0, time: '0:0:0',   duration: '4n',  velocity: 0.55 },
      { interval:  4, octave:  0, time: '0:1:2',   duration: '4n',  velocity: 0.40 },
      { interval:  7, octave:  0, time: '0:3:0',   duration: '4n',  velocity: 0.45 },
      { interval:  0, octave:  1, time: '1:1:0',   duration: '2n',  velocity: 0.30 },
    ],
  },

  'dark-minor-cell': {
    name: 'Dark Minor Cell',
    description: 'Minor cell with flat-seventh pull — brooding, cinematic.',
    loopEnd: '2m',
    steps: [
      { interval:  0, octave:  0, time: '0:0:0',   duration: '8n',  velocity: 0.65 },
      { interval:  3, octave:  0, time: '0:1:0',   duration: '8n',  velocity: 0.50 },
      { interval:  7, octave:  0, time: '0:2:0',   duration: '4n',  velocity: 0.55 },
      { interval: 10, octave:  0, time: '1:0:0',   duration: '4n',  velocity: 0.40, probability: 0.75 },
      { interval:  0, octave: -1, time: '1:2:0',   duration: '2n',  velocity: 0.35 },
    ],
  },

  'rising-octaves': {
    name: 'Rising Octaves',
    description: 'Root climbing through three octaves, then silence.',
    loopEnd: '2m',
    steps: [
      { interval:  0, octave: -1, time: '0:0:0',   duration: '4n',  velocity: 0.50 },
      { interval:  0, octave:  0, time: '0:2:0',   duration: '4n',  velocity: 0.55 },
      { interval:  0, octave:  1, time: '1:0:0',   duration: '2n',  velocity: 0.45 },
      { interval:  7, octave:  0, time: '1:2:2',   duration: '8n',  velocity: 0.30, probability: 0.6 },
    ],
  },

  'random-ghosts': {
    name: 'Random Ghosts',
    description: 'Sparse, probabilistic overtones — dissolves into the drone.',
    loopEnd: '4m',
    steps: [
      { interval:  0, octave:  1, time: '0:0:0',   duration: '2n',  velocity: 0.30, probability: 0.50 },
      { interval: 12, octave:  0, time: '0:2:0',   duration: '8n',  velocity: 0.25, probability: 0.40 },
      { interval:  7, octave:  1, time: '1:0:2',   duration: '4n',  velocity: 0.35, probability: 0.55 },
      { interval:  3, octave:  1, time: '2:1:0',   duration: '8n',  velocity: 0.20, probability: 0.45 },
      { interval:  0, octave:  2, time: '3:0:0',   duration: '2n',  velocity: 0.25, probability: 0.35 },
    ],
  },

};

/** Ordered list of preset keys for display in PatternPanel. */
export const patternPresetOrder = [
  'pulse-root-fifth',
  'slow-triplet',
  'dark-minor-cell',
  'rising-octaves',
  'random-ghosts',
];
