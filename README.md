# 🛸 Dronez

Dronez is a minimal, immersive ambient drone synthesizer built with **Svelte 5** and **Tone.js**. It features a rich audio engine designed for creating evolving soundscapes and deep textures.

## ✨ Features

- **Cello-based Synthesis**: Multi-layered cello samples provided via Tone.js Sampler.
- **Dynamic FX Chain**:
  - **Wash**: Controls reverb decay and filter cutoff for atmospheric expansion.
  - **Grit**: Adds harmonic saturation and distortion.
- **Sonic Profiles**:
  - **Lush**: Pure, transparent soundscape.
  - **Lo-fi**: Thinned lows, muted highs, and tape-style vibrato (wow/flutter).
  - **Radio**: Bandpass-filtered "telephone" effect for vintage textures.
- **Harmonics & Ghosts**: Toggleable overtones and unpredictable "ghost" notes for generative movement.
- **Keyboard Mapping**: Full chromatic control via keyboard (A-J / Numpad).

## 🚀 Tech Stack

- **Framework**: [Svelte 5](https://svelte.dev/)
- **Audio Engine**: [Tone.js](https://tonejs.github.io/)
- **Build Tool**: [Vite](https://vitejs.dev/)
- **Desktop Wrapper**: [Electron](https://www.electronjs.org/)

## 🛠️ Development

### Prerequisites

- Node.js (v18+)
- npm

### Setup

```bash
# Install dependencies
npm install

# Start development server
npm run dev
```

### Build

```bash
# Build for web
npm run build

# Preview build
npm run preview
```

## 🎹 Controls

- **Keys A-J**: Play chromatic notes.
- **Wash/Grit Sliders**: Shape the texture in real-time.
- **Harmonics/Ghosts**: Toggle for increased complexity.
- **Spacebar**: Start/Stop the engine.

## 📄 License

MIT
