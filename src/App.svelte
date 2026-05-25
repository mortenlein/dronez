<script>
  import { droneEngine } from './audio/DroneEngine';
  import { onMount } from 'svelte';

  let isStarted = false;
  let isInitializing = false;
  let isPlaying = false;
  let isLoaded = false;
  let useHarmonics = false;
  let useGhosts = false;
  let washAmount = 0.8; 
  let gritAmount = 0.1;
  let currentNote = "G";
  let currentOctave = 2;
  let currentPreset = 'lush';

  const noteNames = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
  const octaves = [1, 2, 3, 4];
  
  const keyMap = {
    'a': 'C', 'w': 'C#', 's': 'D', 'e': 'D#', 'd': 'E',
    'f': 'F', 't': 'F#', 'g': 'G', 'y': 'G#', 'h': 'A', 'u': 'A#', 'j': 'B'
  };

  const codeMap = {
    'Numpad7': 'C', 'Numpad8': 'C#', 'Numpad9': 'D',
    'Numpad4': 'D#', 'Numpad5': 'E', 'Numpad6': 'F',
    'Numpad1': 'F#', 'Numpad2': 'G', 'Numpad3': 'G#',
    'Numpad0': 'A', 'NumpadDecimal': 'A#', 'NumpadEnter': 'B'
  };

  // Atmospheric Background Logic
  $: bgHue = 210 + (washAmount * 40); 
  $: bgLightness = 90 - (washAmount * 70); 
  $: bgVar1 = `hsl(${bgHue}, 60%, ${bgLightness}%)`;
  $: bgVar2 = `hsl(${bgHue + 15}, 60%, ${Math.max(10, bgLightness - 15)}%)`;

  onMount(() => {
    const checkLoaded = setInterval(() => {
      if (droneEngine.isLoaded) {
        isLoaded = true;
        clearInterval(checkLoaded);
      }
    }, 100);
  });

  function handleKeydown(e) {
    if (!isStarted || !isLoaded) return;
    if (e.code === 'Space') {
      e.preventDefault();
      togglePlay();
      return;
    }
    if (keyMap[e.key.toLowerCase()]) {
      handleNoteChange(keyMap[e.key.toLowerCase()]);
    } else if (codeMap[e.code]) {
      handleNoteChange(codeMap[e.code]);
    }
  }

  async function toggleStart() {
    if (isInitializing) return;
    isInitializing = true;
    try {
      const success = await droneEngine.start();
      if (success) {
        isStarted = true;
      } else {
        alert("Failed to initialize audio engine. Check your internet connection for samples.");
      }
    } catch (e) {
      console.error(e);
      alert("An unexpected error occurred: " + e.message);
    } finally {
      isInitializing = false;
    }
  }

  function togglePlay() {
    if (!isStarted || !isLoaded) return;
    if (isPlaying) {
      droneEngine.stopDrone();
    } else {
      droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
    }
    isPlaying = !isPlaying;
  }

  $: if (isStarted) {
    droneEngine.setWash(washAmount);
    droneEngine.setGrit(gritAmount);
  }

  function toggleHarmonics() {
    useHarmonics = !useHarmonics;
    if (isPlaying) {
      droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
    }
  }

  function toggleGhosts() {
    useGhosts = !useGhosts;
    if (isPlaying) {
      droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
    }
  }

  function setPreset(preset) {
    currentPreset = preset;
    droneEngine.setPreset(preset);
  }

  function handleNoteChange(note) {
    currentNote = note;
    if (isPlaying) {
      droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
    }
  }

  function handleOctaveChange(oct) {
    currentOctave = oct;
    if (isPlaying) {
      droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
    }
  }
</script>

<svelte:window on:keydown={handleKeydown} />

