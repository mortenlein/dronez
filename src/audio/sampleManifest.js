/**
 * sampleManifest.js
 *
 * Central registry for sample paths.
 *
 * Runtime assumption: files under public/samples/cello/ must be served at
 * /samples/cello/ in both Vite dev mode and Electron packaged renderer.
 *
 * If actual .mp3 files are absent, the Sampler will fail to load them and
 * DroneEngine / PatternEngine will both catch the error and stay in ERROR state.
 * See public/samples/cello/README.md for the expected file list.
 */

export const celloSamples = {
  baseUrl: '/samples/cello/',
  urls: {
    C2: 'C2.mp3',
    G2: 'G2.mp3',
    C3: 'C3.mp3',
    G3: 'G3.mp3',
    C4: 'C4.mp3',
  },
};
