<script>
  /**
   * MidiPanel.svelte — MIDI device selector and status display.
   *
   * Pure UI component — all MIDI logic lives in MidiManager.js.
   * App.svelte passes state down as props and handles device selection
   * via the onSelectDevice and onRescan callbacks.
   *
   * flashActivity() is an exported method called by App.svelte when
   * MidiManager.onActivity fires — it pulses the activity LED for 120 ms.
   *
   * JUCE migration: this panel maps to the MIDI settings page in the
   * standalone app; the plugin host exposes MIDI I/O configuration.
   */

  export let isAvailable    = false;   // Web MIDI API supported + access granted
  export let isConnected    = false;   // device is live
  export let devices        = [];      // [{ id: string, name: string }]
  export let selectedId     = null;    // id of the selected device (may be null)
  export let deviceName     = null;    // name of the connected device
  export let onSelectDevice = (id) => {};
  export let onRescan       = () => {};

  let midiActivity  = false;
  let _activityTimer = null;

  /**
   * Pulse the activity LED for 120 ms.
   * Called from App.svelte on every incoming MIDI message.
   */
  export function flashActivity() {
    midiActivity = true;
    if (_activityTimer) clearTimeout(_activityTimer);
    _activityTimer = setTimeout(() => { midiActivity = false; }, 120);
  }

  function handleSelect(e) {
    const val = e.target.value;
    onSelectDevice(val || null);
  }
</script>

<div class="midi-panel" class:connected={isConnected} class:unavailable={!isAvailable}>

  <span class="midi-label">MIDI</span>

  {#if !isAvailable}
    <span class="midi-status off">NOT AVAILABLE</span>
    <span class="midi-hint">Web MIDI requires Chrome, Edge, or Electron.</span>
  {:else}
    <!-- Activity LED -->
    <span class="activity-led" class:flash={midiActivity} title="MIDI activity indicator"></span>

    <!-- Status / device name -->
    {#if isConnected}
      <span class="midi-status on">{deviceName ?? 'CONNECTED'}</span>
    {:else if selectedId && !isConnected}
      <span class="midi-status waiting">WAITING…</span>
    {:else}
      <span class="midi-status off">—</span>
    {/if}

    <!-- Device selector -->
    <select class="device-select" value={selectedId ?? ''} on:change={handleSelect}>
      <option value="">— select device —</option>
      {#each devices as d (d.id)}
        <option value={d.id}>{d.name}</option>
      {/each}
    </select>

    <!-- Rescan -->
    <button class="rescan-btn" on:click={onRescan} title="Rescan MIDI devices">↺</button>
  {/if}

</div>

<style>
  .midi-panel {
    display: flex;
    align-items: center;
    gap: 0.7rem;
    padding: 0.6rem 1.25rem;
    background: rgba(44, 62, 80, 0.04);
    border: 1px solid rgba(44, 62, 80, 0.07);
    border-radius: 0.6rem;
    flex-wrap: wrap;
    transition: border-color 0.3s, background 0.3s;
  }

  .midi-panel.connected {
    background: rgba(39, 174, 96, 0.05);
    border-color: rgba(39, 174, 96, 0.2);
  }

  .midi-panel.unavailable {
    opacity: 0.5;
  }

  /* ── Label ──────────────────────────────────────────────────── */
  .midi-label {
    font-size: 0.54rem;
    font-weight: 700;
    letter-spacing: 0.2rem;
    color: #7f8c8d;
    white-space: nowrap;
    flex-shrink: 0;
  }

  /* ── Activity LED ───────────────────────────────────────────── */
  .activity-led {
    width: 7px;
    height: 7px;
    border-radius: 50%;
    background: rgba(44, 62, 80, 0.15);
    flex-shrink: 0;
    transition: background 0.05s, box-shadow 0.05s;
  }
  .activity-led.flash {
    background: #27ae60;
    box-shadow: 0 0 6px #27ae60;
  }

  /* ── Status text ────────────────────────────────────────────── */
  .midi-status {
    font-size: 0.54rem;
    font-weight: 600;
    letter-spacing: 0.1rem;
    white-space: nowrap;
    flex-shrink: 0;
  }
  .midi-status.on      { color: #27ae60; }
  .midi-status.off     { color: #aaa; }
  .midi-status.waiting { color: #e67e22; }

  .midi-hint {
    font-size: 0.52rem;
    color: #aaa;
    font-style: italic;
  }

  /* ── Device selector ────────────────────────────────────────── */
  .device-select {
    flex: 1;
    min-width: 0;
    max-width: 260px;
    padding: 0.3rem 0.5rem;
    font-size: 0.58rem;
    color: #2c3e50;
    background: rgba(255,255,255,0.8);
    border: 1px solid rgba(44, 62, 80, 0.12);
    border-radius: 0.3rem;
    cursor: pointer;
    outline: none;
    font-family: inherit;
    letter-spacing: 0.03rem;
  }
  .device-select:focus {
    border-color: rgba(44, 62, 80, 0.3);
  }

  /* ── Rescan button ──────────────────────────────────────────── */
  .rescan-btn {
    padding: 0.28rem 0.55rem;
    font-size: 0.75rem;
    background: rgba(255,255,255,0.6);
    color: #7f8c8d;
    border: 1px solid rgba(44, 62, 80, 0.1);
    border-radius: 0.3rem;
    cursor: pointer;
    transition: all 0.2s;
    flex-shrink: 0;
    line-height: 1;
  }
  .rescan-btn:hover {
    background: white;
    color: #2c3e50;
    border-color: rgba(44, 62, 80, 0.2);
  }
</style>
