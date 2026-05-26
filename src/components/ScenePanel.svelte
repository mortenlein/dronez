<script>
  /**
   * ScenePanel.svelte — Scene browser, save, and recall.
   *
   * Scenes capture full performance state (note, preset, FX, pattern, bloom).
   * Factory scenes are built-in and cannot be deleted.
   * User scenes persist in localStorage via sceneStorage.js.
   *
   * Parent (App) supplies two callbacks:
   *   onCapture() → returns current state as a scene object
   *   onApply(scene) → applies a scene to all engines + UI
   */
  import { loadUserScenes, saveUserScenes } from '../lib/sceneStorage.js';
  import { factoryScenes }                  from '../audio/scenePresets.js';

  export let isStarted = false;
  /** Callback: returns a scene snapshot of current app state. */
  export let onCapture  = () => ({});
  /** Callback: applies a scene to the app. */
  export let onApply    = (_scene) => {};

  let userScenes  = loadUserScenes();
  let activeId    = null;   // ID of last recalled scene
  let isSaving    = false;
  let saveName    = '';
  let saveInput;            // DOM ref for auto-focus

  $: allScenes = [...factoryScenes, ...userScenes];

  // ── Recall ──────────────────────────────────────────────────────────────
  function recallScene(scene) {
    if (!isStarted) return;
    onApply(scene);
    activeId = scene.id;
  }

  // ── Save flow ────────────────────────────────────────────────────────────
  function startSave() {
    saveName = 'Scene ' + (userScenes.length + 1);
    isSaving = true;
    // Defer focus until element is in DOM
    setTimeout(() => saveInput?.focus(), 30);
  }

  function confirmSave() {
    const name = saveName.trim() || ('Scene ' + (userScenes.length + 1));
    const scene = { ...onCapture(), id: Date.now(), factory: false, name };
    userScenes  = [...userScenes, scene];
    saveUserScenes(userScenes);
    activeId  = scene.id;
    isSaving  = false;
  }

  function cancelSave() { isSaving = false; }

  function handleSaveKeydown(e) {
    if (e.key === 'Enter')  confirmSave();
    if (e.key === 'Escape') cancelSave();
  }

  // ── Delete ───────────────────────────────────────────────────────────────
  function deleteScene(id, e) {
    e.stopPropagation();  // don't also recall the scene
    userScenes = userScenes.filter(s => s.id !== id);
    saveUserScenes(userScenes);
    if (activeId === id) activeId = null;
  }
</script>

