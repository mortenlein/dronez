<script>
  /** NoteGrid.svelte — Chromatic note picker and octave selector. */
  export let currentNote   = 'G';
  export let currentOctave = 2;
  export let isPlaying     = false;

  export let onNoteChange   = (_note)   => {};
  export let onOctaveChange = (_octave) => {};

  const noteNames = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
  const octaves   = [1, 2, 3, 4];
</script>

<section class="notes">
  <h3>CHROMATIC KEY (A-J / NUMPAD)</h3>
  <div class="note-grid">
    {#each noteNames as note}
      <button
        class:active={currentNote === note}
        class:breathing={isPlaying && currentNote === note}
        on:click={() => onNoteChange(note)}
      >
        {note}
      </button>
    {/each}
  </div>

  <h3 style="margin-top: 2rem;">OCTAVE</h3>
  <div class="octave-grid">
    {#each octaves as oct}
      <button
        class:active={currentOctave === oct}
        on:click={() => onOctaveChange(oct)}
      >
        {oct}
      </button>
    {/each}
  </div>
</section>

<style>
  h3 {
    margin: 0 0 0.5rem;
    font-size: 0.65rem;
    letter-spacing: 0.25rem;
    color: #7f8c8d;
  }

  .note-grid, .octave-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(42px, 1fr));
    gap: 0.4rem;
  }

  button {
    background: rgba(255,255,255,0.3);
    border: 1px solid rgba(0,0,0,0.05);
    color: #2c3e50;
    padding: 0.7rem;
    cursor: pointer;
    transition: all 0.3s;
    font-size: 0.75rem;
  }
  button.active {
    background: #2c3e50;
    color: white;
    border-color: #2c3e50;
  }

  @keyframes breathe {
    0%   { transform: scale(1);   box-shadow: 0 0 0px rgba(44,62,80,0); }
    50%  { transform: scale(1.1); box-shadow: 0 0 20px rgba(44,62,80,0.5); }
    100% { transform: scale(1);   box-shadow: 0 0 0px rgba(44,62,80,0); }
  }
  button.breathing {
    animation: breathe 3s infinite ease-in-out alternate;
    z-index: 10;
  }
</style>
