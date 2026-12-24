# araa

An intelligent ambient & granular **sample-transformation VST3 audio plugin** for Windows (x64), built with **JUCE** and **C++**.

> **Status:** `v0.1.0-alpha` (working prototype — active development)

---

## 1. What is `araa`?

**araa** turns short audio samples (WAV, AIFF, FLAC, OGG, MP3 — up to 30 seconds) and/or incoming DAW track audio into musical **ambient pads, evolving textures, drones, granular atmospheres, and experimental layers**.

Instead of a traditional rack of manually configured effects, `araa` focuses on:
- **6 intuitive macro controls** (`dream`, `grain`, `bloom`, `motion`, `deep`, `time`)
- **Intelligent, musical randomization** (`randomize` + `A / B / C / D` variation slots)
- **Built-in ambient FX & glue compression** so stacked granular voices stay lush and controlled
- **A flat-2D anime/manga-inspired reactive UI** that responds to live audio energy, transients, and mood palettes

**Product principle:** *Unpredictable sound design, controlled results, and music-ready output.*

---

## 2. What's Working Right Now (`v0.1.0-alpha`)

### Core Audio Engine (`Source/ARAA_VST3_Backend.hpp`)
- **4-voice overlapping granular slicer** with raised-cosine Hann windows:
  - `offset` (`0–95%`) — slice start position inside the loaded sample
  - `length` (`35–900 ms`) — grain size (tight rhythmic slices to silky ambient clouds)
  - `spray` (`0–100%`) — position scatter around the offset
  - `pan` (`0–100%`) — stereo spread across grain voices
  - `reverse` (`0–95%`) — probability of reversed grains
  - Subtle scale-quantized pitch intervals across voices
- **Sample playback controls:**
  - Drag-and-drop or browse loading (`WAV`, `AIFF`, `FLAC`, `OGG`, `MP3`, resampled to host rate, capped at 30s)
  - Independent `play` / `pause`, `solo`, and separate `smp gain` (`0.0–2.5x`, does not alter the dry track input)
  - Seamless rolling `freeze` loop buffer
- **Ambient FX chain:**
  - Resonant low-pass warmth filter + gentle saturation (`deep`)
  - Stereo chorus drift + slow auto-pan (`motion`)
  - Dual-window octave-up **shimmer** generator (`shimmer`)
  - **BPM-synced ping-pong diffusion delay** (reads host playhead BPM when available, fallback 120 BPM)
  - **6-comb, 3-allpass lush stereo reverb** (`bloom`)
- **Mix & safety:**
  - Global `dry / wet` blend control
  - Master soft-knee **glue compressor (`comp`)** + `std::tanh` soft-clipping protection to prevent clutter and clipping
- **Variation & randomization system:**
  - Seeded `randomize` button generating clearly distinct, musically bounded recipes across macros, granular slicer parameters, pitch intervals, shimmer, delay divisions, and reverb room size
  - **4 switchable variation slots (`A`, `B`, `C`, `D`)**
- **Engine toggles & musical settings:**
  - Toggle `granular`, `shimmer`, `space`, and `motion` independently
  - Root Key (`C`–`B`), Scale (`free`, `major`, `minor`, `dorian`, `pent`), and Mood Palette selector

### Reactive UI (`Source/ARAA_VST3_Frontend.hpp`)
- Compact `820 × 450` flat-2D window (expands smoothly to `820 × 620` via `v advanced`)
- Lowercase wide-tracked `a r a a` wordmark and floating glowing waveform with live playhead
- 6 custom rotary macro knobs with N/S/E/W ticks, glowing gradient arcs, and **velocity-sensitive light flare**
- Integrated anime artwork (`Source/araa_bg.jpg`) with dynamic mood tinting, drifting **sakura petals**, and RMS/transient-reactive outer border
- Expandable `v advanced` drawer for granular slicer, `dry/wet`, `comp`, `smp gain`, key/scale, mood, and engine switches

### Plugin Wrapper (`Source/Mainplugin.cpp`)
- Standard `juce::AudioProcessor` + `juce::AudioProcessorEditor` exposing host-automatable parameters (`dream`, `grain`, `bloom`, `motion`, `deep`, `time`, `dryWet`, `comp`, `freeze`, `samplePlay`, `sampleSolo`, `sampleGain`, `mood`, `rootKey`, `scale`)
- Host BPM reading via `AudioPlayHead::getPosition()`
- Plugin state save/restore (`getStateInformation` / `setStateInformation`)

---

## 3. Repository Structure

```text
araa-vst3/
├── araa.jucer                    # JUCE Projucer project configuration
├── Source/
│   ├── ARAA_VST3_Backend.hpp     # DSP engine, granular slicer, FX, compressor, randomizer
│   ├── ARAA_VST3_Frontend.hpp    # Flat-2D reactive UI, custom glow knobs, advanced drawer
│   ├── Mainplugin.cpp            # JUCE AudioProcessor / Editor wrapper & host parameters
│   └── araa_bg.jpg               # Background artwork loaded dynamically by the UI
└── README.md
```

---

