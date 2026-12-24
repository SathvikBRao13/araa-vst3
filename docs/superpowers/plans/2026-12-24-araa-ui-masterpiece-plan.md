# araa UI "Masterpiece" Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a "hot" UI state to the araa VST3 plugin UI (`Source/ARAA_VST3_Frontend.hpp`): when any control is turned too far (normalized position > 0.9), the UI reacts ambiently (knob color change, glow flare intensification, petal speed/alpha, waveform height pulse, bold wordmark, accent-styled boxes).

**Architecture:** UI-only changes, all inside `Source/ARAA_VST3_Frontend.hpp`. A new shared `anyHot` flag on the frontend aggregates "hot" from the 6 macro knobs and the advanced sliders; `GlowKnob` gains a hot flag used in its `paint()`; `ARAA_VST3_Frontend::paint()` uses `anyHot` for petals, waveform height, wordmark font, and the advanced drawer box border. Existing labels, ranges, callbacks and layout bounds are unchanged.

**Tech Stack:** JUCE 8 (headers only; no new dependencies). Build with Projucer/VS2022 on a machine with JUCE 8 installed; verification via REAPER (plugin loads, window opens).

**Spec:** `docs/superpowers/specs/2026-12-24-araa-ui-masterpiece-design.md`

## Global Constraints

- Modify only `Source/ARAA_VST3_Frontend.hpp`.
- Do not change any control's label, range, or `onChange`/callback wiring.
- Threshold rule: a control is "hot" iff its normalized position `n = (value - min) / (max - min) > 0.9`.
- `anyHot` is recomputed from all controls by `refreshHotState()`; it is true iff at least one control is hot.
- Use JUCE 8 APIs only; strict refcounting is on.
- No new files, no new dependencies, no font files.
- Commits use type prefixes: `feat:`, `fix:`, etc. (git-workflow skill).

## Review Focus

