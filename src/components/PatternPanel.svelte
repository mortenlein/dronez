<script>
  /**
   * PatternPanel.svelte — Pattern Engine v1 controls.
   *
   * The pattern engine shares Tone.Transport with DroneEngine.
   * Stopping the drone (Transport.stop) will silence the pattern.
   * This panel automatically stops playback when isPlaying (drone) goes false.
   *
   * Pattern chop target routing is not yet wired — see ChopPanel for the
   * target selector stub and dronez-chop-target-v1 for the follow-up task.
   */
  import { patternEngine }                   from '../audio/PatternEngine.js';
  import { patternPresets, patternPresetOrder } from '../audio/patternPresets.js';

  /** Root note passed down from App (follows the drone's root note). */
  export let rootNote  = 'G2';
  /** Whether the drone is playing (pattern can only run while drone is active). */
  export let isPlaying = false;
  /** Whether PatternEngine is ready (sampler loaded). */
  export let isReady   = false;

  /** Exported so App can bind and read pattern active state for ShortcutStrip. */
  export let isPatternPlaying = false;
  let currentPreset    = 'pulse-root-fifth';
  let patternVolume    = 0.5;
  let patternRate      = 1.0;
  let humanize         = 0.0;
  // Bloom is now a global control (BloomPanel) — no per-pattern bloom slider here.

  // Formatted rate label
  function rateLabel(r) {
    if (r <= 0.3)  return '1/4×';
    if (r <= 0.6)  return '1/2×';
    if (r <= 1.05) return '1×';
    if (r <= 1.6)  return '3/2×';
    if (r <= 2.1)  return '2×';
    return '4×';
  }

  // ── Scene capture / restore ───────────────────────────────────────────────

  /** Returns current pattern parameters for scene capture. */
  export function getState() {
    return { preset: currentPreset, volume: patternVolume, rate: patternRate, humanize };
  }

  /**
   * Restore pattern state from a saved scene.
   * Updating local vars triggers reactive $: statements which push to engine.
   * If pattern is currently playing, the preset change restarts it.
   */
  export function setState(s) {
    if (s == null) return;
    if (s.preset   !== undefined) {
      currentPreset = s.preset;
      if (isPatternPlaying) patternEngine.start(s.preset);
    }
    if (s.volume   !== undefined) patternVolume = s.volume;
    if (s.rate     !== undefined) patternRate   = s.rate;
    if (s.humanize !== undefined) humanize      = s.humanize;
  }

  // ── External triggers (keyboard shortcuts / panic) ───────────────────────

  /** Called by App keyboard shortcut (P key). */
  export function toggle() { togglePattern(); }

  /** Called by App panic() to hard-stop and reset UI state. */
  export function stop() {
    if (!isPatternPlaying) return;
    patternEngine.stop();
    patternEngine.stopChop();
    isPatternPlaying = false;
  }

  function togglePattern() {
    if (!isReady || !isPlaying) return;
    if (isPatternPlaying) {
      patternEngine.stop();
      isPatternPlaying = false;
    } else {
      const ok = patternEngine.start(currentPreset);
      isPatternPlaying = ok;
    }
  }

  function selectPreset(key) {
    currentPreset = key;
    if (isPatternPlaying) {
      patternEngine.start(currentPreset); // restart with new preset
    }
  }

  // ── Reactive parameter pushes ─────────────────────────────────────────
  $: if (isReady) patternEngine.setRootNote(rootNote);
  $: if (isReady) patternEngine.setVolume(patternVolume);
  $: if (isReady) patternEngine.setRate(patternRate);
  $: if (isReady) patternEngine.setHumanize(humanize);
  // Bloom is applied globally via BloomPanel → patternEngine.setBloom()

  // Stop pattern if drone stops
  $: if (!isPlaying && isPatternPlaying) {
    patternEngine.stop();
    isPatternPlaying = false;
  }
</script>

