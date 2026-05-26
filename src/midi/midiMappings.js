/**
 * midiMappings.js — Fixed MIDI mappings for Dronez v1.
 *
 * Intentionally hardcoded. No MIDI learn in v1.
 * All values are documented here for easy reference and JUCE migration.
 *
 * ── CC Mappings (value 0–127 → parameter range) ──────────────────────────
 *
 *   CC 1  → Bloom amount       (0–1)
 *   CC 2  → Wash amount        (0–1)
 *   CC 3  → Grit amount        (0–1)
 *   CC 4  → Pattern volume     (0–1)
 *   CC 5  → Chop interval      (0.05–2.0 seconds)
 *
 * ── Toggle Note Mappings ─────────────────────────────────────────────────
 *
 * These note numbers are above a standard 88-key piano (top = A7/note 105),
 * so they naturally map to button pads on controllers rather than keys.
 *
 *   Note 108 (C8)  → Pattern on/off toggle
 *   Note 109 (C#8) → Chop on/off toggle
 *   Note 110 (D8)  → Panic / Stop All
 *
 * Any other note-on (note < 108) changes the drone root note and infers
 * octave from the MIDI note number. Velocity is currently ignored.
 *
 * ── JUCE Migration Note ──────────────────────────────────────────────────
 *
 * Export this map as named AudioParameterFloat / AudioParameterBool entries.
 * Toggle notes map to MIDI panic and transport controls in the plugin host.
 */

/** Fixed CC → parameter name mapping (informational; logic lives in App.svelte). */
export const CC_MAP = {
  1: 'bloom',
  2: 'wash',
  3: 'grit',
  4: 'patternVolume',
  5: 'chopInterval',
};

/**
 * Note numbers that trigger toggle actions rather than root-note changes.
 * Notes 108–110 are above the standard 88-key piano range.
 */
export const TOGGLE_NOTES = {
  108: 'pattern',
  109: 'chop',
  110: 'panic',
};

/** First note number treated as a toggle rather than a root-note change. */
export const TOGGLE_NOTE_THRESHOLD = 108;

/** Chop interval mapped from MIDI 0-127 (seconds). */
export const CHOP_INTERVAL_MIN = 0.05;
export const CHOP_INTERVAL_MAX = 2.0;

/** Chromatic note names (index = note % 12). */
export const NOTE_NAMES = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