## 4. Install Pre-Built Alpha (Windows x64)

1. Go to **Releases** → download `araa-win-x64.zip` from **`v0.1.0-alpha`**.
2. Extract `araa.vst3`.
3. Copy the **`araa.vst3`** folder to:
   ```text
   C:\Program Files\Common Files\VST3\
   ```
4. Rescan VST3 plugins in your DAW (tested target: **Ableton Live 12**) and load **`araa`** on an Audio Track.

---

## 5. Build from Source (Windows)

### Requirements
- **Windows 10/11 (x64)**
- **JUCE 8** (with **Projucer**) — standard modules only, no `juce_dsp` or external SDK required
- **Visual Studio 2022** with the *Desktop development with C++* workload

### Required JUCE Modules
`juce_audio_basics`, `juce_audio_devices`, `juce_audio_formats`, `juce_audio_plugin_client`, `juce_audio_processors`, `juce_audio_utils`, `juce_core`, `juce_data_structures`, `juce_events`, `juce_graphics`, `juce_gui_basics`, `juce_gui_extra`

### Steps
1. Open `araa.jucer` in **Projucer**.
2. Verify **File → Global Paths... → JUCE Modules** points to your JUCE `modules` folder.
3. Under **Project Settings**:
   - **Plugin Formats:** `VST3`
   - **Plugin Channel Configurations:** leave blank (uses `BusesProperties`) or `{2, 2}`
   - **Plugin is a Synth:** unchecked *(Audio Effect insert)*
4. Ensure all 3 code files (`ARAA_VST3_Backend.hpp`, `ARAA_VST3_Frontend.hpp`, `Mainplugin.cpp`) are linked from `Source/`.
5. Press **`Ctrl + S`** in Projucer to generate `Builds\VisualStudio2022\araa.sln`.
6. Open `araa.sln` in **Visual Studio 2022**, select **`Release` / `x64`**, and press **Build → Build Solution (`F7`)**.
7. Copy the compiled `Builds\VisualStudio2022\x64\Release\VST3\araa.vst3` into `C:\Program Files\Common Files\VST3\`.

*(Note: `Source/araa_bg.jpg` is loaded automatically if placed in `Source/` or next to `araa.dll` inside `araa.vst3\Contents\x86_64-win\`.)*

---

## 6. Roadmap — What's Planned Next

Here is what we are planning to build and refine together:

### DSP & Sound Design
- **Spectral Engine (FFT):** True FFT freeze, blur, smear, frequency shifting, and harmonic extraction
- **Dominant-Frequency Track ↔ Sample Morphing:** Analyse dominant frequency bands of both the live track and loaded sample so they blend cleanly without masking
- **Better Granular + Slicing:** Beat/transient-aware slice markers on the waveform, finer per-grain pitch/envelope/overlap control, and smoother reverse crossfades
- **Subtle Scale-Aware Auto-Tune:** Gentle, artifact-free pitch tracking & key locking (host key/scale where supported → audio estimation fallback → manual override)
- **Offline Long Render & Export:** Background offline render up to 50s at 48 kHz / 32-bit float with **24-bit/32-bit WAV export** and drag-to-DAW testing (Ableton Live 12)
- **Quality & Safety Checks:** Automated rejection/repair for silent renders, runaway feedback, excessive harshness, and mono/phase issues

### Architecture & Performance
- **Strict Real-Time Audio Safety:** Move all sample-loading/resampling/background rendering to worker threads with lock-free SPSC communication (zero locks or allocations inside `processBlock`)
- **Full State & Preset Persistence:** Save/restore variation recipes (`A–D` seeds), granular slicer parameters, and engine toggles in DAW projects
- **Embedded Binary Assets:** Bundle `araa_bg.jpg` directly via Projucer BinaryData so the `.vst3` is 100% self-contained on any PC
- **CMake Build Target:** Optional `CMakeLists.txt` alongside Projucer for automated CI builds and unit tests

### UI / UX
- **Mood-Specific Artwork & Palettes:** Seamless visual transitions for *dreamy*, *dark*, *cinematic*, *energetic*, and *ambient* moods
- **Interactive Waveform:** Click/drag `offset` and `length` slice overlay directly on the waveform
- **History & Favourites:** Revisit previous seeds and save favourite recipes

---

## 7. Collaborating

- All DSP lives in `Source/ARAA_VST3_Backend.hpp` — keep audio-thread code allocation-free and real-time safe.
- All UI lives in `Source/ARAA_VST3_Frontend.hpp` — keep surfaces flat 2D, compact, and legible (artwork must never obscure controls).
- Plugin/host glue lives in `Source/Mainplugin.cpp` — expose new automatable controls via `AudioParameter*` and keep state serialization in sync.
- Do **not** commit `Builds/`, `JuceLibraryCode/`, `.vst3/`, `.dll`, or `.lib` files to Git; publish compiled builds as zipped GitHub Releases instead.

---

## 8. Guiding Principle

> Every generation should feel like a different creative decision made by a sound designer. The computer should be free to experiment, but not free to ignore the user's intent, musical context, audio safety, or output quality.