<div class="scene-panel">
  <div class="scene-header">
    <h3>SCENES</h3>
    {#if !isStarted}
      <span class="scene-hint">Initialize audio to use scenes</span>
    {/if}
  </div>

  <div class="scene-strip">
    <!-- Scene buttons -->
    {#each allScenes as scene (scene.id)}
      <div
        class="scene-item"
        class:active={activeId === scene.id}
        class:factory={scene.factory}
        class:disabled={!isStarted}
        role="button"
        tabindex={isStarted ? 0 : -1}
        on:click={() => recallScene(scene)}
        on:keydown={(e) => e.key === 'Enter' && recallScene(scene)}
        title={scene.factory ? scene.name : `${scene.name} — click to recall`}
      >
        <span class="scene-name">{scene.name}</span>
        {#if !scene.factory}
          <button
            class="delete-btn"
            on:click={(e) => deleteScene(scene.id, e)}
            title="Delete scene"
            tabindex="-1"
          >×</button>
        {/if}
        {#if activeId === scene.id}
          <span class="active-dot" aria-label="active"></span>
        {/if}
      </div>
    {/each}

    <!-- Save area -->
    {#if isSaving}
      <div class="save-form">
        <input
          bind:this={saveInput}
          bind:value={saveName}
          class="save-input"
          placeholder="Scene name…"
          maxlength="24"
          on:keydown={handleSaveKeydown}
        />
        <button class="save-confirm" on:click={confirmSave} title="Save (Enter)">✓</button>
        <button class="save-cancel"  on:click={cancelSave}  title="Cancel (Esc)">×</button>
      </div>
    {:else}
      <button
        class="save-btn"
        disabled={!isStarted}
        on:click={startSave}
        title="Save current state as a new scene"
      >
        + SAVE
      </button>
    {/if}
  </div>
</div>

<style>
  .scene-panel {
    display: flex;
    flex-direction: column;
    gap: 0.6rem;
    padding: 1.2rem 1.5rem;
    background: rgba(255,255,255,0.3);
    border-radius: 1rem;
    border: 1px solid rgba(0,0,0,0.04);
  }

  .scene-header {
    display: flex;
    align-items: baseline;
    gap: 1rem;
  }
  h3 {
    margin: 0;
    font-size: 0.65rem;
    letter-spacing: 0.25rem;
    color: #7f8c8d;
  }
  .scene-hint {
    font-size: 0.6rem;
    color: #aaa;
    font-style: italic;
  }

  /* ── Scene strip ────────────────────────────────────────────────── */
  .scene-strip {
    display: flex;
    flex-wrap: wrap;
    gap: 0.4rem;
    align-items: center;
  }

  .scene-item {
    position: relative;
    display: flex;
    align-items: center;
    gap: 0.3rem;
    padding: 0.55rem 0.85rem;
    font-size: 0.6rem;
    letter-spacing: 0.1rem;
    font-weight: 600;
    background: rgba(255,255,255,0.45);
    border: 1px solid rgba(0,0,0,0.06);
    border-radius: 0.35rem;
    cursor: pointer;
    user-select: none;
    transition: background 0.2s, border-color 0.2s, box-shadow 0.2s;
    color: #2c3e50;
  }
  .scene-item:hover:not(.disabled) {
    background: rgba(255,255,255,0.85);
    box-shadow: 0 2px 8px rgba(0,0,0,0.08);
  }
  .scene-item.active {
    background: #2c3e50;
    color: white;
    border-color: #2c3e50;
  }
  .scene-item.factory {
    border-style: solid;
  }
  .scene-item.disabled {
    opacity: 0.35;
    cursor: default;
  }

  .scene-name {
    white-space: nowrap;
    overflow: hidden;
    max-width: 120px;
    text-overflow: ellipsis;
  }

  /* Active indicator dot */
  .active-dot {
    display: inline-block;
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: rgba(255,255,255,0.7);
    flex-shrink: 0;
  }

  /* Delete button — hidden until hover */
  .delete-btn {
    background: none;
    border: none;
    color: inherit;
    opacity: 0;
    cursor: pointer;
    font-size: 0.75rem;
    line-height: 1;
    padding: 0 0 0 0.2rem;
    transition: opacity 0.15s;
    flex-shrink: 0;
  }
  .scene-item:hover .delete-btn { opacity: 0.55; }
  .delete-btn:hover              { opacity: 1 !important; }
  .scene-item.active .delete-btn { color: rgba(255,255,255,0.8); }

  /* ── Save button ────────────────────────────────────────────────── */
  .save-btn {
    padding: 0.55rem 0.85rem;
    font-size: 0.6rem;
    letter-spacing: 0.1rem;
    font-weight: 600;
    background: transparent;
    color: #7f8c8d;
    border: 1px dashed rgba(0,0,0,0.15);
    border-radius: 0.35rem;
    cursor: pointer;
    transition: all 0.2s;
    white-space: nowrap;
  }
  .save-btn:hover:not(:disabled) {
    background: rgba(255,255,255,0.7);
    color: #2c3e50;
    border-style: solid;
  }
  .save-btn:disabled { opacity: 0.3; cursor: default; }

  /* ── Save form ──────────────────────────────────────────────────── */
  .save-form {
    display: flex;
    align-items: center;
    gap: 0.3rem;
  }
  .save-input {
    padding: 0.45rem 0.6rem;
    font-size: 0.65rem;
    border: 1px solid rgba(44,62,80,0.25);
    border-radius: 0.3rem;
    background: white;
    color: #2c3e50;
    outline: none;
    width: 130px;
    font-family: inherit;
    letter-spacing: 0.05rem;
  }
  .save-input:focus { border-color: #2c3e50; }

  .save-confirm, .save-cancel {
    padding: 0.4rem 0.55rem;
    font-size: 0.75rem;
    border: none;
    border-radius: 0.3rem;
    cursor: pointer;
    transition: background 0.15s;
    line-height: 1;
  }
  .save-confirm { background: #2c3e50; color: white; }
  .save-confirm:hover { background: #34495e; }
  .save-cancel  { background: rgba(0,0,0,0.07); color: #7f8c8d; }
  .save-cancel:hover  { background: rgba(0,0,0,0.12); }
</style>
