/**
 * scenePresets.js
 *
 * Factory scenes — shipped with the app, cannot be deleted.
 *
 * Each scene captures the full Dronez performance state:
 *   note + octave, drone preset, harmonics/ghosts,
 *   wash/grit/bloom, FX rack, pattern preset + parameters.
 *
 * These are plain data objects — JUCE migration maps them directly
 * to a ValueTree preset format.
 */

export const factoryScenes = [
  {
    id: 'factory-1',
    factory: true,
    name: 'ARCTIC DUSK',
    note: 'G',   octave: 2,
    dronePreset: 'lush',
    harmonics: false, ghosts: false,
    wash: 0.82,  grit: 0.04,  bloom: 0,
    fx: {
      phaserWet: 0,   bitCrusherBits: 8,  bitCrusherWet: 0,
      pingPongDelayTime: 0.3, pingPongFeedback: 0.3, pingPongWet: 0,
    },
    pattern: { preset: 'slow-triplet',    volume: 0.5,  rate: 1.0,  humanize: 0.15 },
  },

  {
    id: 'factory-2',
    factory: true,
    name: 'DARK ORBIT',
    note: 'D',   octave: 2,
    dronePreset: 'dark',
    harmonics: true,  ghosts: false,
    wash: 0.65,  grit: 0.35,  bloom: 0,
    fx: {
      phaserWet: 0,   bitCrusherBits: 5,  bitCrusherWet: 0.4,
      pingPongDelayTime: 0.45, pingPongFeedback: 0.45, pingPongWet: 0.2,
    },
    pattern: { preset: 'dark-minor-cell', volume: 0.6,  rate: 0.8,  humanize: 0.2 },
  },

  {
    id: 'factory-3',
    factory: true,
    name: 'CATHEDRAL',
    note: 'C',   octave: 3,
    dronePreset: 'space',
    harmonics: true,  ghosts: true,
    wash: 0.9,   grit: 0,     bloom: 0.3,
    fx: {
      phaserWet: 0.5, bitCrusherBits: 8,  bitCrusherWet: 0,
      pingPongDelayTime: 0.55, pingPongFeedback: 0.35, pingPongWet: 0.15,
    },
    pattern: { preset: 'rising-octaves',  volume: 0.4,  rate: 0.75, humanize: 0.25 },
  },

  {
    id: 'factory-4',
    factory: true,
    name: 'PULSE FIELD',
    note: 'A',   octave: 2,
    dronePreset: 'bright',
    harmonics: false, ghosts: false,
    wash: 0.55,  grit: 0.08,  bloom: 0.1,
    fx: {
      phaserWet: 0,   bitCrusherBits: 8,  bitCrusherWet: 0,
      pingPongDelayTime: 0.3, pingPongFeedback: 0.4, pingPongWet: 0.35,
    },
    pattern: { preset: 'pulse-root-fifth', volume: 0.65, rate: 1.25, humanize: 0.1 },
  },

  {
    id: 'factory-5',
    factory: true,
    name: 'DISSOLUTION',
    note: 'E',   octave: 3,
    dronePreset: 'lush',
    harmonics: true,  ghosts: true,
    wash: 0.95,  grit: 0,     bloom: 0.8,
    fx: {
      phaserWet: 0.15, bitCrusherBits: 8, bitCrusherWet: 0,
      pingPongDelayTime: 0.6,  pingPongFeedback: 0.55, pingPongWet: 0.3,
    },
    pattern: { preset: 'random-ghosts',   volume: 0.35, rate: 0.6,  humanize: 0.5 },
  },
];
