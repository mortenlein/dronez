<script>
  import { droneEngine } from './audio/DroneEngine';
  import { onMount, onDestroy } from 'svelte';

  // ── Core State ────────────────────────────────────────────────────────────
  let isStarted       = false;
  let isInitializing  = false;
  let isPlaying       = false;
  let isLoaded        = false;
  let useHarmonics    = false;
  let useGhosts       = false;
  let washAmount      = 0.8;
  let gritAmount      = 0.1;
  let currentNote     = "G";
  let currentOctave   = 2;
  let currentPreset   = 'lush';

  // ── Chop State ────────────────────────────────────────────────────────────
  let isChopping   = false;
  let chopInterval = 0.25;   // seconds (0.05–2.0)
  let chopMode     = 'fixed'; // 'fixed' | 'random'

  // ── FX Rack State ─────────────────────────────────────────────────────────
  let phaserWet        = 0;
  let bitCrusherBits   = 8;
  let bitCrusherWet    = 0;
  let pingPongDelayTime = 0.3;
  let pingPongFeedback = 0.3;
  let pingPongWet      = 0;

  // ── Crescendo State ───────────────────────────────────────────────────────
  let crescendoDuration = 30;
  let isCrescendoing    = false;
  let crescendoCountdown = 0;
  let crescendoProgress  = 0;
  let _crescendoTick    = null;

  // ── Note Maps ─────────────────────────────────────────────────────────────
  const noteNames = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
  const octaves   = [1, 2, 3, 4];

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

  // ── Background Atmosphere ─────────────────────────────────────────────────
  // During crescendo, the bg bleeds from cool blue toward ember red
  $: bgHue = isCrescendoing
    ? 210 - crescendoProgress * 195
    : 210 + (washAmount * 40);
  $: bgLightness = isCrescendoing
    ? Math.max(8, 90 - (washAmount * 70) - crescendoProgress * 25)
    : 90 - (washAmount * 70);
  $: bgSat = isCrescendoing ? 70 + crescendoProgress * 20 : 60;
  $: bgVar1 = `hsl(${bgHue}, ${bgSat}%, ${bgLightness}%)`;
  $: bgVar2 = `hsl(${bgHue + 15}, ${bgSat}%, ${Math.max(6, bgLightness - 15)}%)`;

  // ── Lifecycle ─────────────────────────────────────────────────────────────
  onMount(() => {
    const checkLoaded = setInterval(() => {
      if (droneEngine.isLoaded) { isLoaded = true; clearInterval(checkLoaded); }
    }, 100);
  });

  onDestroy(() => {
    if (_crescendoTick) clearInterval(_crescendoTick);
  });

  // ── Reactive FX Bindings ──────────────────────────────────────────────────
  $: if (isStarted) droneEngine.setWash(washAmount);
  $: if (isStarted) droneEngine.setGrit(gritAmount);
  $: if (isStarted) droneEngine.setPhaser(phaserWet);
  $: if (isStarted) droneEngine.setBitCrusher(bitCrusherBits, bitCrusherWet);
  $: if (isStarted) droneEngine.setPingPongDelay(pingPongDelayTime, pingPongFeedback, pingPongWet);

  // ── Keyboard Handler ──────────────────────────────────────────────────────
  function handleKeydown(e) {
    if (!isStarted || !isLoaded) return;
    if (e.code === 'Space') { e.preventDefault(); togglePlay(); return; }
    if (keyMap[e.key.toLowerCase()]) {
      handleNoteChange(keyMap[e.key.toLowerCase()]);
    } else if (codeMap[e.code]) {
      handleNoteChange(codeMap[e.code]);
    }
  }

  // ── Audio Init ────────────────────────────────────────────────────────────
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
      alert("An unexpected error occurred: " + e.message);
    } finally {
      isInitializing = false;
    }
  }

  // ── Playback ──────────────────────────────────────────────────────────────
  function togglePlay() {
    if (!isStarted || !isLoaded) return;
    if (isPlaying) {
      droneEngine.stopDrone();
      isChopping = false;
      _clearCrescendo();
    } else {
      droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
    }
    isPlaying = !isPlaying;
  }

  function toggleHarmonics() {
    useHarmonics = !useHarmonics;
    if (isPlaying) droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
  }

  function toggleGhosts() {
    useGhosts = !useGhosts;
    if (isPlaying) droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
  }

  function handleNoteChange(note) {
    currentNote = note;
    if (isPlaying) droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
  }

  function handleOctaveChange(oct) {
    currentOctave = oct;
    if (isPlaying) droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
  }

  // ── Presets ───────────────────────────────────────────────────────────────
  function setPreset(preset) {
    currentPreset = preset;
    droneEngine.setPreset(preset);
    // Sync FX rack state so sliders reflect what the preset applied
    switch (preset) {
      case 'space': phaserWet = 0.5; bitCrusherWet = 0; break;
      case 'dark':  phaserWet = 0;   bitCrusherWet = 0.4; bitCrusherBits = 5; break;
      case 'lofi':  phaserWet = 0;   bitCrusherWet = 0.15; bitCrusherBits = 8; break;
      default:      phaserWet = 0;   bitCrusherWet = 0; break;
    }
  }

  // ── Chop ──────────────────────────────────────────────────────────────────
  function toggleChop() {
    isChopping = !isChopping;
    if (isChopping) {
      droneEngine.startChop(chopInterval, chopMode);
    } else {
      droneEngine.stopChop();
    }
  }

  function setChopMode(mode) {
    chopMode = mode;
    if (isChopping) droneEngine.startChop(chopInterval, chopMode);
  }

  function onChopIntervalChange() {
    if (isChopping) droneEngine.startChop(chopInterval, chopMode);
  }

  function chopIntervalLabel(s) {
    if (s <= 0.07)  return '1/16';
    if (s <= 0.15)  return '1/8';
    if (s <= 0.35)  return '1/4';
    if (s <= 0.65)  return '1/2';
    if (s <= 1.2)   return '1 bar';
    return '2 bars';
  }

  // ── Crescendo ─────────────────────────────────────────────────────────────
  function triggerCrescendo() {
    if (!isPlaying) return;

    if (isCrescendoing) {
      droneEngine.stopCrescendo();
      _clearCrescendo();
      return;
    }

    const success = droneEngine.startCrescendo(
      crescendoDuration,
      () => { /* onPeak: handled by engine */ },
      () => { _clearCrescendo(); } // onComplete
    );

    if (success) {
      isCrescendoing    = true;
      crescendoCountdown = crescendoDuration;
      crescendoProgress  = 0;

      _crescendoTick = setInterval(() => {
        crescendoCountdown = Math.max(0, crescendoCountdown - 0.1);
        crescendoProgress  = 1 - (crescendoCountdown / crescendoDuration);
        if (crescendoCountdown <= 0) {
          clearInterval(_crescendoTick);
          _crescendoTick = null;
        }
      }, 100);
    }
  }

  function _clearCrescendo() {
    if (_crescendoTick) { clearInterval(_crescendoTick); _crescendoTick = null; }
    isCrescendoing     = false;
    crescendoCountdown = 0;
    crescendoProgress  = 0;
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

        <!-- ══════════════════ LEFT COLUMN ══════════════════ -->
        <div class="col-left">

          <!-- Transport -->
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
              <button class="harmonics-toggle" class:active={useHarmonics} on:click={toggleHarmonics}>
                POWER: {useHarmonics ? "ON" : "OFF"}
              </button>
              <button class="ghosts-toggle harmonics-toggle" class:active={useGhosts} on:click={toggleGhosts}>
                GHOSTS: {useGhosts ? "ON" : "OFF"}
              </button>
            </div>

            <div class="preset-group">
              <button class:active={currentPreset === 'lush'}   on:click={() => setPreset('lush')}>LUSH</button>
              <button class:active={currentPreset === 'lofi'}   on:click={() => setPreset('lofi')}>LOFI</button>
              <button class:active={currentPreset === 'radio'}  on:click={() => setPreset('radio')}>RADIO</button>
              <button class:active={currentPreset === 'space'}  on:click={() => setPreset('space')}>SPACE</button>
              <button class:active={currentPreset === 'dark'}   on:click={() => setPreset('dark')}>DARK</button>
              <button class:active={currentPreset === 'bright'} on:click={() => setPreset('bright')}>BRIGHT</button>
            </div>
          </section>

          <!-- Chop / Stutter -->
          <section class="chop-section" class:active={isChopping}>
            <h3>CHOP</h3>
            <button
              class="chop-toggle"
              class:active={isChopping}
              on:click={toggleChop}
            >
              {isChopping ? "CHOPPING" : "OFF"}
            </button>

            <div class="chop-modes">
              <button class:active={chopMode === 'fixed'}  on:click={() => setChopMode('fixed')}>FIXED</button>
              <button class:active={chopMode === 'random'} on:click={() => setChopMode('random')}>RANDOM</button>
            </div>

            <div class="control-group tight">
              <label for="chop-interval">
                INTERVAL: <span class="chop-label">{chopIntervalLabel(chopInterval)}</span>
                <span class="chop-ms">({Math.round(chopInterval * 1000)}ms)</span>
              </label>
              <input
                id="chop-interval"
                type="range" min="0.05" max="2.0" step="0.01"
                bind:value={chopInterval}
                on:input={onChopIntervalChange}
              />
            </div>
          </section>

          <!-- Crescendo -->
          <section class="crescendo-section" class:firing={isCrescendoing}>
            <h3>CRESCENDO</h3>

            <div class="control-group tight">
              <label for="cres-dur">
                DURATION: {crescendoDuration}s
              </label>
              <input
                id="cres-dur"
                type="range" min="5" max="120" step="1"
                bind:value={crescendoDuration}
                disabled={isCrescendoing}
              />
            </div>

            {#if isCrescendoing}
              <div class="countdown-display">
                <span class="countdown-num">{crescendoCountdown.toFixed(1)}</span>
                <span class="countdown-unit">SEC</span>
                <div class="countdown-bar">
                  <div class="countdown-fill" style="width: {crescendoProgress * 100}%"></div>
                </div>
              </div>
            {/if}

            <button
              class="crescendo-trigger"
              class:firing={isCrescendoing}
              disabled={!isPlaying}
              on:click={triggerCrescendo}
            >
              {isCrescendoing ? "⬛ CANCEL" : "▲ TRIGGER CRESCENDO"}
            </button>

            {#if !isPlaying}
              <p class="hint">Start the drone first.</p>
            {/if}
          </section>

        </div>

        <!-- ══════════════════ RIGHT COLUMN ══════════════════ -->
        <div class="col-right">

          <!-- Note picker -->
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
                <button class:active={currentOctave === oct} on:click={() => handleOctaveChange(oct)}>
                  {oct}
                </button>
              {/each}
            </div>
          </section>

          <!-- Sliders -->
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

          <!-- FX Rack -->
          <section class="fx-section">
            <h3>FX RACK</h3>

            <div class="fx-row">
              <span class="fx-name">PHASER</span>
              <input type="range" min="0" max="1" step="0.01" bind:value={phaserWet} />
              <span class="fx-val">{Math.round(phaserWet * 100)}%</span>
            </div>

            <div class="fx-row fx-row--double">
              <span class="fx-name">CRUSH</span>
              <div class="fx-double-sliders">
                <div class="fx-slider-row">
                  <span class="fx-sublabel">WET</span>
                  <input type="range" min="0" max="1" step="0.01" bind:value={bitCrusherWet} />
                  <span class="fx-val">{Math.round(bitCrusherWet * 100)}%</span>
                </div>
                <div class="fx-slider-row">
                  <span class="fx-sublabel">BITS</span>
                  <input type="range" min="1" max="16" step="1" bind:value={bitCrusherBits} />
                  <span class="fx-val">{bitCrusherBits}</span>
                </div>
              </div>
            </div>

            <div class="fx-row fx-row--double">
              <span class="fx-name">ECHO</span>
              <div class="fx-double-sliders">
                <div class="fx-slider-row">
                  <span class="fx-sublabel">WET</span>
                  <input type="range" min="0" max="1" step="0.01" bind:value={pingPongWet} />
                  <span class="fx-val">{Math.round(pingPongWet * 100)}%</span>
                </div>
                <div class="fx-slider-row">
                  <span class="fx-sublabel">TIME</span>
                  <input type="range" min="0.05" max="1.0" step="0.01" bind:value={pingPongDelayTime} />
                  <span class="fx-val">{Math.round(pingPongDelayTime * 1000)}ms</span>
                </div>
                <div class="fx-slider-row">
                  <span class="fx-sublabel">FEED</span>
                  <input type="range" min="0" max="0.85" step="0.01" bind:value={pingPongFeedback} />
                  <span class="fx-val">{Math.round(pingPongFeedback * 100)}%</span>
                </div>
              </div>
            </div>
          </section>

        </div>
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
    transition: background 0.8s ease;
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
    align-items: flex-start;
    justify-content: center;
    width: 100%;
    max-width: 1100px;
    padding: 2rem 0;
  }

  /* ── Init button ────────────────────────────────────────────────── */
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
    margin: auto;
  }
  .big-button:hover { transform: translateY(-5px); box-shadow: 0 20px 40px rgba(0,0,0,0.1); }
  .big-button.busy  { opacity: 0.5; animation: pulse-op 2s infinite; }

  /* ── Two-column layout ───────────────────────────────────────────── */
  .controls {
    width: 100%;
    display: grid;
    grid-template-columns: 1fr 1.6fr;
    gap: 3rem;
    background: rgba(255, 255, 255, 0.45);
    padding: 4rem;
    border-radius: 2rem;
    backdrop-filter: blur(20px);
    box-shadow: 0 30px 60px rgba(0,0,0,0.05);
  }

  .col-left, .col-right {
    display: flex;
    flex-direction: column;
    gap: 2.5rem;
  }

  /* ── Transport ───────────────────────────────────────────────────── */
  .transport {
    display: flex;
    flex-direction: column;
    gap: 1rem;
  }

  .toggle-group {
    display: flex;
    gap: 0.5rem;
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
  .play-button.playing { background: #2c3e50; color: white; }
  .play-button.loading { opacity: 0.5; }

  .harmonics-toggle {
    flex: 1;
    padding: 1.2rem 0.5rem;
    font-size: 0.65rem;
    background: white;
    color: #2c3e50;
    border: none;
    cursor: pointer;
    letter-spacing: 0.1rem;
    transition: all 0.5s;
    box-shadow: 0 5px 15px rgba(0,0,0,0.05);
  }
  .harmonics-toggle.active { background: #8e44ad; color: white; }
  .ghosts-toggle.active    { background: #2980b9; color: white; }

  .preset-group {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 0.4rem;
  }
  .preset-group button {
    padding: 0.7rem 0.3rem;
    font-size: 0.6rem;
    background: rgba(255,255,255,0.3);
    color: #2c3e50;
    border: 1px solid rgba(0,0,0,0.05);
    cursor: pointer;
    letter-spacing: 0.1rem;
    transition: all 0.3s;
  }
  .preset-group button.active { background: #2c3e50; color: white; border-color: #2c3e50; }

  /* ── Chop Section ────────────────────────────────────────────────── */
  .chop-section {
    display: flex;
    flex-direction: column;
    gap: 0.9rem;
    padding: 1.5rem;
    background: rgba(255,255,255,0.25);
    border-radius: 1rem;
    border: 1px solid rgba(0,0,0,0.04);
    transition: border-color 0.3s, background 0.3s;
  }
  .chop-section.active {
    background: rgba(39, 174, 96, 0.08);
    border-color: rgba(39, 174, 96, 0.3);
  }
  .chop-section h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

  .chop-toggle {
    width: 100%;
    padding: 1rem;
    font-size: 0.72rem;
    background: white;
    color: #2c3e50;
    border: none;
    cursor: pointer;
    letter-spacing: 0.25rem;
    transition: all 0.4s;
    box-shadow: 0 3px 10px rgba(0,0,0,0.05);
  }
  .chop-toggle.active {
    background: #27ae60;
    color: white;
    animation: chop-pulse 0.5s infinite alternate;
  }

  .chop-modes {
    display: flex;
    gap: 0.4rem;
  }
  .chop-modes button {
    flex: 1;
    padding: 0.7rem;
    font-size: 0.6rem;
    background: rgba(255,255,255,0.4);
    color: #2c3e50;
    border: 1px solid rgba(0,0,0,0.06);
    cursor: pointer;
    letter-spacing: 0.1rem;
    transition: all 0.3s;
  }
  .chop-modes button.active { background: #2c3e50; color: white; }

  .chop-label { font-weight: 700; color: #27ae60; }
  .chop-ms    { font-size: 0.6rem; color: #aaa; margin-left: 0.3rem; }

  /* ── Crescendo Section ────────────────────────────────────────────── */
  .crescendo-section {
    display: flex;
    flex-direction: column;
    gap: 1rem;
    padding: 1.5rem;
    background: rgba(255,255,255,0.25);
    border-radius: 1rem;
    border: 1px solid rgba(0,0,0,0.04);
    transition: all 0.5s;
  }
  .crescendo-section.firing {
    background: rgba(192, 57, 43, 0.06);
    border-color: rgba(192, 57, 43, 0.25);
  }
  .crescendo-section h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

  .crescendo-trigger {
    width: 100%;
    padding: 1.5rem;
    font-size: 0.75rem;
    background: #c0392b;
    color: white;
    border: none;
    cursor: pointer;
    letter-spacing: 0.3rem;
    transition: all 0.4s;
    box-shadow: 0 4px 15px rgba(192,57,43,0.25);
  }
  .crescendo-trigger:hover:not(:disabled) {
    background: #e74c3c;
    transform: translateY(-2px);
    box-shadow: 0 8px 20px rgba(192,57,43,0.35);
  }
  .crescendo-trigger.firing {
    background: #e67e22;
    animation: cres-pulse 1.2s ease-in-out infinite alternate;
  }
  .crescendo-trigger:disabled { opacity: 0.35; cursor: default; transform: none; }

  .countdown-display {
    display: flex;
    align-items: baseline;
    gap: 0.4rem;
    flex-wrap: wrap;
  }
  .countdown-num  { font-size: 2.2rem; font-weight: 700; color: #e74c3c; line-height: 1; }
  .countdown-unit { font-size: 0.6rem; letter-spacing: 0.2rem; color: #c0392b; }
  .countdown-bar  {
    width: 100%;
    height: 3px;
    background: rgba(192,57,43,0.15);
    border-radius: 2px;
    overflow: hidden;
    margin-top: 0.4rem;
  }
  .countdown-fill {
    height: 100%;
    background: linear-gradient(to right, #e74c3c, #e67e22);
    transition: width 0.15s linear;
    border-radius: 2px;
  }

  /* ── Notes ────────────────────────────────────────────────────────── */
  .note-grid, .octave-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(42px, 1fr));
    gap: 0.4rem;
  }
  .note-grid button, .octave-grid button {
    background: rgba(255,255,255,0.3);
    border: 1px solid rgba(0,0,0,0.05);
    color: #2c3e50;
    padding: 0.7rem;
    cursor: pointer;
    transition: all 0.3s;
    font-size: 0.75rem;
  }
  .note-grid button.active, .octave-grid button.active {
    background: #2c3e50;
    color: white;
    border-color: #2c3e50;
  }

  /* ── Sliders ──────────────────────────────────────────────────────── */
  .control-group        { display: flex; flex-direction: column; gap: 0.5rem; }
  .control-group.tight  { gap: 0.35rem; }

  .hint {
    font-size: 0.68rem;
    color: #7f8c8d;
    margin: 0.3rem 0 0;
    font-style: italic;
  }

  label { color: #2c3e50; font-weight: 600; font-size: 0.75rem; letter-spacing: 0.05rem; }
  input[type="range"] { accent-color: #2c3e50; width: 100%; }

  /* ── FX Rack ──────────────────────────────────────────────────────── */
  .fx-section {
    padding: 1.5rem;
    background: rgba(255,255,255,0.25);
    border-radius: 1rem;
    border: 1px solid rgba(0,0,0,0.04);
    display: flex;
    flex-direction: column;
    gap: 1rem;
  }
  .fx-section h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

  .fx-row {
    display: grid;
    grid-template-columns: 60px 1fr 36px;
    align-items: center;
    gap: 0.7rem;
  }
  .fx-name {
    font-size: 0.62rem;
    font-weight: 700;
    letter-spacing: 0.08rem;
    color: #2c3e50;
  }
  .fx-val {
    font-size: 0.62rem;
    color: #7f8c8d;
    text-align: right;
    white-space: nowrap;
  }

  .fx-row--double {
    grid-template-columns: 60px 1fr;
    align-items: flex-start;
  }
  .fx-double-sliders {
    display: flex;
    flex-direction: column;
    gap: 0.4rem;
  }
  .fx-slider-row {
    display: grid;
    grid-template-columns: 28px 1fr 36px;
    align-items: center;
    gap: 0.5rem;
  }
  .fx-sublabel {
    font-size: 0.55rem;
    color: #aaa;
    letter-spacing: 0.05rem;
  }

  /* ── Animations ───────────────────────────────────────────────────── */
  @keyframes breathe {
    0%   { transform: scale(1);   box-shadow: 0 0 0px rgba(44,62,80,0); }
    50%  { transform: scale(1.1); box-shadow: 0 0 20px rgba(44,62,80,0.5); }
    100% { transform: scale(1);   box-shadow: 0 0 0px rgba(44,62,80,0); }
  }
  .note-grid button.breathing {
    animation: breathe 33s infinite ease-in-out alternate;
    z-index: 10;
  }

  @keyframes pulse-op {
    0%   { opacity: 0.5; }
    50%  { opacity: 1; }
    100% { opacity: 0.5; }
  }

  @keyframes chop-pulse {
    from { box-shadow: 0 0 0px rgba(39,174,96,0); }
    to   { box-shadow: 0 0 12px rgba(39,174,96,0.5); }
  }

  @keyframes cres-pulse {
    from { box-shadow: 0 4px 15px rgba(230,126,34,0.2); }
    to   { box-shadow: 0 4px 30px rgba(230,126,34,0.7); }
  }

  /* ── Footer ───────────────────────────────────────────────────────── */
  footer {
    color: #7f8c8d;
    font-size: 0.75rem;
    margin-top: 2rem;
    letter-spacing: 0.2rem;
    font-weight: 600;
  }
</style>
