<script>
  /** PresetSelector.svelte — Drone tone-colour presets. */
  export let currentPreset = 'lush';
  export let onSelectPreset = (_preset) => {};

  const presets = ['lush', 'lofi', 'radio', 'space', 'dark', 'bright'];
</script>

<div class="preset-group">
  {#each presets as preset}
    <button
      class:active={currentPreset === preset}
      on:click={() => onSelectPreset(preset)}
    >
      {preset.toUpperCase()}
    </button>
  {/each}
</div>

<style>
  .preset-group {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 0.4rem;
  }

  button {
    padding: 0.7rem 0.3rem;
    font-size: 0.6rem;
    background: rgba(255,255,255,0.3);
    color: #2c3e50;
    border: 1px solid rgba(0,0,0,0.05);
    cursor: pointer;
    letter-spacing: 0.1rem;
    transition: all 0.3s;
  }
  button.active { background: #2c3e50; color: white; border-color: #2c3e50; }
</style>