<section class="pattern-panel" class:active={isPatternPlaying}>
  <h3>PATTERN ENGINE</h3>

  {#if !isReady}
    <p class="status-hint">Pattern engine initialising…</p>
  {:else if !isPlaying}
    <p class="status-hint">Start the drone to enable patterns.</p>
  {/if}

  <!-- On/Off ─────────────────────────────────────────────────────── -->
  <button
    class="pattern-toggle"
    class:active={isPatternPlaying}
    disabled={!isReady || !isPlaying}
    on:click={togglePattern}
  >
    {isPatternPlaying ? 'PATTERN ON' : 'PATTERN OFF'}
  </button>

  <!-- Preset picker ──────────────────────────────────────────────── -->
  <div class="preset-list">
    {#each patternPresetOrder as key}
      <button
        class="preset-btn"
        class:active={currentPreset === key}
        on:click={() => selectPreset(key)}
        title={patternPresets[key].description}
      >
        {patternPresets[key].name.toUpperCase()}
      </button>
    {/each}
  </div>

  <!-- Controls ───────────────────────────────────────────────────── -->
  <div class="controls-grid">

    <div class="control-group">
      <label for="pat-vol">VOL: {Math.round(patternVolume * 100)}%</label>
      <input id="pat-vol" type="range" min="0" max="1" step="0.01" bind:value={patternVolume} />
    </div>

    <div class="control-group">
      <label for="pat-rate">RATE: {rateLabel(patternRate)}</label>
      <input id="pat-rate" type="range" min="0.25" max="4" step="0.05" bind:value={patternRate} />
    </div>

    <div class="control-group">
      <label for="pat-hum">HUMANIZE: {Math.round(humanize * 100)}%</label>
      <input id="pat-hum" type="range" min="0" max="1" step="0.01" bind:value={humanize} />
      <p class="hint">Adds timing and velocity variation.</p>
    </div>

  </div>
</section>

<style>
  .pattern-panel {
    display: flex;
    flex-direction: column;
    gap: 0.9rem;
    padding: 1.5rem;
    background: rgba(255,255,255,0.25);
    border-radius: 1rem;
    border: 1px solid rgba(0,0,0,0.04);
    transition: border-color 0.3s, background 0.3s;
  }
  .pattern-panel.active {
    background: rgba(52,73,94,0.06);
    border-color: rgba(52,73,94,0.25);
  }
  h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

  .status-hint {
    font-size: 0.66rem;
    color: #aaa;
    margin: 0;
    font-style: italic;
  }

  /* ── On/Off toggle ─────────────────────────────────────────────── */
  .pattern-toggle {
    width: 100%;
    padding: 1.1rem;
    font-size: 0.72rem;
    background: white;
    color: #2c3e50;
    border: none;
    cursor: pointer;
    letter-spacing: 0.25rem;
    transition: all 0.4s;
    box-shadow: 0 3px 10px rgba(0,0,0,0.05);
  }
  .pattern-toggle:disabled { opacity: 0.4; cursor: default; }
  .pattern-toggle.active {
    background: #34495e;
    color: white;
    animation: pat-pulse 2s ease-in-out infinite alternate;
  }

  /* ── Preset list ───────────────────────────────────────────────── */
  .preset-list {
    display: flex;
    flex-direction: column;
    gap: 0.3rem;
  }
  .preset-btn {
    width: 100%;
    padding: 0.65rem 0.5rem;
    font-size: 0.6rem;
    background: rgba(255,255,255,0.35);
    color: #2c3e50;
    border: 1px solid rgba(0,0,0,0.05);
    cursor: pointer;
    letter-spacing: 0.08rem;
    text-align: left;
    transition: all 0.25s;
  }
  .preset-btn.active { background: #34495e; color: white; border-color: #34495e; }
  .preset-btn:hover:not(.active) { background: rgba(255,255,255,0.6); }

  /* ── Parameter controls ────────────────────────────────────────── */
  .controls-grid {
    display: flex;
    flex-direction: column;
    gap: 0.7rem;
  }
  .control-group { display: flex; flex-direction: column; gap: 0.3rem; }
  label          { color: #2c3e50; font-weight: 600; font-size: 0.72rem; letter-spacing: 0.05rem; }
  input[type="range"] { accent-color: #34495e; width: 100%; }

  .hint { font-size: 0.66rem; color: #7f8c8d; margin: 0; font-style: italic; }

  @keyframes pat-pulse {
    from { box-shadow: 0 0 0px rgba(52,73,94,0); }
    to   { box-shadow: 0 0 10px rgba(52,73,94,0.4); }
  }
</style>
