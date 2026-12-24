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
            addAndMakeVisible (slider);
        }

        ~GlowKnob() override { slider.setLookAndFeel (nullptr); }

        void setColors (juce::Colour p, juce::Colour s, juce::Colour a) { primary = p; secondary = s; accent = a; }
        void triggerFlare (float a) { flare = juce::jlimit (0.0f, 1.0f, flare + a); }
        void tickAnimation (float rms) { flare *= 0.85f; pulse = pulse * 0.86f + rms * 0.14f; }

        void setValueFromHost (float v)
        {
            if (dragging) return;
            if (std::abs (v - static_cast<float> (slider.getValue())) > 0.004f)
            {
                slider.setValue (v, juce::dontSendNotification);
                lastVal = v;
            }
        }

        bool isHot() const
        {
            double span = juce::jmax (1e-9, slider.getMaximum() - slider.getMinimum());
            double norm = (slider.getValue() - slider.getMinimum()) / span;
            return norm > 0.9;
        }

        void setHot (bool hot) { hot_ = hot; }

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
            const float norm = static_cast<float> ((slider.getValue() - slider.getMinimum())
                                                   / juce::jmax (0.001, slider.getMaximum() - slider.getMinimum()));
            const float valA = startA + norm * (endA - startA);

            // Soft reactive outer halo
            const float glow = juce::jlimit (0.08f, 0.90f, 0.14f + flare * 0.65f + pulse * 0.25f + (dragging ? 0.16f : 0.0f));
            const float auraR = r + 7.0f + flare * 11.0f + (hot_ ? r * 0.15f : 0.0f);
            const juce::Colour auraStart = hot_ ? accent : primary;
            juce::ColourGradient aura (auraStart.withAlpha (glow * 0.45f), cx, cy,
                                       auraStart.withAlpha (0.0f), cx + auraR, cy + auraR, true);
            g.setGradientFill (aura);
            g.fillEllipse (cx - auraR, cy - auraR, auraR * 2.0f, auraR * 2.0f);

            // Minimal N / S / E / W tick marks matching reference image
            g.setColour ((hot_ ? accent : primary).withAlpha (0.55f + flare * 0.45f));
            const float tIn = r + 4.0f;
            const float tOut = r + 9.0f;
            g.drawLine (cx, cy - tIn, cx, cy - tOut, 1.1f);
            g.drawLine (cx, cy + tIn, cx, cy + tOut, 1.1f);
            g.drawLine (cx - tIn, cy, cx - tOut, cy, 1.1f);
            g.drawLine (cx + tIn, cy, cx + tOut, cy, 1.1f);

            // Dark matte flat 2D knob interior
            g.setColour (juce::Colour (0xE80E0A12));
            g.fillEllipse (circle);
            g.setColour (hot_ ? accent : juce::Colour (0x552E2036));
            g.drawEllipse (circle, 1.0f);

            // Thin glowing gradient progress arc
            if (norm > 0.003f)
            {
                juce::Path arc;
                arc.addCentredArc (cx, cy, r + 0.5f, r + 0.5f, 0.0f, startA, valA, true);
                const float strokeW = 2.8f + flare * 2.0f + (hot_ ? 1.0f : 0.0f);
                juce::ColourGradient arcGrad (hot_ ? accent : primary, cx - r, cy + r,
                                               hot_ ? accent : secondary, cx + r, cy - r, false);
                g.setGradientFill (arcGrad);
                g.strokePath (arc, juce::PathStrokeType (strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            // Razor-clean pointer line from center to outer rim
            g.setColour (juce::Colours::white.interpolatedWith (hot_ ? accent : primary, 0.35f).withAlpha (0.95f));
            g.drawLine (cx, cy,
                        cx + std::sin (valA) * (r + 1.0f),
                        cy - std::cos (valA) * (r + 1.0f), 1.6f);

            // Wide-tracked lowercase label underneath
            juce::String spaced;
            for (int i = 0; i < title.length(); ++i)
            {
                spaced += title[i];
                if (i < title.length() - 1) spaced += ' ';
            }
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.setFont (juce::FontOptions (11.5f, juce::Font::plain));
            g.drawText (spaced, 0, static_cast<int> (b.getHeight() - labelH),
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
        std::function<void (float)> setComp;
        std::function<void (bool)> setFreeze;
        std::function<void (bool)> setSolo;
        std::function<void (bool)> setSamplePlaying;
        std::function<void (float)> setSampleGain;
        std::function<void (int)> setMood;
        std::function<void (int)> setRootKey;
        std::function<void (int)> setScale;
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

        // Minimal bottom bar
        advancedButton.setButtonText ("v  advanced");
        advancedButton.setClickingTogglesState (true);
        advancedButton.onClick = [this]
        {
            showAdvanced = advancedButton.getToggleState();
            advancedButton.setButtonText (showAdvanced ? "^  advanced" : "v  advanced");
            for (auto* c : advancedComponents)
                c->setVisible (showAdvanced);
            if (callbacks.toggleAdvancedHeight)
                callbacks.toggleAdvancedHeight (showAdvanced);
            resized();
        };
        addAndMakeVisible (advancedButton);

        randomizeButton.setButtonText ("randomize");
        randomizeButton.onClick = [this]
        {
            const auto r = backend.randomizeNoticeable (backend.getActiveVariation());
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

            for (int i = 0; i < 6; ++i)
                knobs[static_cast<size_t> (i)]->triggerFlare (0.80f);
            flashPulse = 1.0f;
            refreshHotState();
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
        playButton.onClick = [this]
        {
            const bool p = playButton.getToggleState();
            playButton.setButtonText (p ? "play" : "pause");
            if (callbacks.setSamplePlaying) callbacks.setSamplePlaying (p);
            else backend.setSamplePlaying (p);
        };
        addAndMakeVisible (playButton);

        soloButton.setButtonText ("solo");
        soloButton.setClickingTogglesState (true);
        soloButton.setToggleState (backend.getSampleSolo(), juce::dontSendNotification);
        soloButton.onClick = [this]
        {
            const bool s = soloButton.getToggleState();
            if (callbacks.setSolo) callbacks.setSolo (s);
            else backend.setSampleSolo (s);
        };
        addAndMakeVisible (soloButton);

        freezeButton.setButtonText ("freeze");
        freezeButton.setClickingTogglesState (true);
        freezeButton.setToggleState (backend.getFreeze(), juce::dontSendNotification);
        freezeButton.onClick = [this]
        {
            const bool f = freezeButton.getToggleState();
            if (callbacks.setFreeze) callbacks.setFreeze (f);
            else backend.setFreeze (f);
        };
        addAndMakeVisible (freezeButton);

        browseButton.setButtonText ("browse");
        browseButton.onClick = [this] { openFileChooser(); };
        addAndMakeVisible (browseButton);

        // Advanced drawer controls (granular slicer + dry/wet + comp + sample gain + fx + scale)
        auto addAdvSlider = [this] (juce::Slider& s, double minV, double maxV, double val, std::function<void (float)> fn)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRange (minV, maxV, (maxV - minV) > 5.0 ? 1.0 : 0.01);
            s.setValue (val, juce::dontSendNotification);
            s.onValueChange = [this, fn, &s] { fn (static_cast<float> (s.getValue())); refreshHotState(); };
            addChildComponent (s);
            advancedComponents.push_back (&s);
        };

        addAdvSlider (offsetSlider, 0.0, 0.95, backend.getGrainOffset(),    [this] (float v) { backend.setGrainOffset (v); });
        addAdvSlider (lengthSlider, 35.0, 900.0, backend.getGrainLengthMs(),[this] (float v) { backend.setGrainLengthMs (v); });
        addAdvSlider (spraySlider,  0.0, 1.0,  backend.getGrainSpray(),     [this] (float v) { backend.setGrainSpray (v); });
        addAdvSlider (panSlider,    0.0, 1.0,  backend.getGrainPanSpread(), [this] (float v) { backend.setGrainPanSpread (v); });
        addAdvSlider (revSlider,    0.0, 0.95, backend.getReverseChance(),  [this] (float v) { backend.setReverseChance (v); });

        addAdvSlider (dryWetSlider, 0.0, 1.0, backend.getDryWet(), [this] (float v)
        {
            if (callbacks.setDryWet) callbacks.setDryWet (v);
            else backend.setDryWet (v);
        });
        addAdvSlider (compSlider, 0.0, 1.0, backend.getCompAmount(), [this] (float v)
        {
            if (callbacks.setComp) callbacks.setComp (v);
            else backend.setCompAmount (v);
        });
        addAdvSlider (sampleGainSlider, 0.0, 2.5, backend.getSampleGain(), [this] (float v)
        {
            if (callbacks.setSampleGain) callbacks.setSampleGain (v);
            else backend.setSampleGain (v);
        });

        auto addAdvToggle = [this] (juce::TextButton& b, const char* txt, bool initial, std::function<void (bool)> fn)
        {
            b.setButtonText (txt);
            b.setClickingTogglesState (true);
            b.setToggleState (initial, juce::dontSendNotification);
            b.onClick = [fn, &b] { fn (b.getToggleState()); };
            addChildComponent (b);
            advancedComponents.push_back (&b);
        };

        addAdvToggle (famGrainBtn,   "granular", backend.isGranularEnabled(), [this] (bool v) { backend.setGranularEnabled (v); });
        addAdvToggle (famShimmerBtn, "shimmer",  backend.isShimmerEnabled(),  [this] (bool v) { backend.setShimmerEnabled (v); });
        addAdvToggle (famSpaceBtn,   "space",    backend.isSpaceEnabled(),    [this] (bool v) { backend.setSpaceEnabled (v); });
        addAdvToggle (famMotionBtn,  "motion",   backend.isMotionEnabled(),   [this] (bool v) { backend.setMotionEnabled (v); });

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

        scaleBox.addItemList (juce::StringArray { "free", "major", "minor", "dorian", "pent" }, 1);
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
        startTimerHz (30);
    }

    ~ARAA_VST3_Frontend() override { stopTimer(); }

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
            if (callbacks.setSamplePlaying) callbacks.setSamplePlaying (true);
            flashPulse = 0.85f;
        }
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
        if (backgroundImage.isValid())
        {
            g.setOpacity (0.86f + rms * 0.14f);
            g.drawImage (backgroundImage, heroArea, juce::RectanglePlacement::fillDestination);
            g.setOpacity (1.0f);

            // Dynamic mood tint overlay so environment changes visibly with mood & live audio
            const float tintAlpha = juce::jlimit (0.08f, 0.34f, 0.10f + (backend.getDirectionMood() == 4 ? 0.0f : 0.16f) + flashPulse * 0.18f);
            g.setColour (pal.primary.withAlpha (tintAlpha));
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

        // 2. Animated falling sakura petals reactive to audio energy
        const float petalBoost = anyHot ? 0.35f : 0.0f;
        for (const auto& p : petals)
        {
            juce::Path petal;
            petal.addEllipse (-p.size * 0.6f, -p.size * 0.35f, p.size * 1.2f, p.size * 0.7f);
            petal.applyTransform (juce::AffineTransform::rotation (p.angle).translated (p.x, p.y));
            g.setColour (pal.primary.interpolatedWith (pal.accent, 0.35f).withAlpha (0.42f + hit * 0.25f + petalBoost * 0.5f));
            g.fillPath (petal);
        }

        // 3. Wide-tracked lowercase "a r a a" wordmark top-left
        g.setColour (juce::Colours::white.withAlpha (0.94f));
        g.setFont (juce::FontOptions ((anyHot ? 24.0f : 21.0f), (anyHot ? juce::Font::bold : juce::Font::plain)));
        g.drawText ("a  r  a  a", 30, 26, 130, 28, juce::Justification::centredLeft);

        // 4. Floating glowing waveform (no heavy box — matches reference image!)
        std::array<float, 120> peaks {};
        juce::String fileName;
        backend.getWaveformSnapshot (peaks, fileName);

        const float wfX = 36.0f;
        const float wfY = 175.0f;
        const float wfW = 360.0f;
        const float wfMaxH = 44.0f + (anyHot ? 10.0f : 0.0f);
        const float barStep = wfW / static_cast<float> (peaks.size());

        for (size_t i = 0; i < peaks.size(); ++i)
        {
            float amp = 0.0f;
            if (backend.hasLoadedSample())
            {
                amp = peaks[i];
            }
            else
            {
                // Subtle ambient idle wave so the signature waveform stays alive even before loading
                const float t = static_cast<float> (i) / static_cast<float> (peaks.size());
                const float env = std::sin (t * juce::MathConstants<float>::pi);
                amp = env * (0.28f + 0.45f * std::abs (std::sin (t * 22.0f + animTime * 1.8f))) * (0.65f + rms * 0.7f);
            }

            const float bh = juce::jmax (2.0f, amp * wfMaxH * (1.0f + hit * 0.25f));
            const float x = wfX + static_cast<float> (i) * barStep;
            const float t = static_cast<float> (i) / static_cast<float> (peaks.size());
            g.setColour (pal.primary.interpolatedWith (pal.accent, t * 0.45f).withAlpha (isDraggingFile ? 1.0f : 0.88f));
            g.drawLine (x, wfY - bh, x, wfY + bh, juce::jmax (1.4f, barStep * 0.56f));
        }

        if (backend.hasLoadedSample())
        {
            const float phX = wfX + backend.getPlayheadNorm() * wfW;
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.drawLine (phX, wfY - wfMaxH * 0.8f, phX, wfY + wfMaxH * 0.8f, 1.2f);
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
        g.drawLine (154.0f, 408.0f, 154.0f, 434.0f, 1.0f);

        // Live BPM / Compressor GR indicator right side of bottom bar
        const juce::String status = juce::String (static_cast<int> (std::round (backend.getHostBpm()))) + " bpm"
                                  + (backend.getCompReduction() > 0.03f ? "  •  comp" : "");
        g.setColour (pal.accent.withAlpha (0.72f));
        g.setFont (juce::FontOptions (10.5f, juce::Font::plain));
        g.drawText (status, getWidth() - 108, 408, 92, 26, juce::Justification::centredRight);

        // 5. Expanded Advanced Drawer
        if (showAdvanced)
        {
            auto adv = juce::Rectangle<float> (16.0f, 456.0f, w - 32.0f, 148.0f);
            g.setColour (juce::Colour (0xF0120B17));
            g.fillRoundedRectangle (adv, 6.0f);
            g.setColour (anyHot ? pal.accent.withAlpha (0.85f) : pal.primary.withAlpha (0.35f));
            g.drawRoundedRectangle (adv, 6.0f, 1.0f);

            g.setColour (pal.accent.withAlpha (0.85f));
            g.setFont (juce::FontOptions (10.5f, juce::Font::plain));
            g.drawText ("granular slicer", 28, 464, 150, 16, juce::Justification::centredLeft);
            g.drawText ("mix & glue",      308, 464, 150, 16, juce::Justification::centredLeft);
            g.drawText ("engines & mood",  576, 464, 150, 16, juce::Justification::centredLeft);

            g.setColour (juce::Colours::white.withAlpha (0.70f));
            g.drawText ("offset",  28, 486, 56, 20, juce::Justification::centredLeft);
            g.drawText ("length",  28, 510, 56, 20, juce::Justification::centredLeft);
            g.drawText ("spray",   28, 534, 56, 20, juce::Justification::centredLeft);
            g.drawText ("pan",     28, 558, 56, 20, juce::Justification::centredLeft);
            g.drawText ("reverse", 28, 582, 56, 20, juce::Justification::centredLeft);

            g.drawText ("dry/wet",  308, 486, 60, 20, juce::Justification::centredLeft);
            g.drawText ("comp",     308, 512, 60, 20, juce::Justification::centredLeft);
            g.drawText ("smp gain", 308, 538, 60, 20, juce::Justification::centredLeft);
        }

        // 6. Signature neon outer border reacting to audio RMS
        g.setColour ((anyHot ? pal.accent : pal.primary).withAlpha (0.72f + rms * 0.28f));
        g.drawRect (getLocalBounds().toFloat().reduced (0.75f), 1.5f);
    }

    void resized() override
    {
        // 6 signature knobs row matching reference image
        const int rowY = 248;
        const int marginX = 34;
        const int knobW = (getWidth() - marginX * 2) / 6;
        for (int i = 0; i < 6; ++i)
            knobs[static_cast<size_t> (i)]->setBounds (marginX + i * knobW, rowY, knobW, 134);

        // Minimal bottom bar
        const int by = 408;
        advancedButton.setBounds  (24,  by, 120, 26);
        randomizeButton.setBounds (170, by, 84,  26);

        int sx = 262;
        for (int i = 0; i < 4; ++i)
        {
            slotButtons[static_cast<size_t> (i)].setBounds (sx, by, 26, 26);
            sx += 30;
        }

        playButton.setBounds   (390, by, 52, 26);
        soloButton.setBounds   (448, by, 48, 26);
        freezeButton.setBounds (502, by, 58, 26);
        browseButton.setBounds (566, by, 68, 26);

        // Advanced drawer layout
        offsetSlider.setBounds     (88, 486, 190, 20);
        lengthSlider.setBounds     (88, 510, 190, 20);
        spraySlider.setBounds      (88, 534, 190, 20);
        panSlider.setBounds        (88, 558, 190, 20);
        revSlider.setBounds        (88, 582, 190, 20);

        dryWetSlider.setBounds     (372, 486, 178, 20);
        compSlider.setBounds       (372, 512, 178, 20);
        sampleGainSlider.setBounds (372, 538, 178, 20);
        keyBox.setBounds           (308, 568, 60,  24);
        scaleBox.setBounds         (376, 568, 92,  24);
        moodBox.setBounds          (474, 568, 86,  24);

        famGrainBtn.setBounds   (576, 486, 102, 24);
        famShimmerBtn.setBounds (686, 486, 102, 24);
        famSpaceBtn.setBounds   (576, 518, 102, 24);
        famMotionBtn.setBounds  (686, 518, 102, 24);
    }

private:
    struct Petal { float x, y, vx, vy, size, angle, spin; };

    bool anyHot { false };

    void refreshHotState()
    {
        anyHot = false;
        for (int i = 0; i < 6; ++i)
        {
            bool h = knobs[static_cast<size_t> (i)]->isHot();
            if (h) anyHot = true;
            knobs[static_cast<size_t> (i)]->setHot (h);
        }
        const juce::Slider* advSliders[] = { &offsetSlider, &lengthSlider, &spraySlider, &panSlider,
                                              &revSlider, &dryWetSlider, &compSlider, &sampleGainSlider };
        for (const juce::Slider* s : advSliders)
        {
            double span = juce::jmax (1e-9, s->getMaximum() - s->getMinimum());
            double norm = (s->getValue() - s->getMinimum()) / span;
            if (norm > 0.9) { anyHot = true; break; }
        }
    }

    void loadBackgroundArtwork()
    {
        const std::array<juce::File, 3> candidates {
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
                    return;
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

    void applyMoodStyling()
    {
        const auto pal = getPalette (backend.getDirectionMood());
        for (auto& k : knobs)
            k->setColors (pal.primary, pal.secondary, pal.accent);

        auto styleGhost = [&] (juce::TextButton& b, juce::Colour accent)
        {
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0x66160D1C));
            b.setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.35f));
            b.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.72f));
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        };

        styleGhost (advancedButton, pal.primary);
        styleGhost (randomizeButton, pal.primary);
        for (auto& sb : slotButtons) styleGhost (sb, pal.secondary);
        styleGhost (playButton, juce::Colour (0xFF4ADE80));
        styleGhost (soloButton, juce::Colour (0xFFFFE600));
        styleGhost (freezeButton, juce::Colour (0xFF38E4FF));
        styleGhost (browseButton, pal.accent);
        styleGhost (famGrainBtn, pal.primary);
        styleGhost (famShimmerBtn, pal.accent);
        styleGhost (famSpaceBtn, pal.secondary);
        styleGhost (famMotionBtn, pal.primary);

        auto styleS = [&] (juce::Slider& s)
        {
            s.setColour (juce::Slider::thumbColourId, pal.primary);
            s.setColour (juce::Slider::trackColourId, pal.primary.withAlpha (0.50f));
            s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xFF281D30));
        };
        styleS (offsetSlider); styleS (lengthSlider); styleS (spraySlider);
        styleS (panSlider);    styleS (revSlider);    styleS (dryWetSlider);
        styleS (compSlider);   styleS (sampleGainSlider);

        auto styleC = [&] (juce::ComboBox& c)
        {
            c.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xFF1A1021));
            c.setColour (juce::ComboBox::outlineColourId, pal.primary.withAlpha (0.40f));
        };
        styleC (moodBox); styleC (keyBox); styleC (scaleBox);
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
                if (callbacks.setSamplePlaying) callbacks.setSamplePlaying (true);
                flashPulse = 0.85f;
            }
        });
    }

    void timerCallback() override
    {
        animTime += 1.0f / 30.0f;
        const float targetRms = juce::jlimit (0.0f, 1.0f, backend.getLastRms() * 2.4f);
        smoothedRms = smoothedRms * 0.78f + targetRms * 0.22f;
        smoothedTransient = smoothedTransient * 0.80f + backend.getTransientPulse() * 0.20f;
        flashPulse *= 0.88f;

        for (auto& p : petals)
        {
            const float petalBoost = anyHot ? 0.35f : 0.0f;
            p.x += p.vx * (1.0f + smoothedTransient * 2.5f + petalBoost);
            p.y += p.vy * (1.0f + smoothedRms * 1.6f + petalBoost);
            p.angle += p.spin;
            if (p.x < -16.0f) p.x = static_cast<float> (getWidth()) + 16.0f;
            if (p.y > 460.0f) { p.y = -12.0f; p.x = std::fmod (p.x + 197.0f, static_cast<float> (getWidth())); }
        }

        for (auto& k : knobs)
            k->tickAnimation (smoothedRms);

        knobs[0]->setValueFromHost (backend.getDream());
        knobs[1]->setValueFromHost (backend.getGrain());
        knobs[2]->setValueFromHost (backend.getBloom());
        knobs[3]->setValueFromHost (backend.getMotion());
        knobs[4]->setValueFromHost (backend.getDeep());
        knobs[5]->setValueFromHost (backend.getTimeSec());
        refreshHotState();

        repaint();
    }

    ARAA_VST3_Backend& backend;
    ParamCallbacks callbacks;
    juce::Image backgroundImage;

    std::array<std::unique_ptr<GlowKnob>, 6> knobs;
    std::array<juce::TextButton, 4> slotButtons;
    std::array<Petal, 14> petals {};

    juce::TextButton advancedButton, randomizeButton, playButton, soloButton, freezeButton, browseButton;
    juce::Slider offsetSlider, lengthSlider, spraySlider, panSlider, revSlider;
    juce::Slider dryWetSlider, compSlider, sampleGainSlider;
    juce::TextButton famGrainBtn, famShimmerBtn, famSpaceBtn, famMotionBtn;
    juce::ComboBox moodBox, keyBox, scaleBox;
    std::vector<juce::Component*> advancedComponents;

    std::unique_ptr<juce::FileChooser> chooser;
    bool isDraggingFile { false };
    bool showAdvanced { false };
    float animTime { 0.0f };
    float smoothedRms { 0.0f };
    float smoothedTransient { 0.0f };
    float flashPulse { 0.0f };
};
