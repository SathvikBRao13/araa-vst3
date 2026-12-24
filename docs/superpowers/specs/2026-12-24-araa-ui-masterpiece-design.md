# Design: araa VST3 UI "masterpiece" stylization (branch `gourav`)

- Date: 2026-12-24
- Scope: UI only (`Source/ARAA_VST3_Frontend.hpp`)
- Status: proposed, awaiting your approval

## Intent

The `araa` VST3 plugin (a JUCE C++ audio plugin; UI lives entirely in
`Source/ARAA_VST3_Frontend.hpp`) currently looks good but flat. When a knob
is turned too much, the UI should react in an ambient way: glow flare,
sakura petals, waveform pulse, **knob color change**, **font changes**,
and **box styling** around the controls.

This is the UI-only part of the project. The sound engine
(`Source/ARAA_VST3_Backend.hpp`) and the DAW glue (`Source/Mainplugin.cpp`)
are NOT in scope.

## Goals

1. A "hot" state triggers when a control's normalized position passes
   0.90 (90% of its range).
2. Hot state produces ambient, continuous UI reaction:
   - every `GlowKnob` in hot state gets a stronger aura and its dial
     border/glow switches to the palette accent colour;
   - sakura petals speed up and glow brighter;
   - the waveform bars grow slightly and pulse (existing RMS path, amplified);
   - the outer neon border and the advanced-drawer box switch to accent.
3. Font/box changes: wordmark bolded; bottom-bar buttons get accent-tinted
   hover/on states; the advanced drawer box gets an accent border when any
   control is hot.

## Non-goals

- No backend/audio changes.
- No layout restructuring: base 820×450, expanded 820×620 (existing bounds
  in `resized()` stay).
- No new dependencies, no new font files.
- No changes to control labels, ranges, or callbacks (values still map 1:1
  to backend parameters).

## Constraints

- Single file: `Source/ARAA_VST3_Frontend.hpp`.
- JUCE 8 APIs only (juce::Component / juce::Graphics / juce::Slider /
  juce::LookAndFeel), strict refcounted pointers enabled in `araa.jucer`.
- Must keep compiling under JUCE 8 / VS2022 (the host builds it).

## Approaches considered

A. **Enhance the existing style in-place** (chosen). Keep MoodPalette, N/S/E/W
   ticks, glow arcs, petals, waveform, bottom bar. Add a "hot" reaction to
   the existing `GlowKnob` flare mechanism and `paint()` overlay layers.
   - Pro: smallest diff, matches artboard, low risk.
   - Con: the hot reaction is bolted onto existing layers.
B. **Rewrite the whole UI** (rejected): too large, loses the reference
   artboard look.
C. **Add a separate overlay window** (rejected): VST3 hosts show plugin
   windows; an overlay would double-render.

## Decisions (mine, marked — change if you disagree)

1. Threshold: `norm > 0.9` where `norm = (value - min) / (max - min)`
   for a slider/knob. Hot state is derived as the max over all controls.
2. Hot-state colours: a knob switches from its palette `primary` to
   `accent` for its aura/dial border; the wordmark and outer border use
   `accent` when hot.
3. Petal animation: in hot state, petal speed multiplier increases
   (constant 1.0 -> ~1.35) and alpha raises.
4. Waveform: in hot state, `wfMaxH` grows slightly (44 -> ~54 px) so bars
   look "louder" (amplitude-driven, no data change).
5. Font: wordmark (currently "a r a a", line 482) changes from plain 21 to
   bold 24 in hot state; other fonts unchanged.
6. Boxes: the advanced drawer rounded rectangle (line 548) gets an accent
   border stroke when any control is hot.

## Implementation plan (for the builder)

- `GlowKnob`: compute `hot = norm > 0.9`; use hot colours and stronger
  aura when hot.
- `ARAA_VST3_Frontend`: add a `hot` bool aggregated from all knob/slider
  hot states (via a shared lambda set in the `onChange` handlers and
  advanced sliders).
- `paint()`: petals speed/alpha from `hot`; waveform `wfMaxH` from `hot`;
  wordmark font from `hot`; drawer border from `hot`.
- Keep every existing callback/range/label unchanged.

Next step after your approval: superpowers:writing-plans, then implementation
with the design skills (design-taste-frontend, better-colors,
better-typography, animation-principles, better-layout) loaded for the
implementation choices.
