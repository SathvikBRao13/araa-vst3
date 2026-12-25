#pragma once

#include <JuceHeader.h>
#include "ARAA_VST3_Backend.hpp"
#include <array>
#include <cmath>
#include <functional>

class ARAA_VST3_Frontend : public juce::Component,
                           public juce::FileDragAndDropTarget,
                           private juce::Timer
{
public:
    struct MoodPalette
    {
        juce::Colour primary;
        juce::Colour secondary;
        juce::Colour accent;
    };

    static MoodPalette getPalette (int moodIndex)
    {
        switch (moodIndex)
        {
            case 0:  return { juce::Colour (0xFFFF55A3), juce::Colour (0xFFB478FF), juce::Colour (0xFFFFC1E3) }; // dreamy pink/lavender
            case 1:  return { juce::Colour (0xFFFF2A55), juce::Colour (0xFF5D1260), juce::Colour (0xFFFF7A96) }; // dark crimson
            case 2:  return { juce::Colour (0xFFFFB703), juce::Colour (0xFF7B2CBF), juce::Colour (0xFFFFE082) }; // cinematic amber
            case 3:  return { juce::Colour (0xFFFFE600), juce::Colour (0xFFFF2E93), juce::Colour (0xFFFFF59D) }; // energetic
            default: return { juce::Colour (0xFFFF4DA6), juce::Colour (0xFF9F7AEA), juce::Colour (0xFFFFB3D9) }; // signature araa pink/lavender
        }
    }

    // Shared clean Figma-style typography helper (prefers Inter, falls back to Segoe UI Light / Segoe UI)
    static juce::Font makeUiFont (float size, float tracking = 0.04f, bool light = true)
    {
        static juce::String cachedLight;
        static juce::String cachedRegular;
        static bool resolved = false;
        if (! resolved)
        {
            const auto names = juce::Font::findAllTypefaceNames();
            if (names.contains ("Inter"))
            {
                cachedLight = "Inter";
                cachedRegular = "Inter";
            }
            else
            {
                cachedLight = names.contains ("Segoe UI Light") ? "Segoe UI Light"
                            : names.contains ("Calibri Light")  ? "Calibri Light"
                                                                : "Segoe UI";
                cachedRegular = names.contains ("Segoe UI Semilight") ? "Segoe UI Semilight"
                              : names.contains ("Segoe UI")           ? "Segoe UI"
                                                                      : cachedLight;
            }
            resolved = true;
        }

        const auto& family = light ? cachedLight : cachedRegular;
        juce::Font f { juce::FontOptions {}.withName (family).withHeight (size) };
        f.setExtraKerningFactor (tracking);
        return f;
    }

    // Exact Figma look-and-feel: white vertical pill thumbs + true capsule engine pills + wireframe vector icons
    class AraaLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        juce::Colour accent { 0xFFFF4DA6 };
        juce::Colour textTint { 0xFFE6C2D6 }; // Soft blush-rose matching Figma screenshot

        juce::Font getComboBoxFont (juce::ComboBox&) override
        {
            return ARAA_VST3_Frontend::makeUiFont (12.0f, 0.04f, false);
        }

        juce::Font getPopupMenuFont() override
        {
            return ARAA_VST3_Frontend::makeUiFont (12.0f, 0.04f, false);
        }

        static void drawAraaIcon (juce::Graphics& g, const juce::String& icon,
                                  float cx, float cy, float s, juce::Colour col)
        {
            g.setColour (col);
            const juce::PathStrokeType stroke (1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

            if (icon == "chevDown")
            {
                juce::Path p;
                p.startNewSubPath (cx - s * 0.44f, cy - s * 0.16f);
                p.lineTo (cx, cy + s * 0.28f);
                p.lineTo (cx + s * 0.44f, cy - s * 0.16f);
                g.strokePath (p, stroke);
            }
            else if (icon == "chevUp")
            {
                juce::Path p;
                p.startNewSubPath (cx - s * 0.44f, cy + s * 0.22f);
                p.lineTo (cx, cy - s * 0.22f);
                p.lineTo (cx + s * 0.44f, cy + s * 0.22f);
                g.strokePath (p, stroke);
            }
            else if (icon == "shuffle")
            {
                juce::Path p;
                p.startNewSubPath (cx - s * 0.48f, cy - s * 0.28f);
                p.lineTo (cx - s * 0.20f, cy - s * 0.28f);
                p.lineTo (cx + s * 0.18f, cy + s * 0.28f);
                p.lineTo (cx + s * 0.46f, cy + s * 0.28f);
                p.startNewSubPath (cx - s * 0.48f, cy + s * 0.28f);
                p.lineTo (cx - s * 0.20f, cy + s * 0.28f);
                p.lineTo (cx + s * 0.18f, cy - s * 0.28f);
                p.lineTo (cx + s * 0.46f, cy - s * 0.28f);
                // Crisp arrowheads matching uploaded icon strip
                p.startNewSubPath (cx + s * 0.28f, cy - s * 0.46f);
                p.lineTo (cx + s * 0.48f, cy - s * 0.28f);
                p.lineTo (cx + s * 0.28f, cy - s * 0.10f);
                p.startNewSubPath (cx + s * 0.28f, cy + s * 0.10f);
                p.lineTo (cx + s * 0.48f, cy + s * 0.28f);
                p.lineTo (cx + s * 0.28f, cy + s * 0.46f);
                g.strokePath (p, stroke);
            }
            else if (icon == "play")
            {
                juce::Path p;
                p.startNewSubPath (cx - s * 0.28f, cy - s * 0.40f);
                p.lineTo (cx + s * 0.38f, cy);
                p.lineTo (cx - s * 0.28f, cy + s * 0.40f);
                p.closeSubPath();
                g.strokePath (p, stroke);
            }
            else if (icon == "pause")
            {
                g.drawLine (cx - s * 0.20f, cy - s * 0.38f, cx - s * 0.20f, cy + s * 0.38f, 1.4f);
                g.drawLine (cx + s * 0.20f, cy - s * 0.38f, cx + s * 0.20f, cy + s * 0.38f, 1.4f);
            }
            else if (icon == "headphones")
            {
                juce::Path band;
                band.addCentredArc (cx, cy + s * 0.04f, s * 0.38f, s * 0.40f, 0.0f,
                                    -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
                band.startNewSubPath (cx - s * 0.38f, cy + s * 0.04f);
                band.lineTo (cx - s * 0.38f, cy + s * 0.40f);
                band.startNewSubPath (cx + s * 0.38f, cy + s * 0.04f);
                band.lineTo (cx + s * 0.38f, cy + s * 0.40f);
                g.strokePath (band, stroke);
                g.drawRoundedRectangle (cx - s * 0.42f, cy + s * 0.06f, s * 0.18f, s * 0.36f, 1.4f, 1.25f);
                g.drawRoundedRectangle (cx + s * 0.24f, cy + s * 0.06f, s * 0.18f, s * 0.36f, 1.4f, 1.25f);
            }
            else if (icon == "snowflake")
            {
                // Exact vertical-axis 6-ray asterisk matching uploaded icon strip
                const float angles[3] { juce::MathConstants<float>::halfPi,
                                        juce::MathConstants<float>::pi / 6.0f,
                                        juce::MathConstants<float>::pi * 5.0f / 6.0f };
                for (float a : angles)
                {
                    const float dx = std::cos (a) * s * 0.44f;
                    const float dy = std::sin (a) * s * 0.44f;
                    g.drawLine (cx - dx, cy - dy, cx + dx, cy + dy, 1.3f);
                }
            }
            else if (icon == "folder")
            {
                juce::Path p;
                p.startNewSubPath (cx - s * 0.46f, cy - s * 0.34f);
                p.lineTo (cx - s * 0.10f, cy - s * 0.34f);
                p.lineTo (cx + s * 0.04f, cy - s * 0.16f);
                p.lineTo (cx + s * 0.46f, cy - s * 0.16f);
                p.lineTo (cx + s * 0.46f, cy + s * 0.36f);
                p.lineTo (cx - s * 0.46f, cy + s * 0.36f);
                p.closeSubPath();
                g.strokePath (p.createPathWithRoundedCorners (1.5f), stroke);
            }
            else if (icon == "power")
            {
                // Crisp wireframe power icon matching Figma icon strip weight
                juce::Path arc;
                arc.addCentredArc (cx, cy + s * 0.03f, s * 0.36f, s * 0.36f, 0.0f,
                                   0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
                g.strokePath (arc, stroke);
                g.drawLine (cx, cy - s * 0.42f, cx, cy - s * 0.02f, 1.35f);
            }
            else if (icon == "petal")
            {
                // Notched sakura petal outline matching uploaded icon strip
                juce::Path p;
                p.startNewSubPath (cx, cy - s * 0.22f);
                p.cubicTo (cx + s * 0.18f, cy - s * 0.56f, cx + s * 0.56f, cy - s * 0.10f, cx, cy + s * 0.48f);
                p.cubicTo (cx - s * 0.56f, cy - s * 0.10f, cx - s * 0.18f, cy - s * 0.56f, cx, cy - s * 0.22f);
                p.closeSubPath();
                g.strokePath (p, stroke);
            }
        }

        void drawComboBox (juce::Graphics& g, int width, int height, bool,
                           int, int, int, int, juce::ComboBox& cb) override
        {
            auto r = juce::Rectangle<float> (1.0f, 1.0f, static_cast<float> (width) - 2.0f, static_cast<float> (height) - 2.0f);
            // Subtle drop shadow for depth
            g.setColour (juce::Colour (0x55000000));
            g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 4.0f);

            g.setColour (cb.isMouseOver() ? juce::Colour (0xE01A1021) : juce::Colour (0xCC120B17));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (accent.withAlpha (cb.isMouseOver() ? 0.72f : 0.48f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            // Delicate top specular edge
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawLine (r.getX() + 4.0f, r.getY() + 0.8f, r.getRight() - 4.0f, r.getY() + 0.8f, 0.8f);

            // Minimal thin chevron matching Figma
            const float cx = static_cast<float> (width) - 12.0f;
            const float cy = static_cast<float> (height) * 0.5f;
            juce::Path chev;
            chev.startNewSubPath (cx - 3.5f, cy - 1.6f);
            chev.lineTo (cx, cy + 2.0f);
            chev.lineTo (cx + 3.5f, cy - 1.6f);
            g.setColour (textTint.withAlpha (0.80f));
            g.strokePath (chev, juce::PathStrokeType (1.2f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                               float sliderPos, float /*minPos*/, float /*maxPos*/,
                               const juce::Slider::SliderStyle, juce::Slider& s) override
        {
            const float cy = y + h * 0.5f;
            const float trackX = static_cast<float> (x) + 2.0f;
            const float trackW = static_cast<float> (w) - 4.0f;
            const bool active = s.isMouseOverOrDragging();

            // Subtle groove shadow
            g.setColour (juce::Colour (0x55000000));
            g.fillRoundedRectangle (trackX, cy - 0.5f, trackW, 3.0f, 1.5f);

            // Dark inactive track
            g.setColour (juce::Colour (0xFF281D30));
            g.fillRoundedRectangle (trackX, cy - 1.5f, trackW, 3.0f, 1.5f);

            // Vibrant active fill
            const float fillW = juce::jmax (0.0f, sliderPos - trackX);
            g.setColour (active ? accent.brighter (0.16f) : accent);
            g.fillRoundedRectangle (trackX, cy - 1.5f, fillW, 3.0f, 1.5f);

            // Soft thumb shadow & hover halo
            g.setColour (juce::Colour (0x66000000));
            g.fillRoundedRectangle (sliderPos - 2.0f, cy - 5.5f, 4.4f, 13.5f, 2.0f);
            if (active)
            {
                g.setColour (accent.withAlpha (s.isMouseButtonDown() ? 0.50f : 0.26f));
                g.fillRoundedRectangle (sliderPos - 5.0f, cy - 8.5f, 10.0f, 17.0f, 5.0f);
            }

            // Signature white vertical pill thumb from Figma
            const float tw = active ? 4.6f : 4.0f;
            const float th = active ? 14.5f : 13.0f;
            g.setColour (juce::Colours::white);
            g.fillRoundedRectangle (sliderPos - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.5f);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                   const juce::Colour&, bool shouldDrawButtonAsHighlighted,
                                   bool shouldDrawButtonAsDown) override
        {
            const auto prop = b.getProperties().getWithDefault ("araaStyle", juce::String ("ghost")).toString();
            const bool isOn = b.getToggleState();

            // Inset slightly so shadows, outlines, and hover tints NEVER bleed outside component bounds
            auto r = b.getLocalBounds().toFloat().reduced (1.5f);
            if (r.getWidth() <= 2.0f || r.getHeight() <= 2.0f) return;

            if (prop == "pill")
            {
                const float rad = r.getHeight() * 0.5f;
                // Subtle bottom drop shadow
                g.setColour (juce::Colour (0x55000000));
                g.fillRoundedRectangle (r.translated (0.0f, 1.2f), rad);

                if (isOn)
                {
                    g.setColour (accent.withAlpha (shouldDrawButtonAsDown ? 0.85f : 1.0f));
                    g.fillRoundedRectangle (r, rad);
                    // Crisp top inner specular highlight
                    g.setColour (juce::Colours::white.withAlpha (0.20f));
                    g.drawRoundedRectangle (r.reduced (0.6f), rad, 0.8f);
                }
                else
                {
                    g.setColour (shouldDrawButtonAsHighlighted ? juce::Colour (0xD81E1225) : juce::Colour (0xB8120B17));
                    g.fillRoundedRectangle (r, rad);
                    g.setColour (accent.withAlpha (shouldDrawButtonAsHighlighted ? 0.82f : 0.52f));
                    g.drawRoundedRectangle (r, rad, 1.0f);
                    // Right-side hollow status dot matching Figma
                    g.setColour (textTint.withAlpha (0.34f));
                    g.fillEllipse (r.getRight() - 14.0f, r.getCentreY() - 2.5f, 5.0f, 5.0f);
                }
            }
            else if (prop == "slot")
            {
                // Subtle drop shadow
                g.setColour (juce::Colour (0x55000000));
                g.fillRoundedRectangle (r.translated (0.0f, 1.2f), 4.0f);

                if (isOn)
                {
                    g.setColour (accent.withAlpha (shouldDrawButtonAsDown ? 0.86f : 1.0f));
                    g.fillRoundedRectangle (r, 4.0f);
                    g.setColour (juce::Colours::white.withAlpha (0.22f));
                    g.drawLine (r.getX() + 3.0f, r.getY() + 0.8f, r.getRight() - 3.0f, r.getY() + 0.8f, 0.8f);
                }
                else
                {
                    g.setColour (shouldDrawButtonAsHighlighted ? accent.withAlpha (0.16f) : juce::Colour (0x88120B17));
                    g.fillRoundedRectangle (r, 4.0f);
                    g.setColour (accent.withAlpha (shouldDrawButtonAsHighlighted ? 0.86f : 0.55f));
                    g.drawRoundedRectangle (r, 4.0f, 1.0f);
                }
            }
            else // "ghost" — strictly clipped inside button box
            {
                if (shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown)
                {
                    g.saveState();
                    g.reduceClipRegion (b.getLocalBounds().reduced (1));
                    g.setColour (accent.withAlpha (shouldDrawButtonAsDown ? 0.20f : 0.09f));
                    g.fillRoundedRectangle (r, 4.0f);
                    g.restoreState();
                }
            }
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            const auto prop = b.getProperties().getWithDefault ("araaStyle", juce::String ("ghost")).toString();
            const auto icon = b.getProperties().getWithDefault ("araaIcon",  juce::String ()).toString();
            const bool isOn = b.getToggleState();

            if (prop == "pill")
            {
                g.setFont (ARAA_VST3_Frontend::makeUiFont (12.0f, 0.06f, false));
                g.setColour (isOn ? juce::Colours::white.withAlpha (0.96f) : textTint.withAlpha (0.86f));
                g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (14), juce::Justification::centredLeft);
            }
            else if (prop == "slot")
            {
                g.setFont (ARAA_VST3_Frontend::makeUiFont (12.0f, 0.02f, false));
                g.setColour (isOn ? juce::Colours::white : juce::Colours::white.withAlpha (0.88f));
                g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
            }
            else if (prop == "close")
            {
                g.setFont (ARAA_VST3_Frontend::makeUiFont (16.0f, 0.0f, true));
                g.setColour (b.isOver() ? juce::Colours::white : textTint.withAlpha (0.72f));
                g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
            }
            else
            {
                g.setFont (ARAA_VST3_Frontend::makeUiFont (12.5f, 0.05f, true));
                const auto onCol = b.findColour (juce::TextButton::textColourOnId);
                const auto offCol = b.findColour (juce::TextButton::textColourOffId);
                const auto textCol = isOn ? onCol : offCol;

                if (icon.isNotEmpty())
                {
                    const auto bounds = b.getLocalBounds().reduced (2, 0);
                    drawAraaIcon (g, icon, static_cast<float> (bounds.getX()) + 9.0f,
                                  static_cast<float> (bounds.getCentreY()), 11.2f, textCol);
                    g.setColour (textCol);
                    g.drawText (b.getButtonText(), bounds.withTrimmedLeft (20), juce::Justification::centredLeft);
                }
                else
                {
                    g.setColour (textCol);
                    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
                }
            }
        }
    };

    class InvisibleKnobLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int, int, int, int,
                               float, float, float, juce::Slider&) override {}
    };

    // Minimalist anime-styled knob matching the reference image (N/S/E/W ticks + thin glowing arc + needle)
    class GlowKnob : public juce::Component
    {
    public:
        GlowKnob (const juce::String& labelText, double minVal, double maxVal, double defaultVal)
            : title (labelText)
        {
            slider.setLookAndFeel (&invisibleLAF);
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.setRange (minVal, maxVal, (maxVal - minVal) > 5.0 ? 0.5 : 0.001);
            slider.setValue (defaultVal, juce::dontSendNotification);
            slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.20f,
                                        juce::MathConstants<float>::pi * 2.80f,
                                        true);
            slider.onDragStart = [this] { dragging = true; if (onGestureStart) onGestureStart(); };
            slider.onDragEnd   = [this] { dragging = false; if (onGestureEnd) onGestureEnd(); };
            slider.onValueChange = [this]
            {
                const double nowVal = slider.getValue();
                const double span = juce::jmax (0.001, slider.getMaximum() - slider.getMinimum());
                flare = juce::jlimit (0.0f, 1.0f, flare + static_cast<float> (std::abs (nowVal - lastVal) / span) * 4.5f);
                lastVal = nowVal;
                if (onChange) onChange (static_cast<float> (nowVal));
            };
            lastVal = defaultVal;
            displayNorm = static_cast<float> ((defaultVal - minVal) / juce::jmax (0.001, maxVal - minVal));
            addAndMakeVisible (slider);
        }

        ~GlowKnob() override { slider.setLookAndFeel (nullptr); }

        void setColors (juce::Colour p, juce::Colour s, juce::Colour a) { primary = p; secondary = s; accent = a; }
        void triggerFlare (float a) { flare = juce::jlimit (0.0f, 1.0f, flare + a); }
        bool isHot() const
        {
            const double span = juce::jmax (1e-9, slider.getMaximum() - slider.getMinimum());
            const double n = (slider.getValue() - slider.getMinimum()) / span;
            return n > 0.9;
        }
        void setHot (bool hot) { hot_ = hot; }
        void tickAnimation (float rms, float dt)
        {
            const float f30 = dt * 30.0f;
            flare *= std::pow (0.85f, f30);
            pulse += (rms - pulse) * (1.0f - std::pow (0.86f, f30));

            const float hoverTarget = slider.isMouseOverOrDragging() ? 1.0f : 0.0f;
            hoverAmount += (hoverTarget - hoverAmount) * (1.0f - std::exp (-dt * 18.0f));

            const float targetNorm = static_cast<float> ((slider.getValue() - slider.getMinimum())
                                                         / juce::jmax (0.001, slider.getMaximum() - slider.getMinimum()));
            const float speed = dragging ? 42.0f : 14.0f;
            displayNorm += (targetNorm - displayNorm) * (1.0f - std::exp (-dt * speed));
        }

        void setValueFromHost (float v)
        {
            if (dragging) return;
            if (std::abs (v - static_cast<float> (slider.getValue())) > 0.004f)
            {
                slider.setValue (v, juce::dontSendNotification);
                lastVal = v;
            }
        }

        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat();
            const float labelH = 22.0f;
            auto dial = b.withTrimmedTop (6.0f).withTrimmedBottom (labelH + 4.0f);
            const float size = juce::jmin (dial.getWidth(), dial.getHeight()) - 14.0f;
            auto circle = juce::Rectangle<float> (0, 0, size, size).withCentre (dial.getCentre());
            const float cx = circle.getCentreX();
            const float cy = circle.getCentreY();
            const float r = size * 0.5f;

            const float startA = juce::MathConstants<float>::pi * 1.20f;
            const float endA = juce::MathConstants<float>::pi * 2.80f;
            const float norm = juce::jlimit (0.0f, 1.0f, displayNorm);
            const float valA = startA + norm * (endA - startA);

            // Soft reactive outer halo (expands & shifts to accent in hot state)
            const float glow = juce::jlimit (0.08f, 0.95f, 0.14f + flare * 0.65f + pulse * 0.25f + hoverAmount * 0.22f + (dragging ? 0.16f : 0.0f));
            const float auraR = r + 7.0f + flare * 11.0f + hoverAmount * 4.0f + (hot_ ? r * 0.15f : 0.0f);
            const juce::Colour auraStart = hot_ ? accent : primary;
            juce::ColourGradient aura (auraStart.withAlpha (glow * 0.45f), cx, cy,
                                       auraStart.withAlpha (0.0f), cx + auraR, cy + auraR, true);
            g.setGradientFill (aura);
            g.fillEllipse (cx - auraR, cy - auraR, auraR * 2.0f, auraR * 2.0f);

            // Dynamic knob outline color: cool dim violet (low) -> primary (mid) -> accent (hot > 90%)
            const juce::Colour lowRim (0xFF5A4275);
            const juce::Colour dynamicRim = hot_ ? accent
                : ((norm < 0.5f)
                    ? lowRim.interpolatedWith (primary, norm * 2.0f)
                    : primary.interpolatedWith (juce::Colours::white.interpolatedWith (secondary, 0.35f), (norm - 0.5f) * 1.4f));

            // Minimal N / S / E / W tick marks matching reference image
            g.setColour ((hot_ ? accent : dynamicRim).withAlpha (0.55f + flare * 0.45f));
            const float tIn = r + 4.0f;
            const float tOut = r + 9.0f;
            g.drawLine (cx, cy - tIn, cx, cy - tOut, 1.1f);
            g.drawLine (cx, cy + tIn, cx, cy + tOut, 1.1f);
            g.drawLine (cx - tIn, cy, cx - tOut, cy, 1.1f);
            g.drawLine (cx + tIn, cy, cx + tOut, cy, 1.1f);

            // Soft drop shadow beneath flat 2D knob circle for refined depth
            g.setColour (juce::Colour (0x66000000));
            g.fillEllipse (circle.translated (0.0f, 2.5f));

            // Dark matte flat 2D knob interior with dynamic reactive outline (accent in hot state)
            g.setColour (juce::Colour (0xEC0E0A12));
            g.fillEllipse (circle);
            g.setColour (hot_ ? accent : dynamicRim.withAlpha (0.35f + norm * 0.45f + flare * 0.25f));
            g.drawEllipse (circle, hot_ ? 1.5f : (1.15f + flare * 0.7f));
            // Subtle inner top sheen
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawEllipse (circle.reduced (1.6f), 0.7f);

            // Thin glowing gradient progress arc (thicker + accent in hot state)
            if (norm > 0.003f)
            {
                juce::Path arc;
                arc.addCentredArc (cx, cy, r + 0.5f, r + 0.5f, 0.0f, startA, valA, true);
                const float strokeW = 2.8f + flare * 2.0f + (hot_ ? 1.0f : 0.0f);
                juce::ColourGradient arcGrad (hot_ ? accent : dynamicRim, cx - r, cy + r,
                                              hot_ ? accent : secondary, cx + r, cy - r, false);
                g.setGradientFill (arcGrad);
                g.strokePath (arc, juce::PathStrokeType (strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            // Razor-clean pointer line from center to outer rim
            g.setColour (juce::Colours::white.interpolatedWith (hot_ ? accent : primary, 0.35f).withAlpha (0.95f));
            g.drawLine (cx, cy,
                        cx + std::sin (valA) * (r + 1.0f),
                        cy - std::cos (valA) * (r + 1.0f), 1.6f);

            // Wide-tracked lowercase label underneath matching Figma blush-rose tint
            g.setColour (primary.interpolatedWith (juce::Colours::white, 0.56f).withAlpha (0.88f));
            g.setFont (ARAA_VST3_Frontend::makeUiFont (13.0f, 0.22f, true));
            g.drawText (title, 0, static_cast<int> (b.getHeight() - labelH),
                        getWidth(), static_cast<int> (labelH), juce::Justification::centred);
        }

        void resized() override { slider.setBounds (getLocalBounds().withTrimmedBottom (20)); }

        std::function<void (float)> onChange;
        std::function<void()> onGestureStart;
        std::function<void()> onGestureEnd;

    private:
        InvisibleKnobLookAndFeel invisibleLAF;
        juce::Slider slider;
        juce::String title;
        juce::Colour primary { 0xFFFF4DA6 };
        juce::Colour secondary { 0xFF9F7AEA };
        juce::Colour accent { 0xFFFFC1E3 };
        double lastVal { 0.0 };
        float displayNorm { 0.5f };
        float hoverAmount { 0.0f };
        float flare { 0.0f };
        float pulse { 0.0f };
        bool dragging { false };
        bool hot_ { false };
    };

    struct ParamCallbacks
    {
        std::function<void (int, float)> setMacro;
        std::function<void (int)> beginMacro;
        std::function<void (int)> endMacro;
        std::function<void (float)> setDryWet;
        std::function<void (float)> setDryLevel;
        std::function<void (float)> setWetLevel;
        std::function<void (float)> setComp;
        std::function<void (bool)> setFreeze;
        std::function<void (bool)> setSolo;
        std::function<void (bool)> setBypass;
        std::function<void (bool)> setSamplePlaying;
        std::function<void (float)> setSampleGain;
        std::function<void (int)> setMood;
        std::function<void (int)> setRootKey;
        std::function<void (int)> setScale;
        std::function<void (bool)> setWarpEnabled;
        std::function<void (int)> setWarpMode;
        std::function<void (float)> setWarpAmount;
        std::function<void (float)> setWarpRatio;
        std::function<void (int, float, float)> syncWarpParams;
        std::function<void (int)> setCompModel;
        std::function<void (float)> setReduxSampleRate;
        std::function<void (int)> setReduxBitDepth;
        std::function<void (float)> setReduxShape;
        std::function<void (float)> setReduxJitter;
        std::function<void (float)> setChroma;
        std::function<void (bool)>  setHarmony;
        std::function<void (bool)> toggleAdvancedHeight;
    };

    ARAA_VST3_Frontend (ARAA_VST3_Backend& backendRef, ParamCallbacks cb)
        : backend (backendRef), callbacks (std::move (cb))
    {
        setOpaque (true);
        loadBackgroundArtwork();
        initPetals();

        // 6 signature macro knobs matching reference image
        knobs[0] = std::make_unique<GlowKnob> ("dream",  0.0, 1.0, backend.getDream());
        knobs[1] = std::make_unique<GlowKnob> ("grain",  0.0, 1.0, backend.getGrain());
        knobs[2] = std::make_unique<GlowKnob> ("bloom",  0.0, 1.0, backend.getBloom());
        knobs[3] = std::make_unique<GlowKnob> ("motion", 0.0, 1.0, backend.getMotion());
        knobs[4] = std::make_unique<GlowKnob> ("deep",   0.0, 1.0, backend.getDeep());
        knobs[5] = std::make_unique<GlowKnob> ("time",   3.0, 30.0, backend.getTimeSec());

        for (int i = 0; i < 6; ++i)
        {
            knobs[static_cast<size_t> (i)]->onGestureStart = [this, i] { if (callbacks.beginMacro) callbacks.beginMacro (i); };
            knobs[static_cast<size_t> (i)]->onGestureEnd   = [this, i] { if (callbacks.endMacro)   callbacks.endMacro (i); };
            knobs[static_cast<size_t> (i)]->onChange       = [this, i] (float v)
            {
                if (callbacks.setMacro) callbacks.setMacro (i, v);
                else
                {
                    if (i == 0) backend.setDream (v);
                    else if (i == 1) backend.setGrain (v);
                    else if (i == 2) backend.setBloom (v);
                    else if (i == 3) backend.setMotion (v);
                    else if (i == 4) backend.setDeep (v);
                    else if (i == 5) backend.setTimeSec (v);
                }
                refreshHotState();
            };
            addAndMakeVisible (*knobs[static_cast<size_t> (i)]);
        }

        // Minimal bottom bar (vector wireframe icons drawn inside AraaLookAndFeel)
        advancedButton.setButtonText ("advanced");
        advancedButton.getProperties().set ("araaIcon", juce::String ("chevDown"));
        advancedButton.setClickingTogglesState (true);
        advancedButton.onClick = [this]
        {
            showAdvanced = advancedButton.getToggleState();
            advancedButton.getProperties().set ("araaIcon", juce::String (showAdvanced ? "chevUp" : "chevDown"));
            eyeBlinkTimer = 0.001f; // trigger real closed-eye artwork crossfade
            if (showAdvanced)
            {
                for (auto* c : advancedComponents)
                {
                    c->setVisible (true);
                    c->setAlpha (advancedAnim);
                }
            }
            if (callbacks.toggleAdvancedHeight)
                callbacks.toggleAdvancedHeight (showAdvanced);
            resized();
        };
        addAndMakeVisible (advancedButton);

        randomizeButton.setButtonText ("randomize");
        randomizeButton.getProperties().set ("araaIcon", juce::String ("shuffle"));
        randomizeButton.onClick = [this]
        {
            triggerRandomizeWithSync();
        };
        addAndMakeVisible (randomizeButton);

        const char* slotNames[4] { "A", "B", "C", "D" };
        for (int i = 0; i < 4; ++i)
        {
            slotButtons[static_cast<size_t> (i)].setButtonText (slotNames[i]);
            slotButtons[static_cast<size_t> (i)].setClickingTogglesState (true);
            slotButtons[static_cast<size_t> (i)].setRadioGroupId (202);
            slotButtons[static_cast<size_t> (i)].onClick = [this, i]
            {
                if (slotButtons[static_cast<size_t> (i)].getToggleState())
                {
                    backend.setActiveVariation (i);
                    syncUiToRecipe (backend.getVariationRecipe (i));
                    for (int k = 0; k < 5; ++k)
                        knobs[static_cast<size_t> (k)]->triggerFlare (0.45f);
                    slotSquash[static_cast<size_t> (i)] = 1.0f;
                    flashPulse = 0.55f;
                }
            };
            addAndMakeVisible (slotButtons[static_cast<size_t> (i)]);
        }
        slotButtons[static_cast<size_t> (juce::jlimit (0, 3, backend.getActiveVariation()))].setToggleState (
            true, juce::dontSendNotification);

        playButton.setClickingTogglesState (true);
        playButton.setToggleState (backend.isSamplePlaying(), juce::dontSendNotification);
        playButton.setButtonText (backend.isSamplePlaying() ? "play" : "pause");
        playButton.getProperties().set ("araaIcon", juce::String (backend.isSamplePlaying() ? "play" : "pause"));
        playButton.onClick = [this]
        {
            const bool p = playButton.getToggleState();
            playButton.setButtonText (p ? "play" : "pause");
            playButton.getProperties().set ("araaIcon", juce::String (p ? "play" : "pause"));
            playSquash = 1.0f;
            if (callbacks.setSamplePlaying) callbacks.setSamplePlaying (p);
            else backend.setSamplePlaying (p);
            // Preserves the exact current randomized effect settings across pause/resume
        };
        addAndMakeVisible (playButton);

        bypassButton.setButtonText ("bypass");
        bypassButton.getProperties().set ("araaIcon", juce::String ("power"));
        bypassButton.setClickingTogglesState (true);
        bypassButton.setToggleState (backend.isBypassed(), juce::dontSendNotification);
        bypassButton.onClick = [this]
        {
            const bool bp = bypassButton.getToggleState();
            bypassSquash = 1.0f;
            if (callbacks.setBypass) callbacks.setBypass (bp);
            else backend.setBypassed (bp);
        };
        addAndMakeVisible (bypassButton);

        freezeButton.setButtonText ("freeze");
        freezeButton.getProperties().set ("araaIcon", juce::String ("snowflake"));
        freezeButton.setClickingTogglesState (true);
        freezeButton.setToggleState (backend.getFreeze(), juce::dontSendNotification);
        freezeButton.onClick = [this]
        {
            const bool f = freezeButton.getToggleState();
            freezeSquash = 1.0f;
            if (callbacks.setFreeze) callbacks.setFreeze (f);
            else backend.setFreeze (f);
        };
        addAndMakeVisible (freezeButton);

        browseButton.setButtonText ("browse");
        browseButton.getProperties().set ("araaIcon", juce::String ("folder"));
        browseButton.onClick = [this] { openFileChooser(); };
        addAndMakeVisible (browseButton);

        // Internal top-right close button matching Figma mockup
        // (Note: VST3 hosts like Ableton Live still own the outer OS window title bar)
        closeButton.setButtonText (juce::CharPointer_UTF8 ("\xc3\x97"));
        closeButton.setTooltip ("close window");
        closeButton.onClick = [this]
        {
            if (auto* win = findParentComponentOfClass<juce::DocumentWindow>())
                win->closeButtonPressed();
            else if (auto* top = getTopLevelComponent())
                top->setVisible (false);
        };
        addAndMakeVisible (closeButton);

        // Advanced drawer controls (granular slicer + dry/wet + comp + sample gain + fx + scale)
        auto addAdvSlider = [this] (juce::Slider& s, double minV, double maxV, double val, std::function<void (float)> fn)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRange (minV, maxV, (maxV - minV) > 5.0 ? 1.0 : 0.01);
            s.setValue (val, juce::dontSendNotification);
            s.onValueChange = [this, fn, &s]
            {
                fn (static_cast<float> (s.getValue()));
                refreshHotState();
            };
            addChildComponent (s);
            advancedComponents.push_back (&s);
        };

        addAdvSlider (offsetSlider, 0.0, 0.95, backend.getGrainOffset(),    [this] (float v) { backend.setGrainOffset (v); });
        addAdvSlider (lengthSlider, 35.0, 900.0, backend.getGrainLengthMs(),[this] (float v) { backend.setGrainLengthMs (v); });
        addAdvSlider (spraySlider,  0.0, 1.0,  backend.getGrainSpray(),     [this] (float v) { backend.setGrainSpray (v); });
        addAdvSlider (panSlider,    0.0, 1.0,  backend.getGrainPanSpread(), [this] (float v) { backend.setGrainPanSpread (v); });
        addAdvSlider (revSlider,    0.0, 0.95, backend.getReverseChance(),  [this] (float v) { backend.setReverseChance (v); });

        addAdvSlider (dryWetSlider, 0.0, 1.0, backend.getDryLevel(), [this] (float v)
        {
            if (callbacks.setDryLevel) callbacks.setDryLevel (v);
            else backend.setDryLevel (v);
        });
        addAdvSlider (wetLevelSlider, 0.0, 1.0, backend.getWetLevel(), [this] (float v)
        {
            if (callbacks.setWetLevel) callbacks.setWetLevel (v);
            else backend.setWetLevel (v);
        });
        addAdvSlider (compSlider, 0.0, 1.0, backend.getCompAmount(), [this] (float v)
        {
            if (callbacks.setComp) callbacks.setComp (v);
            else backend.setCompAmount (v);
        });

        compModelBox.addItemList (juce::StringArray { "VCA", "Opto", "FB", "FF1", "FF2" }, 1);
        compModelBox.setSelectedId (backend.getCompModel() + 1, juce::dontSendNotification);
        compModelBox.onChange = [this]
        {
            const int m = juce::jmax (0, compModelBox.getSelectedId() - 1);
            if (callbacks.setCompModel) callbacks.setCompModel (m);
            else backend.setCompModel (m);
        };
        addChildComponent (compModelBox);
        advancedComponents.push_back (&compModelBox);

        addAdvSlider (sampleGainSlider, 0.0, 2.5, backend.getSampleGain(), [this] (float v)
        {
            if (callbacks.setSampleGain) callbacks.setSampleGain (v);
            else backend.setSampleGain (v);
        });

        addAdvSlider (reduxRateSlider, 0.0, 1.0, backend.getReduxSampleRate(), [this] (float v)
        {
            if (callbacks.setReduxSampleRate) callbacks.setReduxSampleRate (v);
            else backend.setReduxSampleRate (v);
        });
        addAdvSlider (reduxBitsSlider, 1.0, 16.0, backend.getReduxBitDepth(), [this] (float v)
        {
            if (callbacks.setReduxBitDepth) callbacks.setReduxBitDepth (static_cast<int> (v));
            else backend.setReduxBitDepth (static_cast<int> (v));
        });
        addAdvSlider (reduxShapeSlider, 0.0, 1.0, backend.getReduxShape(), [this] (float v)
        {
            if (callbacks.setReduxShape) callbacks.setReduxShape (v);
            else backend.setReduxShape (v);
        });
        addAdvSlider (reduxJitterSlider, 0.0, 1.0, backend.getReduxJitter(), [this] (float v)
        {
            if (callbacks.setReduxJitter) callbacks.setReduxJitter (v);
            else backend.setReduxJitter (v);
        });

        // Sleek mini GlowKnob for improved Redux2 (16 -> 3 bits & 1.0 -> 0.22 rate!)
        reduxKnob = std::make_unique<GlowKnob> ("redux", 0.0, 1.0,
            juce::jlimit (0.0f, 1.0f, (1.0f - backend.getReduxSampleRate()) / 0.78f));
        reduxKnob->onChange = [this] (float v)
        {
            const float rate  = juce::jlimit (0.22f, 1.0f, 1.0f - v * 0.78f);
            const int   bits  = juce::jlimit (3, 16, 16 - static_cast<int> (std::round (v * 13.0f)));
            const float shape = juce::jlimit (0.35f, 1.0f, 1.0f - v * 0.65f);
            const float jit   = v * 0.28f;
            if (callbacks.setReduxSampleRate) callbacks.setReduxSampleRate (rate);
            else backend.setReduxSampleRate (rate);
            if (callbacks.setReduxBitDepth) callbacks.setReduxBitDepth (bits);
            else backend.setReduxBitDepth (bits);
            if (callbacks.setReduxShape) callbacks.setReduxShape (shape);
            else backend.setReduxShape (shape);
            if (callbacks.setReduxJitter) callbacks.setReduxJitter (jit);
            else backend.setReduxJitter (jit);
            refreshHotState();
        };
        addChildComponent (*reduxKnob);
        advancedComponents.push_back (reduxKnob.get());

        // Sleek mini GlowKnob for Chroma-inspired key/scale color harmonics ("tuner")
        chromaKnob = std::make_unique<GlowKnob> ("tuner", 0.0, 1.0, backend.getChromaAmount());
        chromaKnob->onChange = [this] (float v)
        {
            if (callbacks.setChroma) callbacks.setChroma (v);
            else backend.setChromaAmount (v);
            refreshHotState();
        };
        addChildComponent (*chromaKnob);
        advancedComponents.push_back (chromaKnob.get());

        auto addAdvToggle = [this] (juce::TextButton& b, const char* txt, bool initial, std::function<void (bool)> fn)
        {
            b.setButtonText (txt);
            b.setClickingTogglesState (true);
            b.setToggleState (initial, juce::dontSendNotification);
            b.onClick = [fn, &b] { fn (b.getToggleState()); };
            addChildComponent (b);
            advancedComponents.push_back (&b);
        };

        addAdvToggle (famGrainBtn,   "granular", backend.isGranularEnabled(), [this] (bool v) { backend.setGranularEnabled (v); pillSquash[0] = 1.0f; });
        addAdvToggle (famShimmerBtn, "shimmer",  backend.isShimmerEnabled(),  [this] (bool v) { backend.setShimmerEnabled (v);  pillSquash[1] = 1.0f; });
        addAdvToggle (famSpaceBtn,   "space",    backend.isSpaceEnabled(),    [this] (bool v) { backend.setSpaceEnabled (v);    pillSquash[2] = 1.0f; });
        addAdvToggle (famMotionBtn,  "motion",   backend.isMotionEnabled(),   [this] (bool v) { backend.setMotionEnabled (v);   pillSquash[3] = 1.0f; });
        addAdvToggle (famWarpBtn,    "warp",     backend.isWarpEnabled(),     [this] (bool v)
        {
            if (callbacks.setWarpEnabled) callbacks.setWarpEnabled (v);
            else backend.setWarpEnabled (v);
        });
        addAdvToggle (famHarmonyBtn, "harmony",  backend.isHarmonyEnabled(),  [this] (bool v)
        {
            if (callbacks.setHarmony) callbacks.setHarmony (v);
            else backend.setHarmonyEnabled (v);
        });

        warpModeBox.addItemList (juce::StringArray { "off", "beats", "tones", "texture", "complexPro", "reverse" }, 1);
        warpModeBox.setSelectedId (backend.getWarpMode() + 1, juce::dontSendNotification);
        warpModeBox.onChange = [this]
        {
            const int m = juce::jmax (0, warpModeBox.getSelectedId() - 1);
            if (callbacks.setWarpMode) callbacks.setWarpMode (m);
            else { backend.setWarpMode (m); backend.tickWarpRender(); }
        };
        addChildComponent (warpModeBox);
        advancedComponents.push_back (&warpModeBox);

        addAdvSlider (warpAmountSlider, 0.0, 1.0, backend.getWarpAmount(), [this] (float v)
        {
            if (callbacks.setWarpAmount) callbacks.setWarpAmount (v);
            else { backend.setWarpAmount (v); backend.tickWarpRender(); }
        });

        moodBox.addItemList (juce::StringArray { "dreamy", "dark", "cinematic", "energetic", "araa pink" }, 1);
        moodBox.setSelectedId (backend.getDirectionMood() + 1, juce::dontSendNotification);
        moodBox.onChange = [this]
        {
            const int m = juce::jmax (0, moodBox.getSelectedId() - 1);
            if (callbacks.setMood) callbacks.setMood (m);
            else backend.setDirectionMood (m);
            applyMoodStyling();
        };
        addChildComponent (moodBox);
        advancedComponents.push_back (&moodBox);

        keyBox.addItemList (juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
        keyBox.setSelectedId (backend.getRootKey() + 1, juce::dontSendNotification);
        keyBox.onChange = [this]
        {
            const int k = juce::jmax (0, keyBox.getSelectedId() - 1);
            if (callbacks.setRootKey) callbacks.setRootKey (k);
            else backend.setRootKey (k);
        };
        addChildComponent (keyBox);
        advancedComponents.push_back (&keyBox);

        scaleBox.addItemList (juce::StringArray { "free", "major", "minor", "dorian", "pent", "p-dom" }, 1);
        scaleBox.setSelectedId (backend.getScaleType() + 1, juce::dontSendNotification);
        scaleBox.onChange = [this]
        {
            const int s = juce::jmax (0, scaleBox.getSelectedId() - 1);
            if (callbacks.setScale) callbacks.setScale (s);
            else backend.setScaleType (s);
        };
        addChildComponent (scaleBox);
        advancedComponents.push_back (&scaleBox);

        applyMoodStyling();
        lastTickMs = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (120);
    }

    ~ARAA_VST3_Frontend() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (const auto& f : files)
            if (f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aiff")
                || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".flac")
                || f.endsWithIgnoreCase (".ogg") || f.endsWithIgnoreCase (".mp3"))
                return true;
        return false;
    }

    void fileDragEnter (const juce::StringArray&, int, int) override { isDraggingFile = true; }
    void fileDragExit (const juce::StringArray&) override             { isDraggingFile = false; }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        isDraggingFile = false;
        if (! files.isEmpty() && backend.loadSampleFromFile (juce::File (files[0])))
        {
            playButton.setToggleState (true, juce::dontSendNotification);
            playButton.setButtonText ("play");
            playButton.getProperties().set ("araaIcon", juce::String ("play"));
            if (callbacks.setSamplePlaying) callbacks.setSamplePlaying (true);
            flashPulse = 0.85f;
        }
    }

    // Interactive waveform scrubbing: click or drag cursor anywhere to play & granularize from there
    void mouseDown (const juce::MouseEvent& e) override { scrubbingWave = tryScrubWaveform (e.position); }
    void mouseDrag (const juce::MouseEvent& e) override { if (scrubbingWave || tryScrubWaveform (e.position)) tryScrubWaveform (e.position); }
    void mouseUp (const juce::MouseEvent&) override { scrubbingWave = false; }
    void mouseMove (const juce::MouseEvent& e) override
    {
        lastMousePos = e.position;
        const float wfX = 36.0f;
        const float wfY = 166.0f - advancedAnim * 8.0f;
        const float wfW = 360.0f;
        const auto hitZone = juce::Rectangle<float> (wfX - 6.0f, wfY - 52.0f, wfW + 12.0f, 104.0f);
        hoverWaveNorm = hitZone.contains (e.position)
                      ? juce::jlimit (0.0f, 0.98f, (e.position.x - wfX) / wfW)
                      : -1.0f;
    }

    bool tryScrubWaveform (juce::Point<float> p)
    {
        const float wfX = 36.0f;
        const float wfY = 166.0f - advancedAnim * 8.0f;
        const float wfW = 360.0f;
        const auto hitZone = juce::Rectangle<float> (wfX - 6.0f, wfY - 52.0f, wfW + 12.0f, 104.0f);
        if (hitZone.contains (p) || scrubbingWave)
        {
            const float norm = juce::jlimit (0.0f, 0.98f, (p.x - wfX) / wfW);
            backend.seekToNorm (norm);
            targetPlayhead = norm;
            offsetSlider.setValue (norm, juce::dontSendNotification);
            flashPulse = juce::jmax (flashPulse, 0.25f);
            repaint();
            return true;
        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        const auto pal = getPalette (backend.getDirectionMood());
        const float rms = smoothedRms;
        const float hit = smoothedTransient;
        const float w = static_cast<float> (getWidth());
        const float h = static_cast<float> (getHeight());

        // 1. Dark base + uploaded anime illustration filling main 450px hero area
        g.fillAll (juce::Colour (0xFF0B070E));

        auto heroArea = juce::Rectangle<float> (0.0f, 0.0f, w, juce::jmin (450.0f, h));
        ensureTintedBackground (backend.getDirectionMood());
        const auto& activeBg = tintedBgImage.isValid() ? tintedBgImage : backgroundImage;
        if (activeBg.isValid())
        {
            g.saveState();
            g.reduceClipRegion (heroArea.toNearestInt());

            // Smooth anime camera push-in when opening advanced (matches Figma araa_main -> araa_advanced)
            const float zoom = 1.0f + advancedAnim * 0.34f;
            const float panX = advancedAnim * -120.0f; // shifts moon & eyes closer into frame
            const float panY = advancedAnim * -18.0f;

            const float drawW = heroArea.getWidth() * zoom;
            const float drawH = heroArea.getHeight() * zoom;
            auto zoomedRect = juce::Rectangle<float> (panX, panY, drawW, drawH);

            const float baseAlpha = (backend.isBypassed() ? 0.55f : 0.88f) + rms * 0.12f;
            g.setOpacity (baseAlpha);
            g.drawImage (activeBg, zoomedRect, juce::RectanglePlacement::fillDestination);

            // Real frame-accurate anime eye blink crossfade using araa_bg_blink.jpg (locked to zoom + pan + theme!)
            const auto& activeBlink = tintedBlinkBgImage.isValid() ? tintedBlinkBgImage : blinkBgImage;
            if (activeBlink.isValid() && eyeBlinkAmount > 0.01f)
            {
                g.setOpacity (baseAlpha * juce::jlimit (0.0f, 1.0f, eyeBlinkAmount));
                g.drawImage (activeBlink, zoomedRect, juce::RectanglePlacement::fillDestination);
            }
            g.setOpacity (1.0f);
            g.restoreState();

            // Subtle flash wash on randomize / slot switch (theme itself is baked into tintedBgImage)
            if (flashPulse > 0.01f)
            {
                g.setColour (pal.primary.withAlpha (flashPulse * 0.14f));
                g.fillRect (heroArea);
            }
        }

        // Subtle muted veil when plugin is bypassed
        if (backend.isBypassed())
        {
            g.setColour (juce::Colour (0x6609060C));
            g.fillRect (heroArea);
        }

        // Smooth dark vignette so wordmark, waveform & knobs stay crystal clear
        juce::ColourGradient topVig (juce::Colour (0xCC0A060D), 0.0f, 0.0f,
                                     juce::Colour (0x000A060D), 0.0f, 95.0f, false);
        g.setGradientFill (topVig);
        g.fillRect (heroArea);

        juce::ColourGradient botVig (juce::Colour (0x000A060D), 0.0f, 220.0f,
                                     juce::Colour (0xE80A060D), 0.0f, 450.0f, false);
        g.setGradientFill (botVig);
        g.fillRect (heroArea);

        // 2. Animated falling notched sakura petals (exact wireframe icon + hot-state speed & brightness boost)
        const float petalBoost = anyHot ? 0.35f : 0.0f;
        for (const auto& p : petals)
        {
            const float ps = p.size * 1.15f;
            juce::Path petal;
            petal.startNewSubPath (0.0f, -ps * 0.22f);
            petal.cubicTo (ps * 0.18f, -ps * 0.56f, ps * 0.56f, -ps * 0.10f, 0.0f, ps * 0.48f);
            petal.cubicTo (-ps * 0.56f, -ps * 0.10f, -ps * 0.18f, -ps * 0.56f, 0.0f, -ps * 0.22f);
            petal.closeSubPath();
            petal.applyTransform (juce::AffineTransform::rotation (p.angle).translated (p.x, p.y));
            const auto petalCol = pal.primary.interpolatedWith (pal.accent, 0.35f).withAlpha (juce::jlimit (0.0f, 1.0f, 0.45f + hit * 0.28f + petalBoost * 0.5f));
            g.setColour (petalCol.withAlpha (0.14f + hit * 0.10f));
            g.fillPath (petal);
            g.setColour (petalCol);
            g.strokePath (petal, juce::PathStrokeType (1.05f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // 3. Wide-tracked lowercase "araa" wordmark + glowing live status dot (grows & bolds in hot state)
        const juce::Colour textTint = pal.primary.interpolatedWith (juce::Colours::white, 0.56f);
        g.setColour (textTint.withAlpha (0.94f));
        auto wordmarkFont = makeUiFont (anyHot ? 26.0f : 24.0f, 0.38f, ! anyHot);
        if (anyHot) wordmarkFont.setBold (true);
        g.setFont (wordmarkFont);
        g.drawText ("araa", 30, 23, 118, 32, juce::Justification::centredLeft);

        const int stateIdx = backend.getCurrentMoodIndex();
        const juce::Colour dotCol = backend.isBypassed() ? juce::Colour (0xFF6E5C75)
                                  : (stateIdx == 2) ? juce::Colour (0xFFFF3D5A)
                                  : (stateIdx == 1) ? juce::Colour (0xFFFFC107)
                                                    : pal.primary;
        const juce::String dotLabel = backend.isBypassed() ? "bypassed"
                                    : (stateIdx == 2) ? "clip" : (stateIdx == 1) ? "fusion" : "drift";
        const float dotCx = 132.0f;
        const float dotCy = 39.0f;
        g.setColour (dotCol.withAlpha (0.38f + rms * 0.42f));
        g.fillEllipse (dotCx - 7.0f, dotCy - 7.0f, 14.0f, 14.0f);
        g.setColour (dotCol);
        g.fillEllipse (dotCx - 3.5f, dotCy - 3.5f, 7.0f, 7.0f);
        g.setColour (textTint.withAlpha (0.72f));
        g.setFont (makeUiFont (12.0f, 0.06f, true));
        g.drawText (dotLabel, 142, 27, 72, 24, juce::Justification::centredLeft);

        // 4. Floating glowing rounded-pill waveform (matches Figma mockup!)
        std::array<float, 120> peaks {};
        juce::String fileName;
        backend.getWaveformSnapshot (peaks, fileName);

        const float wfX = 36.0f;
        const float wfY = 166.0f - advancedAnim * 8.0f;
        const float wfW = 360.0f;
        const float wfMaxH = 52.0f + (anyHot ? 10.0f : 0.0f);
        const int drawBars = 56;
        const float barStep = wfW / static_cast<float> (drawBars);

        for (int i = 0; i < drawBars; ++i)
        {
            float amp = 0.0f;
            if (backend.hasLoadedSample())
            {
                const size_t srcIdx = juce::jmin (peaks.size() - 1,
                    static_cast<size_t> (i) * peaks.size() / static_cast<size_t> (drawBars));
                amp = peaks[srcIdx];
            }
            else
            {
                const float t = static_cast<float> (i) / static_cast<float> (drawBars);
                const float env = std::pow (std::sin (t * juce::MathConstants<float>::pi), 0.7f);
                const float wave = 0.30f + 0.55f * std::abs (std::sin (t * 14.0f + animTime * 1.4f))
                                 * (0.55f + 0.45f * std::sin (t * 5.2f + 0.6f));
                amp = env * wave * (0.78f + rms * 0.55f);
            }

            const float bh = juce::jmax (3.0f, amp * wfMaxH * (1.0f + hit * 0.22f));
            const float x = wfX + static_cast<float> (i) * barStep;
            const float t = static_cast<float> (i) / static_cast<float> (drawBars);
            const juce::Colour barCol = pal.primary.interpolatedWith (pal.secondary, t * 0.80f);
            g.setColour (barCol.withAlpha (isDraggingFile ? 1.0f : 0.90f));
            g.fillRoundedRectangle (x, wfY - bh, juce::jmax (2.2f, barStep * 0.56f), bh * 2.0f, 1.5f);
        }

        if (hoverWaveNorm >= 0.0f)
        {
            const float hx = wfX + hoverWaveNorm * wfW;
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.drawLine (hx, wfY - wfMaxH * 0.85f, hx, wfY + wfMaxH * 0.85f, 1.0f);
        }

        if (backend.hasLoadedSample())
        {
            const float phX = wfX + smoothedPlayhead * wfW;
            g.setColour (pal.primary.withAlpha (0.45f));
            g.drawLine (phX, wfY - wfMaxH * 0.92f, phX, wfY + wfMaxH * 0.92f, 4.5f);
            g.setColour (juce::Colours::white.withAlpha (0.95f));
            g.drawLine (phX, wfY - wfMaxH * 0.88f, phX, wfY + wfMaxH * 0.88f, 1.5f);
            g.fillEllipse (phX - 3.0f, wfY - wfMaxH * 0.88f - 3.0f, 6.0f, 6.0f);
        }

        if (isDraggingFile)
        {
            g.setColour (pal.primary.withAlpha (0.25f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (6.0f), 4.0f);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (18.0f, juce::Font::plain));
            g.drawText ("drop audio sample into a r a a", getLocalBounds(), juce::Justification::centred);
        }

        // Subtle separator line above bottom bar
        g.setColour (pal.primary.withAlpha (0.28f));
        g.drawLine (16.0f, 398.0f, w - 16.0f, 398.0f, 1.0f);
        g.drawLine (140.0f, 408.0f, 140.0f, 434.0f, 1.0f);

        // Button-to-progress glowing sweep on randomize button
        if (randomProgress > 0.01f)
        {
            auto rb = randomizeButton.getBounds().toFloat();
            const float progW = rb.getWidth() * juce::jlimit (0.0f, 1.0f, 1.0f - randomProgress);
            g.setColour (pal.primary.withAlpha (0.55f * randomProgress));
            g.fillRoundedRectangle (rb.getX(), rb.getBottom() - 3.0f, progW, 3.0f, 1.5f);
        }

        // Tap-pill glide glow strictly contained inside A / B / C / D slot geometry
        const float glideDrawX = 258.0f + slotGlideX * 30.0f;
        g.setColour (pal.primary.withAlpha (0.28f + flashPulse * 0.30f));
        g.fillRoundedRectangle (glideDrawX + 1.5f, 409.5f, 23.0f, 23.0f, 4.0f);

        // Live BPM / Compressor GR indicator right side of bottom bar
        const juce::String status = juce::String (static_cast<int> (std::round (backend.getHostBpm()))) + " bpm"
                                  + (backend.getCompReduction() > 0.03f ? "  •  comp" : "");
        g.setColour (textTint.withAlpha (0.76f));
        g.setFont (makeUiFont (11.5f, 0.05f, true));
        g.drawText (status, getWidth() - 122, 408, 106, 26, juce::Justification::centredRight);

        // 5. Expanded Advanced Drawer (smooth slide + fade transition with subtle depth)
        if (advancedAnim > 0.01f)
        {
            const float advA = juce::jlimit (0.0f, 1.0f, advancedAnim);
            const float slideY = (1.0f - advA) * 28.0f;

            auto adv = juce::Rectangle<float> (16.0f, 452.0f + slideY, w - 32.0f, 160.0f);
            g.setColour (juce::Colour (0x55000000).withMultipliedAlpha (advA));
            g.fillRoundedRectangle (adv.translated (0.0f, 2.5f), 6.0f);
            g.setColour (juce::Colour (0xF2120B17).withMultipliedAlpha (advA));
            g.fillRoundedRectangle (adv, 6.0f);
            g.setColour (anyHot ? pal.accent.withAlpha (0.85f * advA) : pal.primary.withAlpha (0.38f * advA));
            g.drawRoundedRectangle (adv, 6.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.06f * advA));
            g.drawLine (adv.getX() + 6.0f, adv.getY() + 1.0f, adv.getRight() - 6.0f, adv.getY() + 1.0f, 0.8f);

            g.setColour (textTint.withAlpha (0.90f * advA));
            g.setFont (makeUiFont (13.0f, 0.06f, false));
            const int dy = static_cast<int> (std::round (slideY));
            g.drawText ("granular slicer", 28, 460 + dy, 150, 16, juce::Justification::centredLeft);
            g.drawText ("mix & glue",      308, 460 + dy, 150, 16, juce::Justification::centredLeft);
            g.drawText ("engines & mood",  576, 460 + dy, 150, 16, juce::Justification::centredLeft);

            g.setColour (textTint.withAlpha (0.76f * advA));
            g.setFont (makeUiFont (11.5f, 0.04f, true));
            g.drawText ("offset",  28, 482 + dy, 56, 20, juce::Justification::centredLeft);
            g.drawText ("length",  28, 506 + dy, 56, 20, juce::Justification::centredLeft);
            g.drawText ("spray",   28, 530 + dy, 56, 20, juce::Justification::centredLeft);
            g.drawText ("pan",     28, 554 + dy, 56, 20, juce::Justification::centredLeft);
            g.drawText ("reverse", 28, 578 + dy, 56, 20, juce::Justification::centredLeft);

            g.drawText ("dry",      308, 478 + dy, 26, 18, juce::Justification::centredLeft);
            g.drawText ("wet",      402, 478 + dy, 26, 18, juce::Justification::centredLeft);
            g.drawText ("comp",     308, 498 + dy, 58, 18, juce::Justification::centredLeft);
            g.drawText ("smp gain", 308, 518 + dy, 58, 18, juce::Justification::centredLeft);
            g.drawText ("model",    308, 538 + dy, 58, 18, juce::Justification::centredLeft);

            g.setColour (textTint.withAlpha (0.58f * advA));
            g.setFont (makeUiFont (10.0f, 0.05f, true));
            g.drawText ("key",   308, 556 + dy, 60, 11, juce::Justification::centredLeft);
            g.drawText ("scale", 376, 556 + dy, 92, 11, juce::Justification::centredLeft);
            g.drawText ("mood",  474, 556 + dy, 86, 11, juce::Justification::centredLeft);
        }

        // 6. Signature neon outer border reacting to audio RMS (+ hot-state accent)
        g.setColour ((anyHot ? pal.accent : pal.primary).withAlpha (0.72f + rms * 0.28f));
        g.drawRect (getLocalBounds().toFloat().reduced (0.75f), 1.5f);
    }

    void resized() override
    {
        closeButton.setBounds (getWidth() - 40, 18, 26, 26);

        // 6 signature knobs row (gently glides up while advanced drawer opens)
        const int rowY = 248 - static_cast<int> (std::round (advancedAnim * 8.0f));
        const int marginX = 34;
        const int knobW = (getWidth() - marginX * 2) / 6;
        for (int i = 0; i < 6; ++i)
            knobs[static_cast<size_t> (i)]->setBounds (marginX + i * knobW, rowY, knobW, 134);

        // Minimal bottom bar (sized cleanly for vector icon + text)
        const int by = 408;
        advancedButton.setBounds  (22,  by, 108, 26);
        randomizeButton.setBounds (152, by, 98,  26);

        int sx = 258;
        for (int i = 0; i < 4; ++i)
        {
            slotButtons[static_cast<size_t> (i)].setBounds (sx, by, 26, 26);
            sx += 30;
        }

        playButton.setBounds   (386, by, 60, 26);
        bypassButton.setBounds (448, by, 68, 26);
        freezeButton.setBounds (518, by, 66, 26);
        browseButton.setBounds (586, by, 76, 26);

        // Advanced drawer layout (slides smoothly in/out — ALL controls strictly INSIDE border y=452..612)
        const int dy = static_cast<int> (std::round ((1.0f - advancedAnim) * 28.0f));
        offsetSlider.setBounds     (88, 482 + dy, 190, 20);
        lengthSlider.setBounds     (88, 506 + dy, 190, 20);
        spraySlider.setBounds      (88, 530 + dy, 190, 20);
        panSlider.setBounds        (88, 554 + dy, 190, 20);
        revSlider.setBounds        (88, 578 + dy, 190, 20);

        dryWetSlider.setBounds     (334, 478 + dy, 64,  18);
        wetLevelSlider.setBounds   (428, 478 + dy, 56,  18);
        compSlider.setBounds       (370, 498 + dy, 114, 18);
        sampleGainSlider.setBounds (370, 518 + dy, 114, 18);
        compModelBox.setBounds     (370, 538 + dy, 114, 18);
        if (chromaKnob)
            chromaKnob->setBounds  (490, 474 + dy, 70,  76);

        keyBox.setBounds           (308, 567 + dy, 60,  19);
        scaleBox.setBounds         (376, 567 + dy, 92,  19);
        moodBox.setBounds          (474, 567 + dy, 86,  19);
        warpModeBox.setBounds      (308, 589 + dy, 118, 19);
        warpAmountSlider.setBounds (434, 589 + dy, 126, 19);

        // Hide extra raw Redux sliders (driven smoothly by mini reduxKnob + careful randomizer)
        reduxRateSlider.setBounds   (0, 0, 0, 0);
        reduxBitsSlider.setBounds   (0, 0, 0, 0);
        reduxShapeSlider.setBounds  (0, 0, 0, 0);
        reduxJitterSlider.setBounds (0, 0, 0, 0);

        // Clean 2x3 pill grid + mini redux GlowKnob strictly inside drawer border (y=452..612)
        famGrainBtn.setBounds   (576, 478 + dy, 102, 22);
        famShimmerBtn.setBounds (686, 478 + dy, 102, 22);
        famSpaceBtn.setBounds   (576, 504 + dy, 102, 22);
        famMotionBtn.setBounds  (686, 504 + dy, 102, 22);
        famWarpBtn.setBounds    (576, 530 + dy, 102, 22);
        famHarmonyBtn.setBounds (686, 530 + dy, 102, 22);
        if (reduxKnob)
            reduxKnob->setBounds (648, 553 + dy, 68, 58);
    }

private:
    struct Petal { float x, y, vx, vy, size, angle, spin; };

    void loadBackgroundArtwork()
    {
        const std::array<juce::File, 6> candidates {
            juce::File ("C:\\Users\\dvw13\\.gemini\\antigravity\\brain\\20763fb6-513f-4f72-86ed-3bb4bb70ddb3\\araa_bg.png"),
            juce::File ("D:\\aara\\araa\\Source\\araa_bg.png"),
            juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("araa_bg.png"),
            juce::File ("C:\\Users\\dvw13\\.gemini\\antigravity\\brain\\20763fb6-513f-4f72-86ed-3bb4bb70ddb3\\araa_bg.jpg"),
            juce::File ("D:\\aara\\araa\\Source\\araa_bg.jpg"),
            juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("araa_bg.jpg")
        };

        for (const auto& f : candidates)
        {
            if (f.existsAsFile())
            {
                auto img = juce::ImageFileFormat::loadFrom (f);
                if (img.isValid())
                {
                    backgroundImage = img;
                    break;
                }
            }
        }

        // Load matching closed-eye blink frame for seamless 120 FPS crossfade
        const std::array<juce::File, 6> blinkCandidates {
            juce::File ("C:\\Users\\dvw13\\.gemini\\antigravity\\brain\\20763fb6-513f-4f72-86ed-3bb4bb70ddb3\\araa_bg_blink.jpg"),
            juce::File ("C:\\Users\\dvw13\\.gemini\\antigravity\\brain\\20763fb6-513f-4f72-86ed-3bb4bb70ddb3\\araa_bg_blink.png"),
            juce::File ("D:\\aara\\araa\\Source\\araa_bg_blink.jpg"),
            juce::File ("D:\\aara\\araa\\Source\\araa_bg_blink.png"),
            juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("araa_bg_blink.jpg"),
            juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("araa_bg_blink.png")
        };

        for (const auto& f : blinkCandidates)
        {
            if (f.existsAsFile())
            {
                auto img = juce::ImageFileFormat::loadFrom (f);
                if (img.isValid())
                {
                    blinkBgImage = img;
                    break;
                }
            }
        }
    }

    void initPetals()
    {
        for (size_t i = 0; i < petals.size(); ++i)
        {
            petals[i].x = static_cast<float> ((i * 89) % 820);
            petals[i].y = static_cast<float> ((i * 53) % 450);
            petals[i].vx = -0.35f - 0.10f * static_cast<float> (i % 4);
            petals[i].vy = 0.25f + 0.12f * static_cast<float> (i % 5);
            petals[i].size = 5.0f + static_cast<float> (i % 3) * 3.0f;
            petals[i].angle = static_cast<float> (i) * 0.6f;
            petals[i].spin = 0.015f + 0.008f * static_cast<float> (i % 3);
        }
    }

    // Recolors cached background artwork via luminance gradient remap so EVERY theme blends natively
    static juce::Image tintImageForMood (const juce::Image& src, int moodIdx)
    {
        if (! src.isValid() || moodIdx == 4)
            return src;

        const auto pal = getPalette (moodIdx);
        const auto darkCol = pal.secondary.darker (0.82f);
        const auto midCol  = pal.primary;
        const auto hiCol   = pal.accent;

        juce::Image copy = src.createCopy();
        const int iw = copy.getWidth();
        const int ih = copy.getHeight();
        juce::Image::BitmapData data (copy, juce::Image::BitmapData::readWrite);

        for (int y = 0; y < ih; ++y)
        {
            for (int x = 0; x < iw; ++x)
            {
                const auto px = data.getPixelColour (x, y);
                const float lum = (0.299f * px.getFloatRed() + 0.587f * px.getFloatGreen() + 0.114f * px.getFloatBlue());
                const juce::Colour mapped = (lum < 0.55f)
                    ? darkCol.interpolatedWith (midCol, lum / 0.55f)
                    : midCol.interpolatedWith (hiCol, (lum - 0.55f) / 0.45f);
                data.setPixelColour (x, y, px.interpolatedWith (mapped, 0.84f).withAlpha (px.getAlpha()));
            }
        }
        return copy;
    }

    void ensureTintedBackground (int moodIdx)
    {
        if (! backgroundImage.isValid() || cachedBgMood == moodIdx)
            return;
        cachedBgMood = moodIdx;
        tintedBgImage = tintImageForMood (backgroundImage, moodIdx);
        if (blinkBgImage.isValid())
            tintedBlinkBgImage = tintImageForMood (blinkBgImage, moodIdx);
    }

    void applyMoodStyling()
    {
        const auto pal = getPalette (backend.getDirectionMood());
        const auto textTint = pal.primary.interpolatedWith (juce::Colours::white, 0.56f);
        araaLAF.accent = pal.primary;
        araaLAF.textTint = textTint;
        setLookAndFeel (&araaLAF);
        cachedBgMood = -1; // regenerate theme-blended background artwork

        for (auto& k : knobs)
            k->setColors (pal.primary, pal.secondary, pal.accent);
        if (reduxKnob)
            reduxKnob->setColors (pal.primary, pal.secondary, pal.accent);
        if (chromaKnob)
            chromaKnob->setColors (pal.primary, pal.secondary, pal.accent);

        auto markStyle = [] (juce::TextButton& b, const char* s)
        {
            b.getProperties().set ("araaStyle", juce::String (s));
        };

        markStyle (advancedButton,  "ghost");
        markStyle (randomizeButton, "ghost");
        markStyle (playButton,      "ghost");
        markStyle (bypassButton,    "ghost");
        markStyle (freezeButton,    "ghost");
        markStyle (browseButton,    "ghost");
        markStyle (closeButton,     "close");
        for (auto& sb : slotButtons) markStyle (sb, "slot");
        markStyle (famGrainBtn,   "pill");
        markStyle (famShimmerBtn, "pill");
        markStyle (famSpaceBtn,   "pill");
        markStyle (famMotionBtn,  "pill");
        markStyle (famWarpBtn,    "pill");
        markStyle (famHarmonyBtn, "pill");

        auto styleGhost = [&] (juce::TextButton& b, juce::Colour accentCol)
        {
            b.setColour (juce::TextButton::textColourOffId, textTint.withAlpha (0.86f));
            b.setColour (juce::TextButton::textColourOnId, accentCol);
        };

        styleGhost (advancedButton,  pal.primary);
        styleGhost (randomizeButton, pal.primary);
        styleGhost (playButton,      juce::Colour (0xFF4ADE80));
        styleGhost (bypassButton,    juce::Colour (0xFFFF6B6B));
        styleGhost (freezeButton,    juce::Colour (0xFF38E4FF));
        styleGhost (browseButton,    pal.accent);

        auto styleS = [&] (juce::Slider& s)
        {
            s.setColour (juce::Slider::thumbColourId, pal.primary);
            s.setColour (juce::Slider::trackColourId, pal.primary.withAlpha (0.50f));
            s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xFF281D30));
        };
        styleS (offsetSlider); styleS (lengthSlider); styleS (spraySlider);
        styleS (panSlider);    styleS (revSlider);    styleS (dryWetSlider); styleS (wetLevelSlider);
        styleS (compSlider);   styleS (sampleGainSlider);  styleS (warpAmountSlider);
        styleS (reduxRateSlider); styleS (reduxBitsSlider); styleS (reduxShapeSlider); styleS (reduxJitterSlider);

        auto styleC = [&] (juce::ComboBox& c)
        {
            c.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xFF1A1021));
            c.setColour (juce::ComboBox::outlineColourId, pal.primary.withAlpha (0.40f));
        };
        styleC (moodBox); styleC (keyBox); styleC (scaleBox); styleC (warpModeBox); styleC (compModelBox);
    }

    void openFileChooser()
    {
        chooser = std::make_unique<juce::FileChooser> (
            "Select an audio sample (WAV, AIFF, FLAC, MP3, OGG)",
            juce::File {}, "*.wav;*.aiff;*.aif;*.flac;*.ogg;*.mp3");

        const auto chooserFlags = juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectFiles;

        chooser->launchAsync (chooserFlags, [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file.existsAsFile() && backend.loadSampleFromFile (file))
            {
                playButton.setToggleState (true, juce::dontSendNotification);
                playButton.setButtonText ("play");
                playButton.getProperties().set ("araaIcon", juce::String ("play"));
                if (callbacks.setSamplePlaying) callbacks.setSamplePlaying (true);
                flashPulse = 0.85f;
            }
        });
    }

    void timerCallback() override
    {
        backend.tickWarpRender(); // off-audio-thread warp rebuild after host automation
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        const float dt = juce::jlimit (0.001f, 0.05f, static_cast<float> ((nowMs - lastTickMs) * 0.001));
        lastTickMs = nowMs;
        const float f30 = dt * 30.0f; // normalize 30Hz constants to true wall-clock time

        animTime += dt;
        const float targetRms = juce::jlimit (0.0f, 1.0f, backend.getLastRms() * 2.4f);
        const float rmsAlpha = 1.0f - std::pow (0.78f, f30);
        const float hitAlpha = 1.0f - std::pow (0.80f, f30);
        smoothedRms += (targetRms - smoothedRms) * rmsAlpha;
        smoothedTransient += (backend.getTransientPulse() - smoothedTransient) * hitAlpha;
        flashPulse *= std::pow (0.88f, f30);

        const float petalBoost = anyHot ? 0.35f : 0.0f;
        for (auto& p : petals)
        {
            p.x += p.vx * (1.0f + smoothedTransient * 2.5f + petalBoost) * f30;
            p.y += p.vy * (1.0f + smoothedRms * 1.6f + petalBoost) * f30;
            p.angle += p.spin * f30;
            if (p.x < -16.0f) p.x = static_cast<float> (getWidth()) + 16.0f;
            if (p.y > 460.0f) { p.y = -12.0f; p.x = std::fmod (p.x + 197.0f, static_cast<float> (getWidth())); }
        }

        for (auto& k : knobs)
            k->tickAnimation (smoothedRms, dt);
        if (reduxKnob)
        {
            reduxKnob->tickAnimation (smoothedRms, dt);
            reduxKnob->setValueFromHost (juce::jlimit (0.0f, 1.0f, (1.0f - backend.getReduxSampleRate()) / 0.78f));
        }
        if (chromaKnob)
        {
            chromaKnob->tickAnimation (smoothedRms, dt);
            chromaKnob->setValueFromHost (backend.getChromaAmount());
        }

        knobs[0]->setValueFromHost (backend.getDream());
        knobs[1]->setValueFromHost (backend.getGrain());
        knobs[2]->setValueFromHost (backend.getBloom());
        knobs[3]->setValueFromHost (backend.getMotion());
        knobs[4]->setValueFromHost (backend.getDeep());
        knobs[5]->setValueFromHost (backend.getTimeSec());
        refreshHotState();

        // Silky 120 FPS playhead cursor smoothing (instant-responsive while scrubbing)
        if (! scrubbingWave)
            targetPlayhead = backend.getPlayheadNorm();
        const float phSpeed = scrubbingWave ? 48.0f : 26.0f;
        smoothedPlayhead += (targetPlayhead - smoothedPlayhead) * (1.0f - std::exp (-dt * phSpeed));

        // Smooth button-to-progress sweep + toggle squash + tap-pill glide animations (delta-time)
        randomProgress *= std::pow (0.84f, f30);
        if (randomProgress < 0.005f) randomProgress = 0.0f;
        const float sqDecay = std::pow (0.76f, f30);
        playSquash   *= sqDecay;
        bypassSquash *= sqDecay;
        freezeSquash *= sqDecay;
        randomSquash *= sqDecay;
        for (auto& s : slotSquash) s *= sqDecay;
        for (auto& s : pillSquash) s *= sqDecay;

        const float slotTarget = static_cast<float> (backend.getActiveVariation());
        slotGlideX += (slotTarget - slotGlideX) * (1.0f - std::exp (-dt * 18.0f));

        auto applySquash = [] (juce::TextButton& btn, float s)
        {
            if (s > 0.008f)
            {
                auto c = btn.getBounds().toFloat().getCentre();
                btn.setTransform (juce::AffineTransform::translation (-c.x, -c.y)
                                      .scaled (1.0f + s * 0.07f, 1.0f - s * 0.11f)
                                      .translated (c.x, c.y));
            }
            else if (! btn.getTransform().isIdentity())
            {
                btn.setTransform (juce::AffineTransform {});
            }
        };
        applySquash (playButton, playSquash);
        applySquash (bypassButton, bypassSquash);
        applySquash (freezeButton, freezeSquash);
        applySquash (randomizeButton, randomSquash);
        for (int i = 0; i < 4; ++i)
            applySquash (slotButtons[static_cast<size_t> (i)], slotSquash[static_cast<size_t> (i)]);
        applySquash (famGrainBtn,   pillSquash[0]);
        applySquash (famShimmerBtn, pillSquash[1]);
        applySquash (famSpaceBtn,   pillSquash[2]);
        applySquash (famMotionBtn,  pillSquash[3]);

        // Smooth delta-time lerped magnetic hover pull on browse & advanced buttons
        auto applyMagnet = [this, dt] (juce::TextButton& btn, float& ox, float& oy)
        {
            auto centre = btn.getBounds().toFloat().getCentre();
            const float dist = centre.getDistanceFrom (lastMousePos);
            float tx = 0.0f, ty = 0.0f;
            if (dist < 48.0f && dist > 1.0f)
            {
                const float pull = (1.0f - dist / 48.0f) * 2.4f;
                tx = ((lastMousePos.x - centre.x) / dist) * pull;
                ty = ((lastMousePos.y - centre.y) / dist) * pull;
            }
            const float k = 1.0f - std::exp (-dt * 20.0f);
            ox += (tx - ox) * k;
            oy += (ty - oy) * k;
            if (std::abs (ox) > 0.05f || std::abs (oy) > 0.05f)
                btn.setTransform (juce::AffineTransform::translation (ox, oy));
            else if (! btn.getTransform().isIdentity())
                btn.setTransform (juce::AffineTransform {});
        };
        applyMagnet (browseButton,   browseOffX, browseOffY);
        applyMagnet (advancedButton, advOffX,    advOffY);

        // Real 2-frame anime eye blink (~every 4-6 s idle, and on advanced toggle)
        if (eyeBlinkTimer > 0.0f)
        {
            eyeBlinkTimer += dt;
            const float dur = 0.24f;
            if (eyeBlinkTimer >= dur)
            {
                eyeBlinkTimer = 0.0f;
                eyeBlinkAmount = 0.0f;
            }
            else
            {
                const float u = eyeBlinkTimer / dur;
                // Natural quick close -> brief hold -> smooth reopen
                if (u < 0.30f)
                    eyeBlinkAmount = u / 0.30f;
                else if (u < 0.52f)
                    eyeBlinkAmount = 1.0f;
                else
                    eyeBlinkAmount = 1.0f - (u - 0.52f) / 0.48f;
            }
        }
        else
        {
            idleBlinkCountdown -= dt;
            if (idleBlinkCountdown <= 0.0f)
            {
                eyeBlinkTimer = 0.001f;
                idleBlinkCountdown = 4.0f + std::fmod (animTime * 1.37f, 2.4f);
            }
        }

        // Silky 120 FPS cubic smoothstep zoom/slide transition (0.38 s duration)
        const float advTarget = showAdvanced ? 1.0f : 0.0f;
        if (std::abs (advTarget - advancedProgress) > 0.001f)
        {
            const float step = dt / 0.38f;
            if (advTarget > advancedProgress)
                advancedProgress = juce::jmin (1.0f, advancedProgress + step);
            else
                advancedProgress = juce::jmax (0.0f, advancedProgress - step);

            // Cubic smoothstep ease-in-out
            advancedAnim = advancedProgress * advancedProgress * (3.0f - 2.0f * advancedProgress);

            const bool vis = advancedAnim > 0.02f;
            for (auto* c : advancedComponents)
            {
                c->setVisible (vis);
                c->setAlpha (juce::jlimit (0.0f, 1.0f, advancedAnim));
            }
            resized();
        }

        repaint();
    }

    ARAA_VST3_Backend& backend;
    ParamCallbacks callbacks;
    AraaLookAndFeel araaLAF;
    juce::Image backgroundImage;
    juce::Image tintedBgImage;
    juce::Image blinkBgImage;
    juce::Image tintedBlinkBgImage;
    int cachedBgMood { -1 };

    std::array<std::unique_ptr<GlowKnob>, 6> knobs;
    std::array<juce::TextButton, 4> slotButtons;
    std::array<Petal, 14> petals {};

    juce::TextButton advancedButton, randomizeButton, playButton, bypassButton, freezeButton, browseButton, closeButton;
    juce::Slider offsetSlider, lengthSlider, spraySlider, panSlider, revSlider;
    juce::Slider dryWetSlider, wetLevelSlider, compSlider, sampleGainSlider;
    juce::TextButton famGrainBtn, famShimmerBtn, famSpaceBtn, famMotionBtn, famWarpBtn, famHarmonyBtn;
    juce::ComboBox moodBox, keyBox, scaleBox, warpModeBox, compModelBox;
    juce::Slider warpAmountSlider;
    juce::Slider reduxRateSlider, reduxBitsSlider, reduxShapeSlider, reduxJitterSlider;
    std::unique_ptr<GlowKnob> reduxKnob;
    std::unique_ptr<GlowKnob> chromaKnob;
    std::vector<juce::Component*> advancedComponents;

    std::unique_ptr<juce::FileChooser> chooser;
    bool isDraggingFile { false };
    void syncUiToRecipe (const ARAA_VST3_Backend::VariationRecipe& r)
    {
        if (callbacks.setMacro)
        {
            callbacks.setMacro (0, r.dream);
            callbacks.setMacro (1, r.grain);
            callbacks.setMacro (2, r.bloom);
            callbacks.setMacro (3, r.motion);
            callbacks.setMacro (4, r.deep);
        }
        offsetSlider.setValue (r.grainOffset, juce::dontSendNotification);
        lengthSlider.setValue (r.grainLengthMs, juce::dontSendNotification);
        spraySlider.setValue (r.grainSpray, juce::dontSendNotification);
        panSlider.setValue (r.grainPanSpread, juce::dontSendNotification);
        revSlider.setValue (r.reverseChance, juce::dontSendNotification);
        warpModeBox.setSelectedId (r.warpMode + 1, juce::dontSendNotification);
        compModelBox.setSelectedId (r.compModel + 1, juce::dontSendNotification);
        warpAmountSlider.setValue (r.warpAmount, juce::dontSendNotification);
        reduxRateSlider.setValue (r.reduxSampleRate, juce::dontSendNotification);
        reduxBitsSlider.setValue (static_cast<double> (r.reduxBitDepth), juce::dontSendNotification);
        reduxShapeSlider.setValue (r.reduxShape, juce::dontSendNotification);
        reduxJitterSlider.setValue (r.reduxJitter, juce::dontSendNotification);
        if (reduxKnob)
            reduxKnob->setValueFromHost (juce::jlimit (0.0f, 1.0f, (1.0f - r.reduxSampleRate) / 0.78f));
        if (callbacks.syncWarpParams)
            callbacks.syncWarpParams (r.warpMode, r.warpAmount, r.warpRatio);
    }

    void triggerRandomizeWithSync()
    {
        const auto r = backend.randomizeNoticeable (backend.getActiveVariation());
        syncUiToRecipe (r);
        for (int i = 0; i < 6; ++i)
            knobs[static_cast<size_t> (i)]->triggerFlare (0.82f);
        randomProgress = 1.0f;
        randomSquash = 1.0f;
        flashPulse = 1.0f;
        refreshHotState();
    }

    bool showAdvanced { false };
    bool anyHot { false };

    void refreshHotState()
    {
        anyHot = false;
        for (int i = 0; i < 6; ++i)
        {
            const bool h = knobs[static_cast<size_t> (i)]->isHot();
            if (h) anyHot = true;
            knobs[static_cast<size_t> (i)]->setHot (h);
        }
        const juce::Slider* advSliders[] = { &offsetSlider, &lengthSlider, &spraySlider, &panSlider,
                                             &revSlider, &dryWetSlider, &wetLevelSlider, &compSlider, &sampleGainSlider,
                                             &warpAmountSlider, &reduxRateSlider, &reduxBitsSlider, &reduxShapeSlider, &reduxJitterSlider };
        for (const juce::Slider* s : advSliders)
        {
            const double span = juce::jmax (1e-9, s->getMaximum() - s->getMinimum());
            const double n = (s->getValue() - s->getMinimum()) / span;
            if (n > 0.9) { anyHot = true; break; }
        }
    }
    float advancedProgress { 0.0f };
    float advancedAnim { 0.0f };
    float eyeBlinkTimer { 0.0f };
    float eyeBlinkAmount { 0.0f };
    float idleBlinkCountdown { 3.2f };
    double lastTickMs { 0.0 };
    float animTime { 0.0f };
    float smoothedRms { 0.0f };
    float smoothedTransient { 0.0f };
    float flashPulse { 0.0f };
    float randomProgress { 0.0f };
    float slotGlideX { 0.0f };
    float playSquash { 0.0f };
    float bypassSquash { 0.0f };
    float freezeSquash { 0.0f };
    float randomSquash { 0.0f };
    std::array<float, 4> slotSquash {};
    std::array<float, 4> pillSquash {};
    float browseOffX { 0.0f }, browseOffY { 0.0f };
    float advOffX { 0.0f }, advOffY { 0.0f };
    float smoothedPlayhead { 0.0f };
    float targetPlayhead { 0.0f };
    float hoverWaveNorm { -1.0f };
    bool scrubbingWave { false };
    juce::Point<float> lastMousePos { -1000.0f, -1000.0f };
};
