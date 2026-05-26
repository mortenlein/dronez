# Dronez VST3 — DAW Play Test Checklist
## `dronez-juce-daw-play-test`

**Date generated:** 2026-05-25  
**Machine:** MortenLein / Windows 11 Pro  
**REAPER version:** 7.73 (installed, never launched)

---

## Pre-flight — already confirmed automatically

| Item | Result |
|---|---|
| VST3 built (Release) | ✅ `Dronez.vst3` 5.47 MB — 2026-05-25 16:57 |
| install_vst3.ps1 ran | ✅ bundle installed to `%LOCALAPPDATA%\Programs\Common\VST3\Dronez.vst3` |
| Plugin binary present | ✅ `Contents\x86_64-win\Dronez.vst3` |
| moduleinfo.json present | ✅ Name: "Dronez", Version: "0.2.0", Vendor: "Dronez" |
| C2.mp3 in bundle | ✅ 91 KB |
| G2.mp3 in bundle | ✅ 91 KB |
| C3.mp3 in bundle | ✅ 74 KB |
| G3.mp3 in bundle | ✅ 69 KB |
| C4.mp3 in bundle | ✅ 78 KB |

**All automated checks pass.** What follows requires interactive REAPER.

---

## Manual steps — REAPER first launch

### Step 1 — First launch setup

1. Open REAPER: `C:\Program Files\REAPER (x64)\reaper.exe`
2. Complete the first-run wizard (license / audio device)
3. When prompted for audio device, select your interface (WASAPI or ASIO preferred)
4. Confirm REAPER opens to an empty project

---

### Step 2 — Configure VST3 scan path

> REAPER's first launch creates `%APPDATA%\REAPER\reaper.ini` with default scan paths.
> The Windows user VST3 folder (`%LOCALAPPDATA%\Programs\Common\VST3`) is **not** always
> added automatically — verify it's there.

1. **Options → Preferences → Plug-ins → VST**
2. In the "VST3 plug-in paths" box, check whether this path appears:
   ```
   C:\Users\MortenLein\AppData\Local\Programs\Common\VST3
   ```
3. If it's **not** listed: click **Add**, navigate to that folder, **OK**
4. Click **Re-scan / clear cache** (or the equivalent button in your REAPER version)
5. Wait for the scan to complete

**Expected result:** Dronez appears in the plugin browser under  
`Instruments → VST3 → Dronez → Dronez`  
*(or search "Dronez" in the filter box)*

---

### Step 3 — Load plugin on a MIDI track

1. **Track → Insert new track**
2. On the new track, click the **FX** button
3. In the FX browser, search for **Dronez** → double-click to insert
4. The plugin editor should open automatically

**Check A — Editor opens** ☐  
- Window is 420 × 310 px (approximately)
- Background is dark (`#2c3e50`)
- BLOOM slider is visible
- Status label shows: `Cello sampler (looping, xfade boundary)`

**Check B — Samples loaded** ☐  
- Status label does **not** show orange `SAMPLES NOT FOUND`
- If orange error appears: samples are missing from `Contents\Resources\samples\cello\`.  
  Fix: re-run `install_vst3.ps1` from `native\juce-processor\`

---

### Step 4 — Audio output test

1. Press **Play** in REAPER (or just arm the track and click **START DRONE** in the plugin editor)
2. Click **START DRONE** button in the plugin UI

**Check C — Audio plays** ☐  
- REAPER's master meter shows signal
- You hear a cello drone (G2 pitch by default)
- Audio continues (pattern oscillator keeps it alive past the single sample playback)

If audio meter is silent:
- Confirm the track is not muted / armed correctly
- Confirm your audio interface output device is set in REAPER preferences

---

### Step 5 — MIDI note changes

1. With the track record-armed, play a MIDI note from a keyboard or the REAPER virtual MIDI keyboard (**View → Virtual MIDI keyboard**)
2. Send a MIDI note-on (any note, e.g. C3)

**Check D — MIDI pitch changes** ☐  
- Drone pitch shifts to match the played note
- Status label updates to show the new root frequency (Hz)
- Old pitch stops; new pitch continues looping

---

### Step 6 — BLOOM parameter

1. Move the **BLOOM** slider in the plugin editor (drag left/right)

**Check E — BLOOM affects sound** ☐  
- At BLOOM = 0: clean, dry drone tone
- At BLOOM = 1: heavy reverb wash; pattern sine fades down

2. **Automation test (optional but valuable):**
   - Right-click the BLOOM slider → **Create automation item** (or use REAPER's envelope)
   - Write a BLOOM sweep over a few seconds
   - Play back and confirm the envelope controls the slider

**Check F — BLOOM automatable** ☐  
- Host automation envelope moves the BLOOM slider during playback

---

### Step 7 — Stop and clean stop

1. Click **STOP DRONE** in the plugin editor

**Check G — Clean stop** ☐  
- Audio fades out within ~500 ms (release envelope)
- No stuck notes / hung audio

---

### Step 8 — Session save / recall

1. **File → Save project**
2. Move BLOOM slider to a non-zero position, then save
3. Close project, reopen it
4. Load the same project

**Check H — BLOOM value persists** ☐  
- BLOOM slider restores to the saved value on project reload
- (This tests `getStateInformation` / `setStateInformation` round-trip)

---

## Summary table (fill in as you test)

| Check | Description | Pass / Fail / Notes |
|---|---|---|
| A | Editor opens (420×310, correct colours) | |
| B | Status shows "Cello sampler…" (not orange error) | |
| C | Audio plays — meter shows signal, audible drone | |
| D | MIDI note-on changes pitch | |
| E | BLOOM slider changes reverb/dry mix | |
| F | BLOOM automation envelope works | |
| G | STOP DRONE — clean fade-out | |
| H | BLOOM value persists across session save/reload | |

---

## Fallback — if VST3 scan fails to find Dronez

If Dronez doesn't appear after rescan, confirm the bundle is in the right place:

```powershell
Get-Item "$env:LOCALAPPDATA\Programs\Common\VST3\Dronez.vst3\Contents\x86_64-win\Dronez.vst3"
```

Should return a file ~5.47 MB. If missing, re-run from `native\juce-processor\`:

```powershell
.\install_vst3.ps1
```

Then rescan in REAPER.

---

## Known limitations (not test failures)

| Item | Notes |
|---|---|
| Tempo sync | Not implemented — drone is free-running, ignores DAW BPM |
| START DRONE not automatable | Use MIDI note-on for host-triggered playback instead |
| Single-sample sustain | Sample plays to completion (~3–6 s); pattern sine keeps audio alive |
| Plugin signing | Windows SmartScreen may warn on first run — dismiss with "Run anyway" |
| AU / macOS | Not built — Windows only for now |
