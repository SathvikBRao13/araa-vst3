<div align="center">

# a r a a

**Ambient & Granular Sample-Transformation VST3 Plugin for Windows (x64)**

Built with **JUCE** and **C++** &bull; Designed for instant, musical atmospheres

[![Release](https://img.shields.io/github/v/release/SathvikBRao13/araa-vst3?include_prereleases&label=latest&color=ff4da6)](https://github.com/SathvikBRao13/araa-vst3/releases/tag/v0.2.0-alpha)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64-0078d4)](https://github.com/SathvikBRao13/araa-vst3/releases)
[![Format](https://img.shields.io/badge/format-VST3-8a2be2)](https://github.com/SathvikBRao13/araa-vst3/releases)
[![Framework](https://img.shields.io/badge/framework-JUCE%20%7C%20C%2B%2B-orange)](https://juce.com/)

[Download v0.2.0-alpha](https://github.com/SathvikBRao13/araa-vst3/releases/tag/v0.2.0-alpha) &nbsp;&bull;&nbsp; [Features](#features) &nbsp;&bull;&nbsp; [Installation](#installation) &nbsp;&bull;&nbsp; [Build from Source](#build-from-source) &nbsp;&bull;&nbsp; [Roadmap](#roadmap)

</div>

---

## Overview

**araa** transforms short audio samples (`WAV`, `AIFF`, `FLAC`, `OGG`, `MP3` — up to 30 seconds) and live DAW track input into evolving **ambient pads, granular clouds, drones, and harmonic textures**.

Instead of a complex rack of disconnected effects, **araa** gives you six expressive macro controls, musical randomization with four variation slots (`A`–`D`), key/scale-aware harmonic coloration, and a reactive anime-inspired flat-2D interface that responds to your audio in real time.

> *Unpredictable sound design, controlled results, and music-ready output.*

---

## What's New in `v0.2.0-alpha`

- **Chroma Harmonic Resonator (`tuner` knob + `harmony` toggle):** Key- and scale-tuned harmonic coloration locked to the active `rootKey` and `scale`.
- **Selectable Compressor Models:** Switch between `VCA`, `Opto`, `FB`, `FF1`, and `FF2` dynamics characters.
- **Redux2 Bit-Reduction & Downsampling:** Ambient lo-fi texture engine driven by a dedicated mini `redux` GlowKnob (`rate`, `bits`, `shape`, `jitter`).
- **Independent `dry` & `wet` Controls:** Ableton-style equal-power (`π/2`) gain law defaulting to pure wet (`dry = 0.0`, `wet = 1.0`) with zero unwanted dry bleed.
- **Warp Modes:** `off`, `beats`, `tones`, `texture`, `complexPro`, and `reverse` warp processing with per-slot randomization.
- **Refined UI & Artwork:** Expanded `advanced` drawer with zero border overflow, hot-state visual feedback across knobs and sliders, eye-blink artwork crossfade (`araa_bg_blink.jpg`), and updated background art (`araa_bg.png`).
- **Backward-Compatible State:** Versioned binary state serialization keeps older DAW project presets loading cleanly.

---

## Features

### Macro Controls
| Control | Range | Role |
| :--- | :---: | :--- |
| **`dream`** | `0.0 – 1.0` | Lushness, diffuse wash, and ambient glue |
| **`grain`** | `0.0 – 1.0` | Granular density, texture, and slicing activity |
| **`bloom`** | `0.0 – 1.0` | 6-comb, 3-allpass stereo reverb tail & swell |
| **`motion`** | `0.0 – 1.0` | Stereo chorus drift and slow modulation |
| **`deep`** | `0.0 – 1.0` | Warmth low-pass filtering and subtle saturation |
| **`time`** | `3.0 – 30.0 s` | Decay / evolution time scale |

### Granular Slicer & Sample Engine
- **4-voice overlapping granular engine** with raised-cosine Hann windowing
- Controls for **`offset`** (`0–95%`), **`length`** (`35–900 ms`), **`spray`** (`0–100%`), **`pan`** (`0–100%`), and **`reverse`** (`0–95%`)
- **Drag-and-drop sample loading** (`WAV`, `AIFF`, `FLAC`, `OGG`, `MP3`), interactive waveform scrubbing, `play`/`pause`, `solo`, rolling **`freeze`**, and independent **`smp gain`** (`0.0–2.5×`)
- **Warp engine** with selectable modes and auto-randomized ratios across slots

### Ambient FX, Color & Dynamics
- **Chroma resonator (`tuner`)** + **`harmony`** boost tuned to `C`–`B` across `free`, `major`, `minor`, `dorian`, `pent`, and `p-dom`
- **Dual-window octave shimmer**, **BPM-synced ping-pong diffusion delay** (tracks host playhead BPM), and **stereo reverb**
- **Redux2** downsampling & bit-reduction (`3–16 bit`, soft shaping, jitter)
- **Master glue compressor** (`VCA`, `Opto`, `FB`, `FF1`, `FF2`) + soft-clipping safety stage
- **Independent `dry` / `wet` levels** using an equal-power (`π/2`) curve

### Variation System & Reactive UI
- **Seeded `randomize`** generating musically bounded recipes across macros, slicer, FX, and warp
- **4 switchable variation slots (`A` / `B` / `C` / `D`)**
- **Compact `820 × 450` UI** (expands smoothly to `820 × 620` with `advanced`)
- **5 mood palettes** (`dreamy`, `dark`, `cinematic`, `energetic`, `araa pink`) with tinted artwork, drifting sakura petals, velocity-sensitive glow knobs, and hot-state visual feedback

---

## Host-Automatable Parameters

| Category | Parameters |
| :--- | :--- |
| **Macros** | `dream`, `grain`, `bloom`, `motion`, `deep`, `time` |
| **Mix & Dynamics** | `dryWet`, `dryLevel`, `wetLevel`, `comp`, `compModel` |
| **Sample & Transport** | `freeze`, `samplePlay`, `sampleSolo`, `sampleGain` |
| **Musical & Theme** | `mood`, `rootKey`, `scale` |
| **Warp** | `warp`, `warpMode`, `warpAmount`, `warpRatio` |
| **Redux2** | `reduxRate`, `reduxBits`, `reduxShape`, `reduxJitter` |
| **Chroma** | `chroma`, `harmony` |

---

## Installation

1. Download **`araa.v0.2.0-alpha.zip`** from the [v0.2.0-alpha Release](https://github.com/SathvikBRao13/araa-vst3/releases/tag/v0.2.0-alpha).
2. Extract the archive so you have the **`araa.vst3`** folder.
3. Copy **`araa.vst3`** into your system VST3 directory:
   ```text
   C:\Program Files\Common Files\VST3\
   ```
4. Rescan VST3 plugins in your DAW (tested with **Ableton Live 12**) and insert **`araa`** on an audio track.

> **Verify checksum (optional):**
> ```powershell
> Get-FileHash .\araa.v0.2.0-alpha.zip -Algorithm SHA256
> # Expected: 0E7F7B6DE48003A11B98885C968889A6051CA32D39C0B97E16049B235FFD6C7B
> ```

---

## Build from Source

### Prerequisites
- **Windows 10/11 (x64)**
- **JUCE 8** with **Projucer** (standard modules only; no `juce_dsp` or external SDK required)
- **Visual Studio 2022** (*Desktop development with C++* workload)

### Required JUCE Modules
`juce_audio_basics`, `juce_audio_devices`, `juce_audio_formats`, `juce_audio_plugin_client`, `juce_audio_processors`, `juce_audio_utils`, `juce_core`, `juce_data_structures`, `juce_events`, `juce_graphics`, `juce_gui_basics`, `juce_gui_extra`

### Steps
1. Open `araa.jucer` in **Projucer**.
2. Confirm **File → Global Paths... → JUCE Modules** points to your JUCE `modules` directory.
3. Verify the project is configured as a **VST3 Audio Effect** (`Plugin is a Synth` unchecked).
4. Press **`Ctrl + S`** to export `Builds\VisualStudio2022\araa.sln`.
5. Open `araa.sln` in **Visual Studio 2022**, select **`Release` / `x64`**, and build (**`F7`**).
6. Copy `Builds\VisualStudio2022\x64\Release\VST3\araa.vst3` into `C:\Program Files\Common Files\VST3\`.

> **Tip:** Place `araa_bg.png` and `araa_bg_blink.jpg` next to the compiled binary inside `araa.vst3\Contents\x86_64-win\` (already bundled in the GitHub release zip).

---

## Repository Structure

```text
araa-vst3/
├── araa.jucer                     # JUCE Projucer project configuration
├── Source/
│   ├── ARAA_VST3_Backend.hpp      # Granular, warp, chroma, redux, reverb, comp & randomizer DSP
│   ├── ARAA_VST3_Frontend.hpp     # Reactive flat-2D UI, GlowKnobs, waveform & advanced drawer
│   ├── Mainplugin.cpp             # AudioProcessor / Editor wrapper, parameters & state I/O
│   ├── araa_bg.png                # Primary background artwork
│   ├── araa_bg_blink.jpg          # Closed-eye blink crossfade artwork
│   └── araa_bg.jpg                # Legacy background fallback
└── README.md
```

---

## Roadmap

- **Spectral Engine (FFT):** True FFT freeze, blur, smear, and harmonic extraction
- **Track ↔ Sample Spectral Morphing:** Dominant-frequency analysis to reduce masking
- **Transient-Aware Slicing:** Interactive waveform slice markers and smoother grain crossfades
- **Offline Render & Export:** Background 32-bit float / 48 kHz renders up to 50s with WAV export
- **Strict Real-Time Safety:** Fully lock-free worker-thread loading and background warping
- **Embedded Assets & CMake:** Projucer `BinaryData` embedding and optional `CMakeLists.txt` for CI builds
- **Preset History & Favourites:** Save and recall favorite `A–D` seeds and recipes

---

## Contributing

- Keep DSP in `Source/ARAA_VST3_Backend.hpp` real-time safe and allocation-free inside `processBlock`.
- Keep UI in `Source/ARAA_VST3_Frontend.hpp` clean, flat-2D, and strictly within the drawer bounds (`y = 452..612`).
- Expose new host parameters in `Source/Mainplugin.cpp` and guard `setStateInformation` with byte-size checks for backward compatibility.
- Do **not** commit `Builds/`, `JuceLibraryCode/`, `.vst3/`, `.dll`, or `.lib` artifacts — publish compiled builds as zipped GitHub Releases.

---

<div align="center">

*Every generation should feel like a different creative decision made by a sound designer.*

</div>
