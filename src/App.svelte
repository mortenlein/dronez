<script>
  /**
   * App.svelte — Orchestration layer.
   *
   * Owns:
   *  - Audio engine lifecycle (init, play/stop)
   *  - Root note / octave (shared by NoteGrid and PatternEngine)
   *  - Background atmosphere reactive vars (need washAmount + crescendo state)
   *  - Keyboard handler
   *
   * Audio-specific behaviour lives in DroneEngine / PatternEngine.
   * UI sections are split into components under src/components/.
   */
  import { droneEngine }   from './audio/DroneEngine.js';
  import { patternEngine } from './audio/PatternEngine.js';
  import { onMount, onDestroy } from 'svelte';
  import { midiManager }  from './midi/MidiManager.js';
  import { TOGGLE_NOTES, TOGGLE_NOTE_THRESHOLD, NOTE_NAMES,
           CHOP_INTERVAL_MIN, CHOP_INTERVAL_MAX } from './midi/midiMappings.js';

  import Transport       from './components/Transport.svelte';
  import PresetSelector  from './components/PresetSelector.svelte';
  import NoteGrid        from './components/NoteGrid.svelte';
  import FxRack          from './components/FxRack.svelte';
  import ChopPanel       from './components/ChopPanel.svelte';
  import CrescendoPanel  from './components/CrescendoPanel.svelte';
  import PatternPanel    from './components/PatternPanel.svelte';
  import BloomPanel      from './components/BloomPanel.svelte';
  import ScenePanel      from './components/ScenePanel.svelte';
  import ShortcutStrip   from './components/ShortcutStrip.svelte';
  import MidiPanel       from './components/MidiPanel.svelte';
  import { factoryScenes } from './audio/scenePresets.js';

  // ── Engine state ─────────────────────────────────────────────────────────
  let isStarted      = false;
  let isInitializing = false;
  let isLoaded       = false;
  let isPlaying      = false;
  let isPatternReady = false;
  /** Non-null when audio engine init fails — shown inline instead of alert(). */
  let initError      = null;

  // ── Drone parameters ──────────────────────────────────────────────────────
  let useHarmonics  = false;
  let useGhosts     = false;
  let currentNote   = 'G';
  let currentOctave = 2;
  let currentPreset = 'lush';

  // ── FX: wash/grit live here so bg colour can read them ────────────────────
  let washAmount = 0.8;
  let gritAmount = 0.1;

  // ── Crescendo state (bubbles up from CrescendoPanel for bg colour) ────────
  let isCrescendoing    = false;
  let crescendoProgress = 0;

  // ── Bloom (bubbles up from BloomPanel for bg colour) ─────────────────────
  let bloomAmount = 0;

  // ── Panel active states (bound two-way for ShortcutStrip status pips) ────
  let isPatternPlaying = false;
  let isChopping       = false;

  // ── MIDI state ───────────────────────────────────────────────────────────
  let midiAvailable   = false;   // Web MIDI API granted
  let midiConnected   = false;   // a device is live
  let midiDevices     = [];      // [{ id, name }]
  let midiSelectedId  = null;    // id of the selected device
  let midiDeviceName  = null;    // friendly name of the connected device
  let midiPanelRef;               // ref for flashActivity()

  // ── Background atmosphere ─────────────────────────────────────────────────
  // Crescendo:  blue → ember red arc
  // Bloom:      nudges toward warmer violet / lifts lightness (ethereal glow)
  // Wash:       base blue-purple depth
  $: bgHue = isCrescendoing
    ? 210 - crescendoProgress * 195
    : 210 + (washAmount * 40) + (bloomAmount * 30);
  $: bgLightness = isCrescendoing
    ? Math.max(8, 90 - (washAmount * 70) - crescendoProgress * 25)
    : Math.min(78, 90 - (washAmount * 70) + bloomAmount * 12);
  $: bgSat  = isCrescendoing
    ? 70 + crescendoProgress * 20
    : 60 + bloomAmount * 15;
  $: bgVar1 = `hsl(${bgHue}, ${bgSat}%, ${bgLightness}%)`;
  $: bgVar2 = `hsl(${bgHue + 15}, ${bgSat}%, ${Math.max(6, bgLightness - 15)}%)`;

  // ── Keyboard maps ─────────────────────────────────────────────────────────
  const keyMap = {
    'a':'C','w':'C#','s':'D','e':'D#','d':'E','f':'F',
    't':'F#','g':'G','y':'G#','h':'A','u':'A#','j':'B',
  };
  const codeMap = {
    'Numpad7':'C','Numpad8':'C#','Numpad9':'D',
    'Numpad4':'D#','Numpad5':'E','Numpad6':'F',
    'Numpad1':'F#','Numpad2':'G','Numpad3':'G#',
    'Numpad0':'A','NumpadDecimal':'A#','NumpadEnter':'B',
  };

  // ── Lifecycle ─────────────────────────────────────────────────────────────
  onMount(() => {
    // Poll until drone sampler is buffered; stops itself.
    const poll = setInterval(() => {
      if (droneEngine.isLoaded) { isLoaded = true; clearInterval(poll); }
    }, 100);

    // ── MIDI init ────────────────────────────────────────────────────────
    // Set up callbacks before init() so they're ready when devices are found.
    // These close over App's reactive variables — Svelte compiles them to
    // $$invalidate calls, so assignments here update the UI correctly.

    midiManager.onNoteOn = (note, velocity) => {
      if (!isStarted || !isLoaded) return;

      // Toggle notes (above standard piano range — see midiMappings.js)
      if (note >= TOGGLE_NOTE_THRESHOLD) {
        const action = TOGGLE_NOTES[note];
        if      (action === 'pattern') patternPanelRef?.toggle();
        else if (action === 'chop')    chopPanelRef?.toggle();
        else if (action === 'panic')   panic();
        return;
      }

      // Root note + octave change from MIDI note number
      // MIDI note 60 = C4 (middle C); octave clamped to 1–5
      const newNote   = NOTE_NAMES[note % 12];
      const newOctave = Math.max(1, Math.min(5, Math.floor(note / 12) - 1));
      currentNote   = newNote;
      currentOctave = newOctave;
      if (isPlaying) droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
    };

    midiManager.onCC = (cc, value) => {
      // Normalize 0-127 → 0.0-1.0
      const v = value / 127;
      switch (cc) {
        case 1: bloomAmount = v;                                                    break;
        case 2: washAmount  = v;                                                    break;
        case 3: gritAmount  = v;                                                    break;
        case 4: patternEngine.setVolume(v);                                         break;
        case 5: chopPanelRef?.setIntervalFromMidi(CHOP_INTERVAL_MIN + v * (CHOP_INTERVAL_MAX - CHOP_INTERVAL_MIN)); break;
      }
    };

    midiManager.onActivity = () => { midiPanelRef?.flashActivity(); };

    midiManager.onDevicesChanged = () => {
      midiDevices    = midiManager.getInputDevices();
      midiConnected  = midiManager.isConnected;
      midiDeviceName = midiManager.connectedName;
    };

    midiManager.onConnectionChange = () => {
      midiConnected  = midiManager.isConnected;
      midiDeviceName = midiManager.connectedName;
      midiSelectedId = midiManager.selectedId;
    };

    // Non-blocking — MIDI unavailability never prevents audio init
    midiManager.init().then(available => {
      midiAvailable  = available;
      if (available) {
        midiDevices    = midiManager.getInputDevices();
        midiConnected  = midiManager.isConnected;
        midiDeviceName = midiManager.connectedName;
        midiSelectedId = midiManager.selectedId;
      }
    });
  });

  onDestroy(() => {
    // Remove MIDI callbacks so they don't fire against a destroyed component
    midiManager.onNoteOn          = null;
    midiManager.onCC              = null;
    midiManager.onActivity        = null;
    midiManager.onDevicesChanged  = null;
    midiManager.onConnectionChange = null;
  });

  // ── Keyboard handler ──────────────────────────────────────────────────────
  function handleKeydown(e) {
    // Never fire shortcuts while typing in text inputs, search boxes, selects, etc.
    const tag = e.target?.tagName;
    if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return;

    // Escape = PANIC (works even before full init to clear any runaway state)
    if (e.key === 'Escape') { panic(); return; }

    if (!isStarted || !isLoaded) return;

    if (e.code === 'Space') { e.preventDefault(); togglePlay(); return; }

    const key = e.key?.toLowerCase();

    // ── Performance shortcuts ────────────────────────────────────────────
    if (key === 'b') { toggleBloomKey(); return; }
    if (key === 'c') { chopPanelRef?.toggle(); return; }
    if (key === 'p') { patternPanelRef?.toggle(); return; }

    // ── Factory scene recall (1–5) ───────────────────────────────────────
    if (/^[1-5]$/.test(key)) {
      const scene = factoryScenes[parseInt(key) - 1];
      if (scene) applyScene(scene);
      return;
    }

    // ── Note shortcuts (piano layout) ────────────────────────────────────
    if (keyMap[key])         handleNoteChange(keyMap[key]);
    else if (codeMap[e.code]) handleNoteChange(codeMap[e.code]);
  }

  /** B key: toggle bloom between 0 and 0.7. */
  function toggleBloomKey() {
    bloomAmount = bloomAmount > 0.05 ? 0 : 0.7;
  }

  // ── Audio init ────────────────────────────────────────────────────────────
  async function toggleStart() {
    if (isInitializing) return;
    isInitializing = true;
    initError      = null;
    try {
      // Start drone engine (resumes AudioContext, loads sampler, awaits Tone.loaded)
      const ok = await droneEngine.start();
      if (ok) {
        // Init pattern sampler now that AudioContext is running.
        // Tone.loaded() inside DroneEngine.start() already resolved — calling
        // patternEngine.initSampler() after that means a second, smaller load.
        patternEngine.initSampler();
        // Poll until pattern sampler object exists (max 30 attempts = 3 s).
        let attempts = 0;
        const patPoll = setInterval(() => {
          attempts++;
          if (patternEngine._sampler || attempts > 30) {
            patternEngine.markReady();
            isPatternReady = !!patternEngine._sampler;
            clearInterval(patPoll);
          }
        }, 100);
        isStarted = true;
      } else {
        // DroneEngine stores a human-readable message on load failure.
        initError = droneEngine.loadErrorMessage
          || 'Audio engine failed to initialise. Check that .mp3 files exist in public/samples/cello/.';
      }
    } catch (e) {
      initError = 'Unexpected audio error: ' + e.message;
    } finally {
      isInitializing = false;
    }
  }

  // ── Playback ──────────────────────────────────────────────────────────────
  function togglePlay() {
    if (!isStarted || !isLoaded) return;
    if (isPlaying) {
      // Drone stop also halts Transport — PatternPanel will auto-stop via reactive.
      droneEngine.stopDrone();
    } else {
      droneEngine.playDrone(currentNote + currentOctave, useHarmonics, useGhosts);
      // If pattern engine was playing, it needs Part rebuilt after Transport restart.
      patternEngine.restartPartIfPlaying();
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

  // ── Preset (drone tone colour) ────────────────────────────────────────────
  // ── MIDI device selection ─────────────────────────────────────────────────

  function handleMidiDeviceSelect(id) {
    midiManager.connectDevice(id);
    midiSelectedId = midiManager.selectedId;
    midiConnected  = midiManager.isConnected;
    midiDeviceName = midiManager.connectedName;
  }

  function handleMidiRescan() {
    midiManager.rescan().then(() => {
      midiDevices    = midiManager.getInputDevices();
      midiConnected  = midiManager.isConnected;
      midiDeviceName = midiManager.connectedName;
    });
  }

  /** FxRack ref used to sync slider visuals when a preset is applied. */
  let fxRackRef;
  /** PatternPanel ref used for scene capture/restore and keyboard shortcut. */
  let patternPanelRef;
  /** ChopPanel ref used for keyboard shortcut and panic. */
  let chopPanelRef;
  /** CrescendoPanel ref used for panic to clear its internal timer. */
  let crescendoPanelRef;

  function setPreset(preset) {
    currentPreset = preset;
    droneEngine.setPreset(preset);
    if (fxRackRef) fxRackRef.syncToPreset(preset);
  }

  // ── Panic / Stop All ─────────────────────────────────────────────────────

  /**
   * Hard-stop all audio and reset every piece of UI state.
   *
   * Order matters:
   *   1. stopChop first so its gain restoration doesn't fight the silence.
   *   2. stopDrone calls stopChop + stopCrescendo internally, but we also
   *      call them explicitly on engines that have their own chop gain.
   *   3. Cancel crescendo via ref so CrescendoPanel's local timer is also cleared.
   *   4. Stop pattern and its chop via refs so panel UI states reset.
   *   5. Reset bloom — engine setBloom calls happen reactively after bloomAmount changes.
   *
   * JUCE migration: map this to a single MIDI panic message / plugin reset.
   */
  function panic() {
    // Stop chop on all engines first (restores gains before drone cuts out)
    droneEngine.stopChop();
    patternEngine.stopChop();

    // Stop drone (also calls stopChop + stopCrescendo on DroneEngine internally)
    if (isPlaying) {
      droneEngine.stopDrone();
      isPlaying = false;
    }

    // Cancel crescendo via panel ref so its countdown timer and local state clear
    crescendoPanelRef?.cancel();

    // Stop pattern and chop panels (resets their local UI states via exported methods)
    patternPanelRef?.stop();
    chopPanelRef?.stop();

    // Return bloom to zero (reactive $: in BloomPanel pushes to engines)
    bloomAmount = 0;
  }

  // ── Scene capture / restore ───────────────────────────────────────────────

  /** Capture the full current performance state as a scene object. */
  function captureScene() {
    return {
      id: Date.now(),
      factory: false,
      name: 'Scene',
      note: currentNote,
      octave: currentOctave,
      dronePreset: currentPreset,
      harmonics: useHarmonics,
      ghosts: useGhosts,
      wash: washAmount,
      grit: gritAmount,
      bloom: bloomAmount,
      fx:      fxRackRef      ? fxRackRef.getState()      : {},
      pattern: patternPanelRef ? patternPanelRef.getState() : {},
    };
  }

  /** Restore all app state from a saved scene. */
  function applyScene(scene) {
    if (scene.note      !== undefined) currentNote   = scene.note;
    if (scene.octave    !== undefined) currentOctave = scene.octave;
    if (scene.harmonics !== undefined) useHarmonics  = scene.harmonics;
    if (scene.ghosts    !== undefined) useGhosts     = scene.ghosts;
    if (scene.wash      !== undefined) washAmount    = scene.wash;
    if (scene.grit      !== undefined) gritAmount    = scene.grit;
    if (scene.bloom     !== undefined) bloomAmount   = scene.bloom;

    // Preset changes also sync FX rack slider visuals to preset defaults,
    // then we override with the scene's saved FX values below.
    if (scene.dronePreset !== undefined) setPreset(scene.dronePreset);

    // FX rack: apply after preset so scene values win over preset defaults.
    if (fxRackRef && scene.fx) fxRackRef.setState(scene.fx);

    // Pattern panel: setState handles playing state gracefully.
    if (patternPanelRef && scene.pattern) patternPanelRef.setState(scene.pattern);

    // Re-trigger drone if playing so new note/octave/harmonics/ghosts take effect.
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
      <div class="init-area">
        <button
          class="big-button"
          class:busy={isInitializing}
          disabled={isInitializing}
          on:click={toggleStart}
        >
          {isInitializing ? 'LOADING SAMPLES…' : 'INITIALIZE AUDIO'}
        </button>

        {#if initError}
          <div class="init-error" role="alert">
            <span class="init-error-icon">⚠</span>
            <p>{initError}</p>
            <p class="init-error-hint">
              Place <code>C2 G2 C3 G3 C4 .mp3</code> in
              <code>public/samples/cello/</code> then click INITIALIZE AUDIO again.
            </p>
          </div>
        {/if}
      </div>
    {:else}
      <div class="controls-wrapper">
      <!-- ── MIDI status bar (full width) ────────────────────── -->
      <MidiPanel
        bind:this={midiPanelRef}
        isAvailable={midiAvailable}
        isConnected={midiConnected}
        devices={midiDevices}
        selectedId={midiSelectedId}
        deviceName={midiDeviceName}
        onSelectDevice={handleMidiDeviceSelect}
        onRescan={handleMidiRescan}
      />

      <!-- ── Scene bar (full width) ──────────────────────────── -->
      <ScenePanel
        {isStarted}
        onCapture={captureScene}
        onApply={applyScene}
      />

      <!-- ── Performance HUD: status + key guide + panic ─────── -->
      <ShortcutStrip
        {isStarted}
        {isPlaying}
        {isPatternPlaying}
        {isChopping}
        {bloomAmount}
        onPanic={panic}
      />

      <div class="controls">

        <!-- ══════════════════ LEFT COLUMN ══════════════════ -->
        <div class="col-left">

          <Transport
            {isPlaying}
            {isLoaded}
            {useHarmonics}
            {useGhosts}
            onTogglePlay={togglePlay}
            onToggleHarmonics={toggleHarmonics}
            onToggleGhosts={toggleGhosts}
          />

          <PresetSelector
            {currentPreset}
            onSelectPreset={setPreset}
          />

          <BloomPanel
            {isStarted}
            bind:bloomAmount
          />

          <ChopPanel
            bind:this={chopPanelRef}
            bind:isChopping
            {isPlaying}
          />

          <CrescendoPanel
            bind:this={crescendoPanelRef}
            {isPlaying}
            bind:isCrescendoing
            bind:crescendoProgress
          />

        </div>

        <!-- ══════════════════ RIGHT COLUMN ══════════════════ -->
        <div class="col-right">

          <NoteGrid
            {currentNote}
            {currentOctave}
            {isPlaying}
            onNoteChange={handleNoteChange}
            onOctaveChange={handleOctaveChange}
          />

          <FxRack
            bind:this={fxRackRef}
            {isStarted}
            bind:washAmount
            bind:gritAmount
          />

          <PatternPanel
            bind:this={patternPanelRef}
            bind:isPatternPlaying
            rootNote={currentNote + currentOctave}
            {isPlaying}
            isReady={isPatternReady}
          />

        </div>
      </div>
      </div><!-- /controls-wrapper -->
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
    text-shadow: 0 0 40px rgba(255,255,255,0.5);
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

  .init-area {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 1.5rem;
    margin: auto;
    max-width: 520px;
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
    width: 100%;
  }
  .big-button:hover { transform: translateY(-5px); box-shadow: 0 20px 40px rgba(0,0,0,0.1); }
  .big-button.busy  { opacity: 0.5; animation: pulse-op 2s infinite; cursor: default; }
  .big-button:disabled { cursor: default; transform: none; }

  .init-error {
    width: 100%;
    background: rgba(192,57,43,0.08);
    border: 1px solid rgba(192,57,43,0.3);
    border-radius: 0.75rem;
    padding: 1.25rem 1.5rem;
    display: flex;
    flex-direction: column;
    gap: 0.5rem;
    text-align: left;
  }
  .init-error-icon { font-size: 1.2rem; }
  .init-error p    { margin: 0; font-size: 0.78rem; color: #c0392b; line-height: 1.5; }
  .init-error-hint { color: #7f8c8d !important; font-style: italic; }
  .init-error code {
    background: rgba(0,0,0,0.06);
    padding: 0.1em 0.35em;
    border-radius: 3px;
    font-size: 0.9em;
    font-family: monospace;
  }

  .controls-wrapper {
    width: 100%;
    display: flex;
    flex-direction: column;
    gap: 1.5rem;
  }

  .controls {
    width: 100%;
    display: grid;
    grid-template-columns: 1fr 1.6fr;
    gap: 3rem;
    background: rgba(255,255,255,0.45);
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

  footer {
    color: #7f8c8d;
    font-size: 0.75rem;
    margin-top: 2rem;
    letter-spacing: 0.2rem;
    font-weight: 600;
  }

  @keyframes pulse-op {
    0%   { opacity: 0.5; }
    50%  { opacity: 1; }
    100% { opacity: 0.5; }
  }
</style>
