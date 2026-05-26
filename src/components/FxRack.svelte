<script>
  /**
   * FxRack.svelte — Wash, Grit, Phaser, BitCrusher, PingPong delay.
   *
   * washAmount and gritAmount are exported so App.svelte can read them
   * for the background atmosphere calculation.
   *
   * All other FX params are managed locally and pushed directly to droneEngine.
   */
  import { droneEngine } from '../audio/DroneEngine.js';

  export let isStarted  = false;

  // Two-way bindable — App reads these for bg colour
  export let washAmount = 0.8;
  export let gritAmount = 0.1;

  // Local FX state
  let phaserWet         = 0;
  let bitCrusherBits    = 8;
  let bitCrusherWet     = 0;
  let pingPongDelayTime = 0.3;
  let pingPongFeedback  = 0.3;
  let pingPongWet       = 0;

  // ── Scene capture / restore ───────────────────────────────────────────────

  /** Returns all local FX values for scene capture. */
  export function getState() {
    return { phaserWet, bitCrusherBits, bitCrusherWet, pingPongDelayTime, pingPongFeedback, pingPongWet };
  }

  /**
   * Restore FX state from a saved scene.
   * Updating local vars triggers reactive $: statements which push to engine.
   */
  export function setState(s) {
    if (s == null) return;
    if (s.phaserWet         !== undefined) phaserWet         = s.phaserWet;
    if (s.bitCrusherBits    !== undefined) bitCrusherBits    = s.bitCrusherBits;
    if (s.bitCrusherWet     !== undefined) bitCrusherWet     = s.bitCrusherWet;
    if (s.pingPongDelayTime !== undefined) pingPongDelayTime = s.pingPongDelayTime;
    if (s.pingPongFeedback  !== undefined) pingPongFeedback  = s.pingPongFeedback;
    if (s.pingPongWet       !== undefined) pingPongWet       = s.pingPongWet;
  }

  /** Called by App when user picks a drone preset — sync sliders to match. */
  export function syncToPreset(preset) {
    switch (preset) {
      case 'space': phaserWet = 0.5; bitCrusherWet = 0;    break;
      case 'dark':  phaserWet = 0;   bitCrusherWet = 0.4;  bitCrusherBits = 5; break;
      case 'lofi':  phaserWet = 0;   bitCrusherWet = 0.15; bitCrusherBits = 8; break;
      default:      phaserWet = 0;   bitCrusherWet = 0;    break;
    }
  }

  // ── Reactive pushes to engine ─────────────────────────────────────────────
  $: if (isStarted) droneEngine.setWash(washAmount);
  $: if (isStarted) droneEngine.setGrit(gritAmount);
  $: if (isStarted) droneEngine.setPhaser(phaserWet);
  $: if (isStarted) droneEngine.setBitCrusher(bitCrusherBits, bitCrusherWet);
  $: if (isStarted) droneEngine.setPingPongDelay(pingPongDelayTime, pingPongFeedback, pingPongWet);
</script>

<div class="fx-rack">

  <!-- Wash & Grit ─────────────────────────────────────────────────── -->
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

  <!-- FX Rack ─────────────────────────────────────────────────────── -->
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

<style>
  .fx-rack {
    display: flex;
    flex-direction: column;
    gap: 1.5rem;
  }

  .control-group { display: flex; flex-direction: column; gap: 0.5rem; }
  label          { color: #2c3e50; font-weight: 600; font-size: 0.75rem; letter-spacing: 0.05rem; }
  input[type="range"] { accent-color: #2c3e50; width: 100%; }

  .hint {
    font-size: 0.68rem;
    color: #7f8c8d;
    margin: 0.3rem 0 0;
    font-style: italic;
  }

  .fx-section {
    padding: 1.5rem;
    background: rgba(255,255,255,0.25);
    border-radius: 1rem;
    border: 1px solid rgba(0,0,0,0.04);
    display: flex;
    flex-direction: column;
    gap: 1rem;
  }
  h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

  .fx-row {
    display: grid;
    grid-template-columns: 60px 1fr 36px;
    align-items: center;
    gap: 0.7rem;
  }
  .fx-name { font-size: 0.62rem; font-weight: 700; letter-spacing: 0.08rem; color: #2c3e50; }
  .fx-val  { font-size: 0.62rem; color: #7f8c8d; text-align: right; white-space: nowrap; }

  .fx-row--double { grid-template-columns: 60px 1fr; align-items: flex-start; }
  .fx-double-sliders { display: flex; flex-direction: column; gap: 0.4rem; }
  .fx-slider-row {
    display: grid;
    grid-template-columns: 28px 1fr 36px;
    align-items: center;
    gap: 0.5rem;
  }
  .fx-sublabel { font-size: 0.55rem; color: #aaa; letter-spacing: 0.05rem; }
</style>