1. A knob at 0.91 must be hot; at 0.89 must not — pinned by Task 1's `isHot()` math (norm > 0.9) and Task 2's `refreshHotState()` aggregation; verify by building with Projucer and turning a macro knob to 91%/89% in REAPER.
2. Changing one control must not reset another control's hot state (aggregation is max) — pinned by Task 2's `refreshHotState()` (recomputes from all controls) and the visual check that two hot controls both show hot styling.
3. Hot state must not break the drag callbacks: knob `onChange` still fires and still sends the new value to the backend — verification: build + drag a knob past 90% in REAPER; the parameter dump (REAPER's ReaScript `TrackFX_GetParamValue`) must still return the new value.
4. Petals/waveform/wordmark must render identically when no control is hot (regression check) — verification: build + open the plugin with no sample/knob changes; compare against the pre-change capture.
5. The advanced drawer box border follows hot state only when `showAdvanced` is true — verification: expand `v advanced`, then turn a knob past 90%.

---

### Task 1: GlowKnob hot flag and accent colouring

**Files:**
- Modify: `Source/ARAA_VST3_Frontend.hpp` (the `GlowKnob` class)

**Interfaces:**
- Consumes: existing `setColors(const juce::Colour& p, const juce::Colour& s)` called from `applyMoodStyling` (line ~666).
- Produces:
  - `void setColors (const juce::Colour& p, const juce::Colour& s, const juce::Colour& a)` (3-arg version replaces the 2-arg one; callers updated)
  - `bool isHot() const` (returns true iff current slider value is > 0.9 of range)
  - `void setHot (bool hot)`
  - private `bool hot_ { false };`

- [ ] **Step 1: Change `GlowKnob::setColors` to take a third colour (`accent`)** — update the call in `applyMoodStyling` (pass `pal.accent`).

- [ ] **Step 2: Add hot state to `GlowKnob`**
In `GlowKnob`:
```cpp
bool isHot() const
{
    double v = slider.getValue();
    double span = juce::jmax (1e-9, slider.getMaximum() - slider.getMinimum());
    double norm = (v - slider.getMinimum()) / span;
    return norm > 0.9;
}
void setHot (bool hot) { hot_ = hot; }
bool hot_ { false };
```

- [ ] **Step 3: Use hot colours in `GlowKnob::paint()` (lines ~120–133) and intensify the aura**
The dial ellipse outline (line ~122) and the arc gradient endpoints (line ~131) must use `hot_ ? accent : primary` for the accent-driven parts (dial outline colour and arc gradient start/end colours).
Additionally, when `hot_` is true, intensify the aura: `auraR` (line ~104) increases by 15% of `r`, and the arc stroke width (line ~130, `2.8f + flare * 2.0f`) increases by a flat `+1.0f` in hot state.

- [ ] **Step 4: Verification**
Build with Projucer on a JUCE 8 machine; open the plugin in REAPER; no behaviour change until a knob exceeds 90%.

- [ ] **Step 5: Commit**
```bash
git add Source/ARAA_VST3_Frontend.hpp
git commit -m "feat: add hot state to GlowKnob with accent colouring"
```

### Task 2: Frontend aggregation of hot state (`anyHot`)

**Files:**
- Modify: `Source/ARAA_VST3_Frontend.hpp`

**Interfaces:**
- Consumes: Task 1's `GlowKnob::isHot()` / `setHot()`.
- Produces:
  - private member `bool anyHot { false };`
  - private method `void refreshHotState()`
  - `anyHot` used by Task 3.

- [ ] **Step 1: Add member and refresh method**
Near the other private members (line ~773), add:
```cpp
bool anyHot { false };
void refreshHotState()
{
    anyHot = false;
    for (int i = 0; i < 6; ++i)
    {
        bool h = knobs[static_cast<size_t>(i)]->isHot();
        if (h) anyHot = true;
        knobs[static_cast<size_t>(i)]->setHot (h);
    }
    // advanced sliders: offsetSlider, lengthSlider, spraySlider, panSlider, revSlider,
    // dryWetSlider, compSlider, sampleGainSlider — hot if value > 0.9 of range
    const juce::Slider* advSliders[] = { &offsetSlider, &lengthSlider, &spraySlider, &panSlider,
                                           &revSlider, &dryWetSlider, &compSlider, &sampleGainSlider };
    for (const juce::Slider* s : advSliders)
    {
        double span = juce::jmax (1e-9, s->getMaximum() - s->getMinimum());
        double norm = (s->getValue() - s->getMinimum()) / span;
        if (norm > 0.9) { anyHot = true; break; }
    }
}
```

- [ ] **Step 2: Wire refresh calls**
Call `refreshHotState()` (a) in each macro knob `onChange` lambda (lines ~209–221) after setting the backend value, (b) in each advanced slider's `onValueChange` (created in `addAdvSlider`, line ~322) after calling `fn(v)`, (c) in the `randomize` onClick (after setting slider values at lines ~252–256), and (d) in `timerCallback()` after the `setValueFromHost` block (lines ~748–753), since host updates can push a value above the threshold.

- [ ] **Step 3: Verification**
Build with Projucer; in REAPER turn one macro knob beyond 90% (e.g. `time` up to 27s+) and confirm the UI starts reacting (Task 3). Turning it back below must clear hot (refresh recomputes).

- [ ] **Step 4: Commit**
```bash
git add Source/ARAA_VST3_Frontend.hpp
git commit -m "feat: aggregate hot state from all controls"
```

### Task 3: Ambient paint reactions in `ARAA_VST3_Frontend::paint()`

**Files:**
- Modify: `Source/ARAA_VST3_Frontend.hpp` (`ARAA_VST3_Frontend::paint()`, `resized()` box layout untouched)

**Interfaces:**
- Consumes: `anyHot` (Task 2).

- [ ] **Step 1: Petals** (movement in `timerCallback()` lines ~736–743; alpha in `paint()` line ~475)
In `timerCallback()`, in the petal loop, define `const float petalBoost = anyHot ? 0.35f : 0.0f;` and change the speed factors to include it:
`p.x += p.vx * (1.0f + smoothedTransient * 2.5f + petalBoost);`
`p.y += p.vy * (1.0f + smoothedRms * 1.6f + petalBoost);`
In `paint()`, in the petal drawing loop (line ~475), the alpha becomes `0.42f + hit * 0.25f + petalBoost * 0.5f` (i.e. base 0.42, +0.25*hit, +0.5*petalBoost when hot).

- [ ] **Step 2: Waveform height** (line ~500, `const float wfMaxH = 44.0f;`): use `const float wfMaxH = 44.0f + (anyHot ? 10.0f : 0.0f);`.

- [ ] **Step 3: Wordmark font** (line ~482, `g.setFont (juce::FontOptions (21.0f, juce::Font::plain));`): when `anyHot`, use `24.0f` and `juce::Font::bold`.

- [ ] **Step 4: Advanced drawer box border** (lines ~548–552, `g.drawRoundedRectangle (adv, 6.0f, 1.0f);`): stroke colour uses `anyHot ? pal.accent : pal.primary` alpha 0.35→0.85 in hot state.

- [ ] **Step 5: Verification**
Build with Projucer; in REAPER, turn a macro knob past 90%, confirm petals speed up, waveform bars grow, wordmark bolds, drawer border turns accent (when `advanced` is expanded).

- [ ] **Step 6: Commit**
```bash
git add Source/ARAA_VST3_Frontend.hpp
git commit -m "feat: ambient hot-state paint reactions"
```
