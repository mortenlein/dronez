<script>
  /** CrescendoPanel.svelte — Timed crescendo arc (build → peak crack → fade). */
  import { droneEngine } from '../audio/DroneEngine.js';
  import { onDestroy }   from 'svelte';

  export let isPlaying = false;

  // Bindable state read by App for background colour animation
  export let isCrescendoing  = false;
  export let crescendoProgress = 0;

  let crescendoDuration  = 30;
  let crescendoCountdown = 0;
  let _tick              = null;

  /** Called by App panic() to abort crescendo and reset all local state. */
  export function cancel() {
    droneEngine.stopCrescendo();
    _clear();
  }

  function triggerCrescendo() {
    if (!isPlaying) return;

    if (isCrescendoing) {
      droneEngine.stopCrescendo();
      _clear();
      return;
    }

    const success = droneEngine.startCrescendo(
      crescendoDuration,
      () => { /* onPeak — handled inside engine */ },
      () => { _clear(); }
    );

    if (success) {
      isCrescendoing    = true;
      crescendoCountdown = crescendoDuration;
      crescendoProgress  = 0;

      _tick = setInterval(() => {
        crescendoCountdown  = Math.max(0, crescendoCountdown - 0.1);
        crescendoProgress   = 1 - (crescendoCountdown / crescendoDuration);
        if (crescendoCountdown <= 0) { clearInterval(_tick); _tick = null; }
      }, 100);
    }
  }

  function _clear() {
    if (_tick) { clearInterval(_tick); _tick = null; }
    isCrescendoing    = false;
    crescendoCountdown = 0;
    crescendoProgress  = 0;
  }

  // Cancel if drone stops
  $: if (!isPlaying && isCrescendoing) {
    droneEngine.stopCrescendo();
    _clear();
  }

  onDestroy(() => { if (_tick) clearInterval(_tick); });
</script>

<section class="crescendo-section" class:firing={isCrescendoing}>
  <h3>CRESCENDO</h3>

  <div class="control-group">
    <label for="cres-dur">DURATION: {crescendoDuration}s</label>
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
    {isCrescendoing ? '⬛ CANCEL' : '▲ TRIGGER CRESCENDO'}
  </button>

  {#if !isPlaying}
    <p class="hint">Start the drone first.</p>
  {/if}
</section>

<style>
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
    background: rgba(192,57,43,0.06);
    border-color: rgba(192,57,43,0.25);
  }
  h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

  .control-group { display: flex; flex-direction: column; gap: 0.5rem; }
  label          { color: #2c3e50; font-weight: 600; font-size: 0.75rem; letter-spacing: 0.05rem; }
  input[type="range"] { accent-color: #2c3e50; width: 100%; }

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
  .countdown-unit { font-size: 0.6rem;  letter-spacing: 0.2rem; color: #c0392b; }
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

  .hint { font-size: 0.68rem; color: #7f8c8d; margin: 0; font-style: italic; }

  @keyframes cres-pulse {
    from { box-shadow: 0 4px 15px rgba(230,126,34,0.2); }
    to   { box-shadow: 0 4px 30px rgba(230,126,34,0.7); }
  }
</style>
