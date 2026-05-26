/**
 * MidiManager.js — Web MIDI device lifecycle for Dronez v1.
 *
 * Runtime assumptions:
 *  - Web MIDI API (navigator.requestMIDIAccess) is available in Chrome/Edge/Electron.
 *    Gracefully degrades (isAvailable = false) in Safari or Firefox without extension.
 *  - init() should be called once, in onMount, before user interaction is needed.
 *    navigator.requestMIDIAccess does NOT require a user gesture in Chrome/Electron.
 *  - Selected device ID persists across page reloads via localStorage.
 *  - Device hot-plug/unplug is handled: on reconnect the listener is re-attached;
 *    on disconnect isConnected goes false but selectedId is retained for auto-reconnect.
 *
 * Callbacks (assign after init):
 *   midiManager.onNoteOn         = (note, velocity) => { ... }
 *   midiManager.onCC             = (cc, value)      => { ... }
 *   midiManager.onActivity       = ()               => { ... }   // any incoming message
 *   midiManager.onDevicesChanged = ()               => { ... }   // device list updated
 *   midiManager.onConnectionChange = ()             => { ... }   // isConnected changed
 *
 * Do NOT add:
 *  - MIDI learn
 *  - per-device mapping profiles
 *  - MIDI output
 *  - MIDI clock sync
 *  - SysEx
 *
 * JUCE migration: replace with native MIDI device enumeration and MessageListener.
 */

const STORAGE_KEY = 'dronez-midi-device-v1';

class MidiManager {
  constructor() {
    this._access        = null;     // MIDIAccess object
    this._selectedInput = null;     // live MIDIInput with listener attached
    this._selectedId    = null;     // persisted device id string

    this._isAvailable   = false;    // MIDI API is supported + access granted
    this._isConnected   = false;    // a device is selected and responding

    // Callbacks — set by App.svelte after init()
    this.onNoteOn           = null; // (note: 0-127, velocity: 0-127) => void
    this.onCC               = null; // (cc: 0-127, value: 0-127) => void
    this.onActivity         = null; // () => void
    this.onDevicesChanged   = null; // () => void
    this.onConnectionChange = null; // () => void
  }

  // ── Public accessors ─────────────────────────────────────────────────────

  get isAvailable()   { return this._isAvailable; }
  get isConnected()   { return this._isConnected; }
  get selectedId()    { return this._selectedId; }
  /** Name of the currently connected device, or null. */
  get connectedName() { return this._selectedInput?.name ?? null; }

  // ── Lifecycle ────────────────────────────────────────────────────────────

  /**
   * Request Web MIDI access. Safe to call in onMount without a user gesture
   * in Chrome/Electron. Returns false gracefully if MIDI is unavailable.
   *
   * @returns {Promise<boolean>}  true if MIDI access was granted
   */
  async init() {
    if (this._access) return true; // idempotent

    if (!navigator?.requestMIDIAccess) {
      console.info('[MidiManager] Web MIDI API not available in this browser.');
      this._isAvailable = false;
      return false;
    }

    try {
      this._access = await navigator.requestMIDIAccess({ sysex: false });
      this._isAvailable = true;

      // Watch for hot-plug / unplug events
      this._access.onstatechange = (e) => this._handleStateChange(e);

      // Auto-reconnect to the last used device
      const saved = this._loadSavedId();
      if (saved) this.connectDevice(saved);

      return true;
    } catch (err) {
      console.warn('[MidiManager] MIDI access denied:', err.message);
      this._isAvailable = false;
      return false;
    }
  }

  /**
   * Refresh device list and attempt to reconnect the saved device.
   * Call this when the user clicks the rescan button after plugging in hardware.
   */
  async rescan() {
    if (!this._access) {
      await this.init();
    } else {
      // Access already granted — reconnect if device is back
      if (!this._isConnected && this._selectedId) {
        this.connectDevice(this._selectedId);
      }
      this.onDevicesChanged?.();
    }
  }

  /**
   * Returns all currently available MIDI input devices.
   * @returns {{ id: string, name: string }[]}
   */
  getInputDevices() {
    if (!this._access) return [];
    const out = [];
    for (const [id, input] of this._access.inputs) {
      out.push({ id, name: input.name || `MIDI Input (${id})` });
    }
    return out;
  }

  /**
   * Connect to a MIDI input device by id.
   * Pass null to disconnect without selecting a new device.
   * @param {string|null} id
   */
  connectDevice(id) {
    // Remove listener from previous device (no dangling handlers)
    if (this._selectedInput) {
      this._selectedInput.onmidimessage = null;
      this._selectedInput  = null;
      this._isConnected    = false;
    }

    if (id === null) {
      this._selectedId = null;
      this._saveId(null);
      this.onConnectionChange?.();
      return;
    }

    this._selectedId = id;
    this._saveId(id);

    const input = this._access?.inputs.get(id);
    if (!input) {
      // Device not currently plugged in — save id for auto-reconnect
      this._isConnected = false;
      this.onConnectionChange?.();
      return;
    }

    this._selectedInput               = input;
    this._isConnected                 = true;
    this._selectedInput.onmidimessage = (e) => this._handleMessage(e);
    this.onConnectionChange?.();
  }

  // ── Internal ─────────────────────────────────────────────────────────────

  _handleMessage(event) {
    const data = event.data;
    if (!data || data.length < 2) return;

    const status  = data[0];
    const data1   = data[1];
    const data2   = data.length > 2 ? data[2] : 0;
    const msgType = status & 0xf0;

    // Activity pulse fires on ANY valid incoming message
    this.onActivity?.();

    switch (msgType) {
      case 0x90: // Note-on
        // Note-on with velocity 0 is a MIDI note-off — ignore per spec
        if (data2 > 0) this.onNoteOn?.(data1, data2);
        break;

      case 0xb0: // Control Change
        this.onCC?.(data1, data2);
        break;

      // 0x80 (note-off), 0xa0 (poly pressure), 0xc0 (program change),
      // 0xd0 (channel pressure), 0xe0 (pitch bend) — all ignored in v1.
    }
  }

  _handleStateChange(event) {
    const { port } = event;
    if (port.type !== 'input') return; // ignore output state changes

    // Notify UI that the device list may have changed
    this.onDevicesChanged?.();

    if (port.id !== this._selectedId) return;

    if (port.state === 'connected') {
      // Previously selected device came back online — reattach listener
      this.connectDevice(port.id);
    } else if (port.state === 'disconnected') {
      if (this._selectedInput) {
        this._selectedInput.onmidimessage = null;
        this._selectedInput = null;
      }
      this._isConnected = false;
      this.onConnectionChange?.();
    }
  }

  _loadSavedId() {
    try { return localStorage.getItem(STORAGE_KEY) || null; } catch { return null; }
  }

  _saveId(id) {
    try {
      if (id) localStorage.setItem(STORAGE_KEY, id);
      else    localStorage.removeItem(STORAGE_KEY);
    } catch {}
  }
}

/** Singleton — one MIDI manager for the whole app. */
export const midiManager = new MidiManager();
