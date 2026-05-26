/**
 * sceneStorage.js
 *
 * Thin wrapper around localStorage for persisting user-saved scenes.
 *
 * Runtime assumption: localStorage is available in both Vite dev/build and
 * Electron renderer (which runs Chromium). No Electron-specific API is used.
 *
 * If localStorage is unavailable (security policy), operations fail silently
 * and loadUserScenes() returns [].
 *
 * JUCE migration note: replace with a JSON file read/write via the native
 * file API once the app moves off Electron.
 */

const KEY = 'dronez-scenes-v1';

/** @returns {import('./sceneStorage').Scene[]} */
export function loadUserScenes() {
  try {
    const raw = localStorage.getItem(KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw);
    return Array.isArray(parsed) ? parsed : [];
  } catch {
    return [];
  }
}

/** @param {import('./sceneStorage').Scene[]} scenes */
export function saveUserScenes(scenes) {
  try {
    localStorage.setItem(KEY, JSON.stringify(scenes));
  } catch {
    // Quota exceeded or blocked — fail silently.
  }
}