<main style="--bg-1: {bgVar1}; --bg-2: {bgVar2};">
  <header>
    <h1>DRONEZ</h1>
    <p>The Infinite Canvas</p>
  </header>

  <div class="container">
    {#if !isStarted}
      <button 
        class="big-button" 
        class:busy={isInitializing}
        disabled={isInitializing}
        on:click={toggleStart}
      >
        {isInitializing ? "BUSY..." : "INITIALIZE AUDIO"}
      </button>
    {:else}
      <div class="controls">
        <section class="transport">
          <button 
            class="play-button" 
            class:playing={isPlaying} 
            class:loading={!isLoaded}
            disabled={!isLoaded}
            on:click={togglePlay}
          >
            {#if !isLoaded}
              LOADING SAMPLES...
            {:else}
              {isPlaying ? "STOP DRONE (SPACE)" : "START DRONE (SPACE)"}
            {/if}
          </button>

          <div class="toggle-group">
            <button 
              class="harmonics-toggle" 
              class:active={useHarmonics} 
              on:click={toggleHarmonics}
            >
              POWER: {useHarmonics ? "ON" : "OFF"}
            </button>
            <button 
              class="ghosts-toggle harmonics-toggle" 
              class:active={useGhosts} 
              on:click={toggleGhosts}
            >
              GHOSTS: {useGhosts ? "ON" : "OFF"}
            </button>
          </div>

          <div class="preset-group">
            <button class:active={currentPreset === 'lush'} on:click={() => setPreset('lush')}>LUSH</button>
            <button class:active={currentPreset === 'lofi'} on:click={() => setPreset('lofi')}>LOFI</button>
            <button class:active={currentPreset === 'radio'} on:click={() => setPreset('radio')}>RADIO</button>
          </div>
        </section>

        <section class="notes">
          <h3>CHROMATIC KEY (A-J / NUMPAD)</h3>
          <div class="note-grid">
            {#each noteNames as note}
              <button 
                class:active={currentNote === note}
                class:breathing={isPlaying && currentNote === note}
                on:click={() => handleNoteChange(note)}
              >
                {note}
              </button>
            {/each}
          </div>

          <h3 style="margin-top: 2rem;">OCTAVE</h3>
          <div class="octave-grid">
            {#each octaves as oct}
              <button 
                class:active={currentOctave === oct} 
                on:click={() => handleOctaveChange(oct)}
              >
                {oct}
              </button>
            {/each}
          </div>
        </section>

        <section class="sliders">
          <div class="control-group">
            <label for="wash">THE WASH: {Math.round(washAmount * 100)}%</label>
            <input id="wash" type="range" min="0" max="1" step="0.01" bind:value={washAmount} />
            <p class="hint">Dissolves the cello into an infinite, atmospheric ocean.</p>
          </div>

          <div class="control-group">
            <label for="grit">GRIT: {Math.round(gritAmount * 100)}%</label>
            <input id="grit" type="range" min="0" max="1" step="0.01" bind:value={gritAmount} />
            <p class="hint">Adds woody saturation and harmonic texture.</p>
          </div>
        </section>
      </div>
    {/if}
  </div>

  <footer>
    ORGANIC CELLO ENGINE | Multi-Layered Resonance | Infinite Sustain
  </footer>
</main>

<style>
  :global(body) {
    background-color: #f0f4f8;
    color: #1a1a1a;
    margin: 0;
    font-family: 'Inter', system-ui, sans-serif;
  }

  main {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-between;
    min-height: 100vh;
    padding: 2rem;
    box-sizing: border-box;
    background: linear-gradient(135deg, var(--bg-1, #e0eafc) 0%, var(--bg-2, #cfdef3) 100%);
    transition: background 0.5s ease;
  }

  header h1 {
    font-size: 5rem;
    margin: 0;
    letter-spacing: 1.5rem;
    color: #2c3e50;
    opacity: 0.8;
    text-shadow: 0 0 40px rgba(255, 255, 255, 0.5);
  }

  header p {
    color: #7f8c8d;
    letter-spacing: 0.8rem;
    text-transform: uppercase;
    font-size: 0.6rem;
    margin-top: 1rem;
    font-weight: 600;
  }

  .container {
    flex-grow: 1;
    display: flex;
    align-items: center;
    justify-content: center;
    width: 100%;
    max-width: 900px;
  }

  .big-button {
    background: white;
    border: none;
    color: #2c3e50;
    padding: 2rem 4rem;
    font-size: 1rem;
    cursor: pointer;
    transition: all 1s;
    letter-spacing: 0.5rem;
    box-shadow: 0 10px 30px rgba(0,0,0,0.05);
  }

  .big-button:hover {
    transform: translateY(-5px);
    box-shadow: 0 20px 40px rgba(0,0,0,0.1);
  }
  
  .big-button.busy {
    opacity: 0.5;
    animation: pulse-op 2s infinite;
  }

  .controls {
    width: 100%;
    display: grid;
    grid-template-columns: 1fr 1.5fr;
    gap: 4rem;
    background: rgba(255, 255, 255, 0.5);
    padding: 5rem;
    border-radius: 2rem;
    backdrop-filter: blur(20px);
    box-shadow: 0 30px 60px rgba(0,0,0,0.05);
  }

  .transport {
    display: flex;
    flex-direction: column;
    gap: 1rem;
    align-items: center;
    justify-content: center;
  }
  
  .toggle-group {
    display: flex;
    gap: 0.5rem;
    width: 100%;
  }

  .play-button {
    width: 100%;
    padding: 2.5rem;
    font-size: 0.8rem;
    background: white;
    color: #2c3e50;
    border: none;
    cursor: pointer;
    letter-spacing: 0.2rem;
    transition: all 0.5s;
    box-shadow: 0 5px 15px rgba(0,0,0,0.05);
  }

  .play-button.playing {
    background: #2c3e50;
    color: white;
  }

  .harmonics-toggle {
    flex: 1;
    padding: 1.5rem 0.5rem;
    font-size: 0.65rem;
    background: white;
    color: #2c3e50;
    border: none;
    cursor: pointer;
    letter-spacing: 0.1rem;
    transition: all 0.5s;
    box-shadow: 0 5px 15px rgba(0,0,0,0.05);
  }

  .harmonics-toggle.active {
    background: #8e44ad;
    color: white;
  }
  
  .ghosts-toggle.active {
    background: #2980b9;
  }

  .preset-group {
    display: flex;
    gap: 0.5rem;
    width: 100%;
  }

  .preset-group button {
    flex: 1;
    padding: 0.8rem 0.5rem;
    font-size: 0.65rem;
    background: rgba(255, 255, 255, 0.3);
    color: #2c3e50;
    border: 1px solid rgba(0, 0, 0, 0.05);
    cursor: pointer;
    letter-spacing: 0.1rem;
    transition: all 0.3s;
  }

  .preset-group button.active {
    background: #2c3e50;
    color: white;
    border-color: #2c3e50;
  }

  .note-grid, .octave-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(45px, 1fr));
    gap: 0.5rem;
  }

  .note-grid button, .octave-grid button {
    background: rgba(255, 255, 255, 0.3);
    border: 1px solid rgba(0, 0, 0, 0.05);
    color: #2c3e50;
    padding: 0.8rem;
    cursor: pointer;
    transition: all 0.3s;
    font-size: 0.8rem;
  }

  .note-grid button.active, .octave-grid button.active {
    background: #2c3e50;
    color: white;
    border-color: #2c3e50;
  }
  
  /* The Breathing Animation synced roughly to the 33s LFO cycle */
  @keyframes breathe {
    0% { transform: scale(1); box-shadow: 0 0 0px rgba(44, 62, 80, 0); }
    50% { transform: scale(1.1); box-shadow: 0 0 20px rgba(44, 62, 80, 0.5); }
    100% { transform: scale(1); box-shadow: 0 0 0px rgba(44, 62, 80, 0); }
  }

  .note-grid button.breathing {
    animation: breathe 33s infinite ease-in-out alternate;
    z-index: 10;
  }
  
  @keyframes pulse-op {
    0% { opacity: 0.5; }
    50% { opacity: 1; }
    100% { opacity: 0.5; }
  }

  .control-group {
    margin-bottom: 2rem;
    display: flex;
    flex-direction: column;
    gap: 0.5rem;
  }

  .hint {
    font-size: 0.7rem;
    color: #7f8c8d;
    margin-top: 1rem;
    font-style: italic;
  }

  label {
    color: #2c3e50;
    font-weight: 600;
  }

  input[type="range"] {
    accent-color: #2c3e50;
    width: 100%;
  }

  footer {
    color: #7f8c8d;
    font-size: 0.8rem;
    margin-top: 2rem;
    letter-spacing: 0.2rem;
    font-weight: 600;
  }
</style>
