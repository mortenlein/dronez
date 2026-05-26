<script>
  /**
   * ChopPanel.svelte — Chop / gate / stutter controls.
   *
   * Chop target is fully wired for all three values:
   *   'drone'   — gates DroneEngine.chopGain
   *   'pattern' — gates PatternEngine._chopGain
   *   'both'    — gates both engines simultaneously
   *
   * Switching target while chop is active immediately stops the old routing
   * and starts the new one, so there is no silent stuck state.
   *
   * Stopping chop restores full output gain on all affected targets.
   */
  import { droneEngine }   from '../audio/DroneEngine.js';
  import { patternEngine } from '../audio/PatternEngine.js';

  export let isPlaying = false;

  /** Exported so App can bind and read chop active state for ShortcutStrip. */
  export let isChopping   = false;
  let chopInterval = 0.25;   // seconds, 0.05–2.0
  let chopMode     = 'fixed'; // 'fixed' | 'random'
  let chopTarget   = 'drone'; // 'drone' | 'pattern' | 'both'

  // ── External triggers (keyboard shortcuts / panic) ───────────────────────

  /** Called by App keyboard shortcut (C key). */
  export function toggle() { toggleChop(); }

  /**
   * Set chop interval from an external source (e.g. MIDI CC5).
   * Clamps to the valid slider range and restarts chop if currently active.
   * @param {number} interval  Seconds (0.05–2.0)
   */
  export function setIntervalFromMidi(interval) {
    chopInterval = Math.max(0.05, Math.min(2.0, interval));
    if (isChopping) _startOnTarget(chopTarget);
  }

  /** Called by App panic() to hard-stop all chop routing and reset UI state. */
  export function stop() {
    if (!isChopping) return;
    droneEngine.stopChop();
    patternEngine.stopChop();
    isChopping = false;
  }

  // ── Routing helpers ──────────────────────────────────────────────────────

  function _startOnTarget(target) {
    if (target === 'drone'   || target === 'both') droneEngine.startChop(chopInterval, chopMode);
    if (target === 'pattern' || target === 'both') patternEngine.startChop(chopInterval, chopMode);
  }

  function _stopOnTarget(target) {
    if (target === 'drone'   || target === 'both') droneEngine.stopChop();
    if (target === 'pattern' || target === 'both') patternEngine.stopChop();
  }

  // ── Controls ─────────────────────────────────────────────────────────────

  function toggleChop() {
    if (!isPlaying) return;
    isChopping = !isChopping;
    if (isChopping) {
      _startOnTarget(chopTarget);
    } else {
      _stopOnTarget(chopTarget);
    }
  }

  function setChopMode(mode) {
    chopMode = mode;
    if (isChopping) _startOnTarget(chopTarget); // restart on current target with new mode
  }

  function onIntervalChange() {
    if (isChopping) _startOnTarget(chopTarget); // restart with updated interval
  }

  /**
   * Change the chop target.
   * If chop is active, immediately re-routes to the new target:
   *   1. Stop old target(s)
   *   2. Start new target(s)
   */
  function changeTarget(newTarget) {
    if (newTarget === chopTarget) return;
    if (isChopping) {
      _stopOnTarget(chopTarget);
      // brief ramp already scheduled by _stopOnTarget; start new target immediately
      _startOnTarget(newTarget);
    }
    chopTarget = newTarget;
  }

  function intervalLabel(s) {
    if (s <= 0.07)  return '1/16';
    if (s <= 0.15)  return '1/8';
    if (s <= 0.35)  return '1/4';
    if (s <= 0.65)  return '1/2';
    if (s <= 1.2)   return '1 bar';
    return '2 bars';
  }

  // Stop chop when drone stops (defensive: stop both engines regardless of target)
  $: if (!isPlaying && isChopping) {
    isChopping = false;
    droneEngine.stopChop();
    patternEngine.stopChop();
  }
</script>

<section class="chop-section" class:active={isChopping}>
  <h3>CHOP</h3>

  <button
    class="chop-toggle"
    class:active={isChopping}
    disabled={!isPlaying}
    on:click={toggleChop}
  >
    {isChopping ? 'CHOPPING' : 'OFF'}
  </button>

  <div class="chop-modes">
    <button class:active={chopMode === 'fixed'}  on:click={() => setChopMode('fixed')}>FIXED</button>
    <button class:active={chopMode === 'random'} on:click={() => setChopMode('random')}>RANDOM</button>
  </div>

  <div class="control-group">
    <label for="chop-interval">
      INTERVAL: <span class="chop-label">{intervalLabel(chopInterval)}</span>
      <span class="chop-ms">({Math.round(chopInterval * 1000)}ms)</span>
    </label>
    <input
      id="chop-interval"
      type="range" min="0.05" max="2.0" step="0.01"
      bind:value={chopInterval}
      on:input={onIntervalChange}
    />
  </div>

  <!-- ── Chop Target ──────────────────────────────────────────────────── -->
  <div class="target-row">
    <span class="target-label">TARGET</span>
    <div class="target-buttons">
      <button
        class:active={chopTarget === 'drone'}
        on:click={() => changeTarget('drone')}
        title="Chop the drone only"
      >DRONE</button>
      <button
        class:active={chopTarget === 'pattern'}
        on:click={() => changeTarget('pattern')}
        title="Chop the pattern only"
      >PATTERN</button>
      <button
        class:active={chopTarget === 'both'}
        on:click={() => changeTarget('both')}
        title="Chop drone and pattern together"
      >BOTH</button>
    </div>
  </div>
</section>

<style>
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
    background: rgba(39,174,96,0.08);
    border-color: rgba(39,174,96,0.3);
  }
  h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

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
  .chop-toggle:disabled { opacity: 0.4; cursor: default; }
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

  .control-group { display: flex; flex-direction: column; gap: 0.35rem; }
  label          { color: #2c3e50; font-weight: 600; font-size: 0.75rem; letter-spacing: 0.05rem; }
  input[type="range"] { accent-color: #2c3e50; width: 100%; }

  .chop-label { font-weight: 700; color: #27ae60; }
  .chop-ms    { font-size: 0.6rem; color: #aaa; margin-left: 0.3rem; }

  /* ── Chop Target ─────────────────────────────────────────────────── */
  .target-row {
    display: flex;
    align-items: center;
    gap: 0.6rem;
  }
  .target-label {
    font-size: 0.6rem;
    font-weight: 700;
    letter-spacing: 0.12rem;
    color: #7f8c8d;
    white-space: nowrap;
  }
  .target-buttons {
    display: flex;
    gap: 0.3rem;
    flex: 1;
  }
  .target-buttons button {
    flex: 1;
    padding: 0.5rem 0.3rem;
    font-size: 0.58rem;
    background: rgba(255,255,255,0.35);
    color: #2c3e50;
    border: 1px solid rgba(0,0,0,0.06);
    cursor: pointer;
    letter-spacing: 0.07rem;
    transition: all 0.25s;
  }
  .target-buttons button.active { background: #2c3e50; color: white; }
  .target-buttons button:hover:not(.active) { background: rgba(255,255,255,0.6); }

  @keyframes chop-pulse {
    from { box-shadow: 0 0 0px rgba(39,174,96,0); }
    to   { box-shadow: 0 0 12px rgba(39,174,96,0.5); }
  }
</style>
