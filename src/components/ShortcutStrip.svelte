<script>
  /**
   * ShortcutStrip.svelte — Performance HUD bar.
   *
   * Two rows:
   *   1. Status pips — coloured indicators for DRONE / PATTERN / CHOP / BLOOM.
   *      Each lights up when its engine/parameter is active so performers can
   *      tell at a glance what is running without looking at individual panels.
   *
   *   2. Key guide — compact reminder of keyboard shortcuts.
   *
   * PANIC button (right side) calls onPanic, which hard-stops all audio,
   * resets gains, cancels crescendo, and clears all active UI states.
   * Keyboard shortcut: Escape.
   *
   * Props deliberately mirror state variables in App.svelte (not re-derived)
   * so there is zero extra logic here.
   */
  export let isStarted        = false;
  export let isPlaying        = false;   // drone active
  export let isPatternPlaying = false;   // pattern active
  export let isChopping       = false;   // chop active
  export let bloomAmount      = 0;       // 0–1
  export let onPanic          = () => {};

  $: bloomActive = bloomAmount > 0.05;
</script>

<div class="shortcut-strip" class:started={isStarted}>

  <!-- ── Status pips ───────────────────────────────────────────── -->
  <div class="status-row" aria-label="Active performance state">
    <span class="pip" class:on={isPlaying}        data-engine="drone">
      <span class="pip-dot"></span>DRONE
    </span>
    <span class="pip" class:on={isPatternPlaying} data-engine="pattern">
      <span class="pip-dot"></span>PATTERN
    </span>
    <span class="pip" class:on={isChopping}       data-engine="chop">
      <span class="pip-dot"></span>CHOP
    </span>
    <span class="pip" class:on={bloomActive}      data-engine="bloom">
      <span class="pip-dot"></span>BLOOM
    </span>
  </div>

  <!-- ── Key guide ─────────────────────────────────────────────── -->
  <div class="key-guide" aria-label="Keyboard shortcuts">
    <span class="hint-item"><kbd>SPACE</kbd><span class="hint-label">play</span></span>
    <span class="hint-sep">·</span>
    <span class="hint-item"><kbd>B</kbd><span class="hint-label">bloom</span></span>
    <span class="hint-sep">·</span>
    <span class="hint-item"><kbd>C</kbd><span class="hint-label">chop</span></span>
    <span class="hint-sep">·</span>
    <span class="hint-item"><kbd>P</kbd><span class="hint-label">pattern</span></span>
    <span class="hint-sep">·</span>
    <span class="hint-item"><kbd>1–5</kbd><span class="hint-label">scenes</span></span>
    <span class="hint-sep">·</span>
    <span class="hint-item"><kbd>ESC</kbd><span class="hint-label">panic</span></span>
  </div>

  <!-- ── Panic button ──────────────────────────────────────────── -->
  <button
    class="panic-btn"
    disabled={!isStarted}
    on:click={onPanic}
    title="Stop ALL audio and reset engines (Escape)"
  >
    ⚡ PANIC
  </button>

</div>

<style>
  .shortcut-strip {
    display: flex;
    align-items: center;
    gap: 1rem;
    padding: 0.75rem 1.25rem;
    background: rgba(44, 62, 80, 0.06);
    border: 1px solid rgba(44, 62, 80, 0.08);
    border-radius: 0.75rem;
    flex-wrap: wrap;
  }

  /* ── Status pips ──────────────────────────────────────────── */
  .status-row {
    display: flex;
    gap: 0.9rem;
    align-items: center;
    flex-shrink: 0;
  }

  .pip {
    display: flex;
    align-items: center;
    gap: 0.3rem;
    font-size: 0.54rem;
    font-weight: 700;
    letter-spacing: 0.1rem;
    color: rgba(44,62,80,0.3);
    transition: color 0.25s;
    white-space: nowrap;
    user-select: none;
  }

  .pip-dot {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: currentColor;
    opacity: 0.4;
    transition: opacity 0.25s, background 0.25s, box-shadow 0.25s;
    flex-shrink: 0;
  }

  /* Per-engine colours when active */
  .pip.on[data-engine="drone"]   { color: #27ae60; }
  .pip.on[data-engine="pattern"] { color: #2980b9; }
  .pip.on[data-engine="chop"]    { color: #16a085; }
  .pip.on[data-engine="bloom"]   { color: #8e44ad; }

  .pip.on .pip-dot {
    opacity: 1;
    box-shadow: 0 0 5px currentColor;
  }

  /* Divider between pips and key guide */
  .status-row::after {
    content: '';
    display: block;
    width: 1px;
    height: 18px;
    background: rgba(44,62,80,0.12);
    margin-left: 0.4rem;
  }

  /* ── Key guide ──────────────────────────────────────────────── */
  .key-guide {
    display: flex;
    align-items: center;
    gap: 0.4rem;
    flex: 1;
    flex-wrap: wrap;
  }

  .hint-item {
    display: flex;
    align-items: baseline;
    gap: 0.25rem;
  }

  kbd {
    font-family: 'SF Mono', 'Consolas', 'Menlo', monospace;
    font-size: 0.52rem;
    font-weight: 700;
    letter-spacing: 0.03rem;
    padding: 0.15rem 0.4rem;
    background: rgba(255,255,255,0.7);
    border: 1px solid rgba(44,62,80,0.15);
    border-radius: 3px;
    color: #2c3e50;
    box-shadow: 0 1px 0 rgba(44,62,80,0.1);
    white-space: nowrap;
  }

  .hint-label {
    font-size: 0.5rem;
    color: rgba(44,62,80,0.45);
    letter-spacing: 0.06rem;
    white-space: nowrap;
  }

  .hint-sep {
    color: rgba(44,62,80,0.2);
    font-size: 0.6rem;
    padding: 0 0.1rem;
  }

  /* ── Panic button ───────────────────────────────────────────── */
  .panic-btn {
    padding: 0.5rem 1.1rem;
    font-size: 0.58rem;
    font-weight: 700;
    letter-spacing: 0.15rem;
    background: rgba(192, 57, 43, 0.1);
    color: #c0392b;
    border: 1px solid rgba(192, 57, 43, 0.25);
    border-radius: 0.4rem;
    cursor: pointer;
    transition: all 0.2s;
    white-space: nowrap;
    flex-shrink: 0;
  }
  .panic-btn:hover:not(:disabled) {
    background: #c0392b;
    color: white;
    border-color: #c0392b;
    box-shadow: 0 3px 12px rgba(192,57,43,0.3);
    transform: translateY(-1px);
  }
  .panic-btn:active:not(:disabled) {
    transform: translateY(0);
    box-shadow: none;
  }
  .panic-btn:disabled {
    opacity: 0.25;
    cursor: default;
  }
</style>
