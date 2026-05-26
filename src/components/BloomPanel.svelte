<script>
  /**
   * BloomPanel.svelte — Unified Bloom performance gesture.
   *
   * Bloom transforms both drone and pattern simultaneously:
   *   Drone:   reverb/wash rises, grit fades, ping-pong trails lengthen.
   *   Pattern: reverb blurs the attacks, output volume fades out.
   *   Result:  rhythm dissolves into pure atmospheric wash.
   *
   * This is a single shared control — not per-drone or per-pattern.
   * bloomAmount is exported so App can read it for background colour animation.
   *
   * JUCE migration note: bloom is a named parameter (0–1) that fans out to
   * multiple engine parameters. Map to a single JUCE AudioParameterFloat.
   */
  import { droneEngine }   from '../audio/DroneEngine.js';
  import { patternEngine } from '../audio/PatternEngine.js';

  export let isStarted  = false;
  /** Two-way bindable — App.svelte reads this for background colour. */
  export let bloomAmount = 0;

  // Push to both engines whenever bloomAmount changes
  $: if (isStarted) {
    droneEngine.setBloom(bloomAmount);
    patternEngine.setBloom(bloomAmount);
  }

  function returnToZero() {
    bloomAmount = 0;
  }

  $: isActive = bloomAmount > 0.05;
  $: label    = bloomAmount < 0.01 ? 'DRY' : Math.round(bloomAmount * 100) + '%';
</script>

<section class="bloom-panel" class:active={isActive} style="--bloom: {bloomAmount}">
  <div class="bloom-header">
    <h3>BLOOM</h3>
    <span class="bloom-descriptor">
      {#if bloomAmount < 0.15}
        CLEAR
      {:else if bloomAmount < 0.45}
        DISSOLVING
      {:else if bloomAmount < 0.75}
        WASH
      {:else}
        ATMOSPHERIC
      {/if}
    </span>
  </div>

  <div class="bloom-slider-area">
    <input
      id="bloom"
      type="range"
      min="0" max="1" step="0.01"
      bind:value={bloomAmount}
      class="bloom-slider"
    />
    <div class="bloom-fill" style="width: {bloomAmount * 100}%"></div>
    <span class="bloom-value">{label}</span>
  </div>

  <button
    class="return-btn"
    disabled={bloomAmount < 0.01 || !isStarted}
    on:click={returnToZero}
  >
    ↩ RETURN
  </button>

  <p class="hint">
    Dissolves rhythm into atmospheric wash.
    Affects drone reverb, grit, echo trails and pattern clarity.
  </p>
</section>

<style>
  .bloom-panel {
    display: flex;
    flex-direction: column;
    gap: 0.8rem;
    padding: 1.5rem;
    background: rgba(255,255,255,0.25);
    border-radius: 1rem;
    border: 1px solid rgba(0,0,0,0.04);
    transition: background 0.6s ease, border-color 0.6s ease, box-shadow 0.6s ease;
    position: relative;
    overflow: hidden;
  }

  /* Active glow — intensity proportional to bloom via CSS var */
  .bloom-panel.active {
    background: rgba(120, 80, 180, calc(0.04 + var(--bloom) * 0.08));
    border-color: rgba(140, 90, 200, calc(0.15 + var(--bloom) * 0.35));
    box-shadow: 0 0 calc(var(--bloom) * 30px) rgba(130, 80, 190, calc(var(--bloom) * 0.15));
  }

  /* Soft radial glow behind the slider at high bloom */
  .bloom-panel.active::before {
    content: '';
    position: absolute;
    inset: 0;
    background: radial-gradient(
      ellipse at 50% 60%,
      rgba(180, 120, 240, calc(var(--bloom) * 0.12)) 0%,
      transparent 70%
    );
    pointer-events: none;
  }

  .bloom-header {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
  }
  h3 { margin: 0; font-size: 0.65rem; letter-spacing: 0.25rem; color: #7f8c8d; }

  .bloom-descriptor {
    font-size: 0.58rem;
    letter-spacing: 0.15rem;
    color: rgba(130, 80, 190, calc(0.4 + var(--bloom) * 0.6));
    font-weight: 600;
    transition: color 0.4s;
  }

  /* ── Slider area ────────────────────────────────────────────────── */
  .bloom-slider-area {
    position: relative;
    display: flex;
    align-items: center;
    gap: 0.6rem;
    height: 2.8rem;
  }

  /* The actual range input sits on top of everything (transparent track) */
  .bloom-slider {
    -webkit-appearance: none;
    appearance: none;
    width: 100%;
    height: 6px;
    border-radius: 3px;
    background: rgba(0,0,0,0.07);
    outline: none;
    cursor: pointer;
    position: relative;
    z-index: 2;
    accent-color: #8b4fbf;
  }
  .bloom-slider::-webkit-slider-thumb {
    -webkit-appearance: none;
    width: 20px;
    height: 20px;
    border-radius: 50%;
    background: white;
    box-shadow:
      0 2px 6px rgba(0,0,0,0.18),
      0 0 0 3px rgba(130,80,190, calc(0.3 + var(--bloom) * 0.5));
    cursor: pointer;
    transition: box-shadow 0.3s;
  }
  .bloom-slider::-moz-range-thumb {
    width: 20px;
    height: 20px;
    border-radius: 50%;
    border: none;
    background: white;
    box-shadow:
      0 2px 6px rgba(0,0,0,0.18),
      0 0 0 3px rgba(130,80,190, calc(0.3 + var(--bloom) * 0.5));
    cursor: pointer;
  }

  .bloom-value {
    font-size: 0.65rem;
    font-weight: 700;
    color: #7f8c8d;
    white-space: nowrap;
    min-width: 32px;
    text-align: right;
    transition: color 0.3s;
  }
  .bloom-panel.active .bloom-value {
    color: rgba(130,80,190, calc(0.7 + var(--bloom) * 0.3));
  }

  /* ── Return button ──────────────────────────────────────────────── */
  .return-btn {
    width: 100%;
    padding: 0.75rem;
    font-size: 0.65rem;
    background: rgba(255,255,255,0.4);
    color: #2c3e50;
    border: 1px solid rgba(0,0,0,0.06);
    cursor: pointer;
    letter-spacing: 0.2rem;
    transition: all 0.35s;
  }
  .return-btn:hover:not(:disabled) {
    background: white;
    box-shadow: 0 3px 10px rgba(0,0,0,0.08);
    transform: translateY(-1px);
  }
  .return-btn:disabled {
    opacity: 0.3;
    cursor: default;
  }

  .hint {
    font-size: 0.64rem;
    color: #7f8c8d;
    margin: 0;
    font-style: italic;
    line-height: 1.5;
  }
</style>
