<script>
  /** Transport.svelte — Drone play/stop, harmonics, ghosts. */
  export let isPlaying   = false;
  export let isLoaded    = false;
  export let useHarmonics = false;
  export let useGhosts   = false;

  // Callbacks passed from App
  export let onTogglePlay       = () => {};
  export let onToggleHarmonics  = () => {};
  export let onToggleGhosts     = () => {};
</script>

<section class="transport">
  <button
    class="play-button"
    class:playing={isPlaying}
    class:loading={!isLoaded}
    disabled={!isLoaded}
    on:click={onTogglePlay}
  >
    {#if !isLoaded}
      LOADING SAMPLES...
    {:else}
      {isPlaying ? 'STOP DRONE (SPACE)' : 'START DRONE (SPACE)'}
    {/if}
  </button>

  <div class="toggle-group">
    <button
      class="toggle-btn"
      class:active={useHarmonics}
      on:click={onToggleHarmonics}
    >
      POWER: {useHarmonics ? 'ON' : 'OFF'}
    </button>
    <button
      class="toggle-btn ghosts"
      class:active={useGhosts}
      on:click={onToggleGhosts}
    >
      GHOSTS: {useGhosts ? 'ON' : 'OFF'}
    </button>
  </div>
</section>

<style>
  .transport {
    display: flex;
    flex-direction: column;
    gap: 1rem;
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
  .play-button.loading { opacity: 0.5; cursor: default; }

  .toggle-group {
    display: flex;
    gap: 0.5rem;
  }

  .toggle-btn {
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
  .toggle-btn.active          { background: #8e44ad; color: white; }
  .toggle-btn.ghosts.active   { background: #2980b9; color: white; }
</style>
