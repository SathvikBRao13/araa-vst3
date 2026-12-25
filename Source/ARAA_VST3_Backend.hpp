#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

class ARAA_VST3_Backend
{
public:
    enum class MoodState : int
    {
        Drift  = 0,
        Fusion = 1,
        Clip   = 2
    };

    enum class RhythmMode : int
    {
        Free     = 0,
        Rhythmic = 1,
        Sync     = 2
    };

    // Warp modes modelled on the reverse-engineered Ableton Live 13 Beta
    // OWarper* hierarchy (see rea-warp-extract/README.md).
    enum class WarpMode : int
    {
        Off        = 0,  // OWarperUnWarped
        Beats      = 1,  // OWarperBeats: marker-locked transient-friendly stretch
        Tones      = 2,  // OWarperTones: pitch-preserving phase vocoder (long window)
        Texture    = 3,  // OWarperTexture / OWarperGrained: grain scatter + flux
        ComplexPro = 4,  // OWarperElastique: phase vocoder (REA-extracted algorithm)
        Reverse    = 5   // reversed / shuffled warp segments
    };

    // Compressor circuit models reverse-engineered from Ableton Live 13 Beta
    // Compressor2 (OCompressor2Processor). Model option strings found in EXE:
    // Opto, FB, FF1, FF2, Expand, Model (Legacy), Env Mode, EF Mode (Legacy), Log.
    // FB/FF1/FF2 are fast solid-state (FET-like) circuits; Opto and VCA are slower.
    // No literal "FET" string exists in the binary — FF1/FF2/FB are the closest
    // FET-style matches, treated as inference only.
    enum class CompModel : int
    {
        VCA   = 0,  // Model=0 in Live presets (VCA-style)
        Opto  = 1,  // Model=1 in Live presets (Opto-style)
        FB    = 2,  // feedback circuit (FET-like)
        FF1   = 3,  // feed-forward 1 circuit (FET-like)
        FF2   = 4,  // feed-forward 2 circuit (FET-like)
    };

    struct WarpMarker
    {
        double srcStart { 0.0 };     // normalized 0..1 in source sample
        double srcEnd   { 0.0 };     // normalized 0..1 in source sample
        double ratio    { 1.0 };     // effective stretch ratio for this segment
        bool   reverse  { false };   // reversed playback within this segment
    };

    struct GrainVoice
    {
        double phase { 0.0 };
        double startPos { 0.0 };
        double lengthSamples { 8000.0 };
        double dir { 1.0 };
        float pan { 0.0f };     // -1 left .. +1 right
        float pitch { 1.0f };
        bool active { true };
    };

    struct VariationRecipe
    {
        uint32_t seed { 1337u };
        float dream { 0.62f };
        float grain { 0.55f };
        float bloom { 0.68f };
        float motion { 0.42f };
        float deep { 0.64f };
        float grainOffset { 0.15f };     // 0..1 slice offset inside sample
        float grainLengthMs { 260.0f };  // 35..900ms
        float grainSpray { 0.35f };      // 0..1 scatter
        float grainPanSpread { 0.72f };  // 0..1 stereo spread
        float reverseChance { 0.30f };   // 0..0.9
        int scaleDegreeOffset { 0 };
        float shimmerAmount { 0.45f };
        float delayFeedback { 0.52f };
        float reverbRoom { 0.86f };
        int delayDivIndex { 2 };

        // Auto-randomized warp recipe (unique per variation seed)
        int   warpMode         { static_cast<int> (WarpMode::ComplexPro) };
        float warpAmount       { 0.65f };  // 0..1 warp intensity
        float warpRatio        { 1.0f };   // 0.5..2.0 overall time-stretch
        int   warpMarkerCount  { 4 };      // 3..7 warp markers
        float warpMarkerJitter { 0.18f };  // 0..0.35 segment boundary jitter
        float warpReverseProb  { 0.25f };  // 0..0.75 reversed-segment chance
        uint32_t warpSeed      { 0xA4AAu };

        // Compressor model (Live Compressor2 Model option, REA-extracted)
        int   compModel        { static_cast<int> (CompModel::VCA) };  // 0=VCA,1=Opto,2=FB,3=FF1,4=FF2

        // Redux (Redux2) downsample + bit-reduction params (REA-extracted)
        float reduxSampleRate  { 1.0f };   // 0..1 downsample factor (1.0 = no downsample)
        int   reduxBitDepth    { 16 };     // 1..16 quantization bits
        float reduxShape       { 1.0f };   // 0..1 quantizer transfer shape
        float reduxJitter      { 0.0f };   // 0..1 resampling clock jitter

        // Ableton reverb/delay-informed (observed param names from Reverb/Delay/Echo presets; DSP is clean-room)
        float reverbPreDelayMs { 0.0f };   // 0..60 ms (Ableton Reverb PreDelay observed)
        float reverbDiffusion  { 1.0f };   // 0..1 diffusion/size feel (mapped to comb feedback blend); 1.0 preserves prior
        int   delayMode        { 1 };      // 0=normal stereo, 1=ping-pong (Ableton Delay DelayLine_PingPong observed); 1 preserves prior cross-feedback
        float delayFilter      { 0.35f };  // 0..1 feedback tone darkening (reserved)
    };

    ARAA_VST3_Backend()
    {
        formatManager.registerBasicFormats();

        // Curated distinct archetypes so A / B / C / D sound noticeably different right away
        // Fields after delayDivIndex: warpMode, warpAmount, warpRatio, warpMarkerCount,
        //                             warpMarkerJitter, warpReverseProb, warpSeed,
        //                             compModel, reduxSampleRate, reduxBitDepth, reduxShape, reduxJitter
        variations[0] = { 1011u, 0.52f, 0.42f, 0.68f, 0.28f, 0.66f, 0.08f, 480.0f, 0.22f, 0.55f, 0.15f,  0, 0.32f, 0.42f, 0.84f, 2,
                          static_cast<int> (WarpMode::Tones),      0.55f, 0.92f, 4, 0.14f, 0.12f, 0x1011A4AAu,
                          static_cast<int> (CompModel::FB),   0.60f,  8, 0.50f, 0.10f }; // A: warm cloud
        variations[1] = { 2027u, 0.72f, 0.56f, 0.84f, 0.48f, 0.78f, 0.28f, 310.0f, 0.46f, 0.92f, 0.30f,  7, 0.72f, 0.56f, 0.90f, 3,
                          static_cast<int> (WarpMode::ComplexPro), 0.72f, 1.12f, 5, 0.22f, 0.24f, 0x2027A4AAu,
                          static_cast<int> (CompModel::FF1),  0.40f,  4, 0.30f, 0.20f }; // B: shimmer drift
        variations[2] = { 3049u, 0.64f, 0.78f, 0.54f, 0.62f, 0.38f, 0.48f, 115.0f, 0.62f, 0.82f, 0.42f, -5, 0.25f, 0.64f, 0.74f, 0,
                          static_cast<int> (WarpMode::Beats),      0.80f, 0.78f, 6, 0.26f, 0.45f, 0x3049A4AAu,
                          static_cast<int> (CompModel::FF2),  0.80f, 12, 0.70f, 0.05f }; // C: deep slice
        variations[3] = { 4093u, 0.80f, 0.66f, 0.90f, 0.34f, 0.52f, 0.66f, 640.0f, 0.70f, 0.96f, 0.72f, 12, 0.60f, 0.58f, 0.92f, 4,
                          static_cast<int> (WarpMode::Texture),    0.88f, 1.35f, 5, 0.30f, 0.60f, 0x4093A4AAu,
                          static_cast<int> (CompModel::Opto), 0.30f,  2, 0.90f, 0.30f }; // D: frozen halo

        applyVariation (0, true);

        for (size_t v = 0; v < grainVoices.size(); ++v)
        {
            grainVoices[v].phase = static_cast<double> (v) * 0.25;
            grainVoices[v].pan = (v % 2 == 0) ? -0.5f : 0.5f;
        }
    }

    // Jump playback & all 4 granular voices straight to clicked waveform time point
    void seekToNorm (float norm)
    {
        const float clamped = juce::jlimit (0.0f, 0.98f, norm);
        grainOffset.store (clamped);
        playheadNorm.store (clamped);

        const int len = loadedSampleLength.load();
        if (len > 64)
        {
            const double target = static_cast<double> (len) * static_cast<double> (clamped);
            linearReadPos = target;
            for (size_t v = 0; v < grainVoices.size(); ++v)
            {
                grainVoices[v].startPos = target;
                grainVoices[v].phase = static_cast<double> (v) * 0.25;
            }
        }
    }

    VariationRecipe getVariationRecipe (int slot) const noexcept
    {
        return variations[static_cast<size_t> (juce::jlimit (0, 3, slot))];
    }

    void prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 0.0) ? sampleRate : 48000.0;

        sampleBuffer.setSize (2, static_cast<int> (currentSampleRate * 30.0), false, true, true);
        warpedSampleBuffer.setSize (2, static_cast<int> (currentSampleRate * 30.0), false, true, true);
        renderWarpedSample();
        const int cloudLen = static_cast<int> (currentSampleRate * 3.0);
        frozenBuffer.setSize (2, cloudLen, false, true, true);
        delayBuffer.setSize (2, static_cast<int> (currentSampleRate * 2.5), false, true, true);
        chorusBuffer.setSize (2, static_cast<int> (currentSampleRate * 0.08), false, true, true);
        shimmerBuffer.setSize (2, static_cast<int> (currentSampleRate * 0.40), false, true, true);

        const std::array<double, 6> combSec { 0.0437, 0.0529, 0.0613, 0.0719, 0.0831, 0.0977 };
        for (size_t c = 0; c < combBuffersL.size(); ++c)
        {
            combBuffersL[c].assign (static_cast<size_t> (juce::jmax (32, static_cast<int> (currentSampleRate * combSec[c]))), 0.0f);
            combBuffersR[c].assign (static_cast<size_t> (juce::jmax (32, static_cast<int> (currentSampleRate * (combSec[c] + 0.0041)))), 0.0f);
            combIdxL[c] = 0;
            combIdxR[c] = 0;
            combLpL[c] = 0.0f;
            combLpR[c] = 0.0f;
        }

        const std::array<double, 3> apSec { 0.0051, 0.0126, 0.0037 };
        for (size_t a = 0; a < allpassBuffersL.size(); ++a)
        {
            allpassBuffersL[a].assign (static_cast<size_t> (juce::jmax (16, static_cast<int> (currentSampleRate * apSec[a]))), 0.0f);
            allpassBuffersR[a].assign (static_cast<size_t> (juce::jmax (16, static_cast<int> (currentSampleRate * (apSec[a] + 0.0013)))), 0.0f);
            allpassIdxL[a] = 0;
            allpassIdxR[a] = 0;
        }

        // Pre-allocate 5 stereo Chroma-inspired harmonic color resonators (zero alloc on audio thread)
        const size_t maxChromaLen = static_cast<size_t> (juce::jmax (64, static_cast<int> (currentSampleRate * 0.018)));
        for (size_t t = 0; t < chromaBufL.size(); ++t)
        {
            chromaBufL[t].assign (maxChromaLen, 0.0f);
            chromaBufR[t].assign (maxChromaLen, 0.0f);
            chromaIdxL[t] = 0;
            chromaIdxR[t] = 0;
            chromaLpL[t] = 0.0f;
            chromaLpR[t] = 0.0f;
        }
        cachedChromaKey = -1;
        cachedChromaScale = -1;
        updateChromaTuning (rootKey.load(), scaleType.load());

        delayWritePos = 0;
        chorusWritePos = 0;
        shimmerWritePos = 0;
        shimmerPhaseA = 0.0;
        shimmerPhaseB = 0.5;
        freezeWritePos = 0;
        freezeReadPos = 0;
        frozenLength = 0;
        lfoPhase = 0.0;
        chorusPhase = 0.0;
        toneLpL = 0.0f;
        toneLpR = 0.0f;
        compEnv = 0.0f;
        fastEnv = 0.0f;
        slowEnv = 0.0f;
        transientPulse.store (0.0f);
        linearReadPos = 0.0;
    }

    void releaseResources()
    {
        delayBuffer.clear();
        chorusBuffer.clear();
        shimmerBuffer.clear();
        frozenBuffer.clear();
        warpedSampleBuffer.clear();
    }

    bool loadSampleFromFile (const juce::File& file)
    {
        if (! file.existsAsFile())
            return false;

        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0)
            return false;

        const double srcRate = (reader->sampleRate > 0.0) ? reader->sampleRate : currentSampleRate;
        const int srcCh = juce::jlimit (1, 2, static_cast<int> (reader->numChannels));
        const int maxSrcSamples = static_cast<int> (juce::jmin<juce::int64> (
            reader->lengthInSamples, static_cast<juce::int64> (srcRate * 30.0)));

        juce::AudioBuffer<float> temp (srcCh, maxSrcSamples);
        reader->read (&temp, 0, maxSrcSamples, 0, true, srcCh > 1);

        const double ratio = srcRate / currentSampleRate;
        const int maxDest = juce::jmax (1, sampleBuffer.getNumSamples());
        const int destLen = juce::jlimit (1, maxDest, static_cast<int> (std::floor (maxSrcSamples / ratio)));

        juce::AudioBuffer<float> resampled (2, destLen);
        for (int i = 0; i < destLen; ++i)
        {
            const double srcPos = i * ratio;
            const int i0 = juce::jlimit (0, maxSrcSamples - 1, static_cast<int> (srcPos));
            const int i1 = juce::jlimit (0, maxSrcSamples - 1, i0 + 1);
            const float frac = static_cast<float> (srcPos - i0);
            const int rCh = (srcCh > 1) ? 1 : 0;

            resampled.setSample (0, i, temp.getSample (0, i0) + (temp.getSample (0, i1) - temp.getSample (0, i0)) * frac);
            resampled.setSample (1, i, temp.getSample (rCh, i0) + (temp.getSample (rCh, i1) - temp.getSample (rCh, i0)) * frac);
        }

        std::array<float, 120> peaks {};
        const int step = juce::jmax (1, destLen / static_cast<int> (peaks.size()));
        for (size_t b = 0; b < peaks.size(); ++b)
        {
            float p = 0.0f;
            const int start = static_cast<int> (b) * step;
            const int end = juce::jmin (destLen, start + step);
            for (int s = start; s < end; ++s)
                p = juce::jmax (p, juce::jmax (std::abs (resampled.getSample (0, s)),
                                               std::abs (resampled.getSample (1, s))));
            peaks[b] = p;
        }

        {
            const juce::SpinLock::ScopedLockType lock (sampleLock);
            sampleBuffer.clear();
            for (int ch = 0; ch < 2; ++ch)
                sampleBuffer.copyFrom (ch, 0, resampled, ch, 0, destLen);
            loadedSampleLength.store (destLen);
            waveformPeaks = peaks;
            loadedFileName = file.getFileName();
            linearReadPos = 0.0;
            for (size_t v = 0; v < grainVoices.size(); ++v)
            {
                grainVoices[v].phase = static_cast<double> (v) * 0.25;
                grainVoices[v].startPos = static_cast<double> (destLen) * static_cast<double> (grainOffset.load());
            }
        }

        hasSampleLoaded.store (true);
        samplePlaying.store (true);
        renderWarpedSample();
        return true;
    }

    void clearSample()
    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        sampleBuffer.clear();
        warpedSampleBuffer.clear();
        waveformPeaks.fill (0.0f);
        loadedFileName.clear();
        loadedSampleLength.store (0);
        warpedSampleLength.store (0);
        warpReady.store (false);
        hasSampleLoaded.store (false);
    }

    // Main 6 macros
    void setDream (float v)   { dream.store  (juce::jlimit (0.0f, 1.0f, v)); }
    void setGrain (float v)   { grain.store  (juce::jlimit (0.0f, 1.0f, v)); }
    void setBloom (float v)   { bloom.store  (juce::jlimit (0.0f, 1.0f, v)); }
    void setMotion (float v)  { motion.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setDeep (float v)    { deep.store   (juce::jlimit (0.0f, 1.0f, v)); }
    void setTimeSec (float s) { timeSec.store (juce::jlimit (3.0f, 30.0f, s)); }

    float getDream() const noexcept   { return dream.load(); }
    float getGrain() const noexcept   { return grain.load(); }
    float getBloom() const noexcept   { return bloom.load(); }
    float getMotion() const noexcept  { return motion.load(); }
    float getDeep() const noexcept    { return deep.load(); }
    float getTimeSec() const noexcept { return timeSec.load(); }

    // Granular slicer parameters
    void setGrainOffset (float v)    { grainOffset.store (juce::jlimit (0.0f, 0.95f, v)); }
    void setGrainLengthMs (float ms) { grainLengthMs.store (juce::jlimit (35.0f, 900.0f, ms)); }
    void setGrainSpray (float v)     { grainSpray.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setGrainPanSpread (float v) { grainPanSpread.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setReverseChance (float v)  { reverseChance.store (juce::jlimit (0.0f, 0.95f, v)); }

    float getGrainOffset() const noexcept    { return grainOffset.load(); }
    float getGrainLengthMs() const noexcept  { return grainLengthMs.load(); }
    float getGrainSpray() const noexcept     { return grainSpray.load(); }
    float getGrainPanSpread() const noexcept { return grainPanSpread.load(); }
    float getReverseChance() const noexcept  { return reverseChance.load(); }

    // Global Dry/Wet + Compression + Sample controls
    void setDryWet (float v)       { dryWet.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setDryLevel (float v)     { dryLevel.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setWetLevel (float v)     { wetLevel.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setCompAmount (float v)   { compAmount.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setCompModel (int m)      { compModel.store (juce::jlimit (static_cast<int> (CompModel::VCA),
                                                                     static_cast<int> (CompModel::FF2), m)); }
    void setSamplePlaying (bool p) { samplePlaying.store (p); }
    void setSampleSolo (bool s)    { sampleSolo.store (s); }
    void setBypassed (bool b)      { bypassed.store (b); }
    void setSampleGain (float g)   { sampleGain.store (juce::jlimit (0.0f, 2.5f, g)); }

    float getDryWet() const noexcept      { return dryWet.load(); }
    float getDryLevel() const noexcept    { return dryLevel.load(); }
    float getWetLevel() const noexcept    { return wetLevel.load(); }
    float getCompAmount() const noexcept  { return compAmount.load(); }
    int   getCompModel() const noexcept   { return compModel.load(); }
    void setReduxSampleRate (float v) { reduxSampleRate.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setReduxBitDepth (int b)     { reduxBitDepth.store (juce::jlimit (1, 16, b)); }
    void setReduxShape (float v)      { reduxShape.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setReduxJitter (float v)     { reduxJitter.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setChromaAmount (float v)    { chromaAmount.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setHarmonyEnabled (bool b)   { harmonyEnabled.store (b); }
    float getReduxSampleRate() const noexcept { return reduxSampleRate.load(); }
    int   getReduxBitDepth() const noexcept   { return reduxBitDepth.load(); }
    float getReduxShape() const noexcept      { return reduxShape.load(); }
    float getReduxJitter() const noexcept     { return reduxJitter.load(); }
    float getChromaAmount() const noexcept    { return chromaAmount.load(); }
    bool  isHarmonyEnabled() const noexcept   { return harmonyEnabled.load(); }
    bool isSamplePlaying() const noexcept { return samplePlaying.load(); }
    bool getSampleSolo() const noexcept   { return sampleSolo.load(); }
    bool isBypassed() const noexcept      { return bypassed.load(); }
    float getSampleGain() const noexcept  { return sampleGain.load(); }

    // Engine toggles & musicality
    void setGranularEnabled (bool b) { enableGranular.store (b); }
    void setShimmerEnabled (bool b)  { enableShimmer.store (b); }
    void setSpaceEnabled (bool b)    { enableSpace.store (b); }
    void setMotionEnabled (bool b)   { enableMotion.store (b); }
    void setRhythmMode (int m)       { rhythmMode.store (juce::jlimit (0, 2, m)); }
    void setRootKey (int k)          { rootKey.store (juce::jlimit (0, 11, k)); }
    void setScaleType (int s)        { scaleType.store (juce::jlimit (0, 5, s)); }
    void setDirectionMood (int m)    { directionMood.store (juce::jlimit (0, 4, m)); }
    void setFreeze (bool f)          { isFrozen.store (f); if (f) freezeReadPos = 0; }
    void setHostBpm (double bpm)     { if (bpm >= 30.0 && bpm <= 300.0) hostBpm.store (static_cast<float> (bpm)); }

    bool isGranularEnabled() const noexcept { return enableGranular.load(); }
    bool isShimmerEnabled() const noexcept  { return enableShimmer.load(); }
    bool isSpaceEnabled() const noexcept    { return enableSpace.load(); }
    bool isMotionEnabled() const noexcept   { return enableMotion.load(); }
    int getRhythmMode() const noexcept      { return rhythmMode.load(); }
    int getRootKey() const noexcept         { return rootKey.load(); }
    int getScaleType() const noexcept       { return scaleType.load(); }
    int getDirectionMood() const noexcept   { return directionMood.load(); }
    bool getFreeze() const noexcept         { return isFrozen.load(); }
    float getHostBpm() const noexcept       { return hostBpm.load(); }

    // -----------------------------------------------------------------
    // WARP ENGINE (REA-extracted Ableton-style marker + phase-vocoder warp)
    // Off audio thread only; processBlock just picks the pre-rendered buffer.
    // -----------------------------------------------------------------
    void setWarpMode (int m)
    {
        const int c = juce::jlimit (static_cast<int> (WarpMode::Off),
                                    static_cast<int> (WarpMode::Reverse), m);
        int prev = activeWarpMode.load();
        while (prev != c && ! activeWarpMode.compare_exchange_weak (prev, c)) {}
        if (prev != c) warpDirty.store (true);
    }
    void setWarpAmount (float v)
    {
        const float c = juce::jlimit (0.0f, 1.0f, v);
        float prev = activeWarpAmount.load();
        while (std::abs (prev - c) > 1e-4f && ! activeWarpAmount.compare_exchange_weak (prev, c)) {}
        if (std::abs (prev - c) > 1e-4f) warpDirty.store (true);
    }
    void setWarpRatio (float r)
    {
        const float c = juce::jlimit (0.5f, 2.0f, r);
        float prev = activeWarpRatio.load();
        while (std::abs (prev - c) > 1e-4f && ! activeWarpRatio.compare_exchange_weak (prev, c)) {}
        if (std::abs (prev - c) > 1e-4f) warpDirty.store (true);
    }
    void setWarpEnabled (bool b)
    {
        warpEnabled.store (b);
    }

    /** Called from the UI timer (120 Hz) to re-render dirty warp buffers
        off the audio thread — zero allocations inside processBlock. */
    void tickWarpRender()
    {
        if (warpDirty.exchange (false))
            renderWarpedSample();
        warpDirty.store (false);
    }

    int   getWarpMode()   const noexcept { return activeWarpMode.load(); }
    float getWarpAmount() const noexcept { return activeWarpAmount.load(); }
    float getWarpRatio()  const noexcept { return activeWarpRatio.load(); }
    bool  isWarpEnabled() const noexcept { return warpEnabled.load(); }

    void setActiveVariation (int slot)
    {
        const int clamped = juce::jlimit (0, 3, slot);
        activeSlot.store (clamped);
        applyVariation (clamped, true);
    }
    int getActiveVariation() const noexcept { return activeSlot.load(); }

    VariationRecipe randomizeNoticeable (int slot)
    {
        const int clamped = juce::jlimit (0, 3, slot);
        std::random_device rd;
        const uint32_t seed = rd() ^ static_cast<uint32_t> (juce::Time::getHighResolutionTicks());
        generateNoticeableRecipe (clamped, seed);
        activeSlot.store (clamped);
        applyVariation (clamped, true);
        return variations[static_cast<size_t> (clamped)];
    }

    uint32_t getCurrentSeed() const noexcept
    {
        return variations[static_cast<size_t> (juce::jlimit (0, 3, activeSlot.load()))].seed;
    }

    int getCurrentMoodIndex() const noexcept { return currentMood.load(); }
    float getLastRms() const noexcept        { return lastRms.load(); }
    float getTransientPulse() const noexcept { return transientPulse.load(); }
    float getCompReduction() const noexcept  { return compReduction.load(); }
    float getPlayheadNorm() const noexcept   { return playheadNorm.load(); }
    bool hasLoadedSample() const noexcept    { return hasSampleLoaded.load(); }

    void getWaveformSnapshot (std::array<float, 120>& dest, juce::String& nameOut) const
    {
        const juce::SpinLock::ScopedTryLockType lock (sampleLock);
        if (lock.isLocked())
        {
            dest = waveformPeaks;
            nameOut = loadedFileName;
        }
    }

    void processBlock (juce::AudioBuffer<float>& buffer)
    {
        juce::ScopedNoDenormals noDenormals;

        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        // Clean plugin bypass: pass dry input untouched
        if (bypassed.load())
        {
            compReduction.store (0.0f);
            return;
        }

        // Input RMS & peak metering
        double sumSq = 0.0;
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                const float s = d[i];
                sumSq += static_cast<double> (s) * static_cast<double> (s);
                const float a = std::abs (s);
                if (a > peak) peak = a;
            }
        }
        const float rms = static_cast<float> (std::sqrt (sumSq / juce::jmax (1, numChannels * numSamples)));
        lastRms.store (rms);

        if (peak >= 0.95f)     currentMood.store (static_cast<int> (MoodState::Clip));
        else if (rms >= 0.12f) currentMood.store (static_cast<int> (MoodState::Fusion));
        else                   currentMood.store (static_cast<int> (MoodState::Drift));

        // Freeze seamless loop
        if (isFrozen.load() && frozenLength > 128)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const int idx = freezeReadPos % frozenLength;
                buffer.setSample (0, i, frozenBuffer.getSample (0, idx));
                if (numChannels > 1)
                    buffer.setSample (1, i, frozenBuffer.getSample (1, idx));
                ++freezeReadPos;
            }
            return;
        }

        const float bpm = juce::jlimit (40.0f, 240.0f, hostBpm.load());
        const double secPerBeat = 60.0 / static_cast<double> (bpm);

        const float pDream   = dream.load();
        const float pGrain   = grain.load();
        const float pBloom   = bloom.load();
        const float pMotion  = motion.load();
        const float pDeep    = deep.load();
        const float pTime    = timeSec.load();
        const float pDryLevel = dryLevel.load();
        const float pWetLevel = wetLevel.load();
        const float pComp    = compAmount.load();

        const float gOffset  = grainOffset.load();
        const float gLenMs   = grainLengthMs.load();
        const float gSpray   = grainSpray.load();
        const float gSpread  = grainPanSpread.load();
        const float revProb  = reverseChance.load();

        const bool isSolo    = sampleSolo.load();
        const bool isPlaying = samplePlaying.load();
        const float sGain    = sampleGain.load();
        const bool doGrain   = enableGranular.load();
        const bool doShimmer = enableShimmer.load();
        const bool doSpace   = enableSpace.load();
        const bool doMotion  = enableMotion.load();
        const int rMode      = rhythmMode.load();

        const float scalePitch = computeScalePitchRatio (
            activeScaleOffset.load(), rootKey.load(), scaleType.load());

        static constexpr std::array<double, 5> delayDivs { 0.25, 0.375, 0.5, 0.75, 1.0 };
        const double baseDelaySec = (rMode == static_cast<int> (RhythmMode::Free))
                                        ? 0.34
                                        : (secPerBeat * delayDivs[static_cast<size_t> (juce::jlimit (0, 4, activeDelayDiv.load()))]);
        const int delaySamples = juce::jlimit (256, delayBuffer.getNumSamples() - 2,
            static_cast<int> (juce::jlimit (0.09, 2.2, baseDelaySec * (0.75 + pTime / 40.0)) * currentSampleRate));

        const float delayFb    = juce::jlimit (0.12f, 0.76f, activeDelayFb.load() * (0.35f + pBloom * 0.65f));
        const float reverbRoom = juce::jlimit (0.42f, 0.94f, activeReverbRoom.load() * (0.55f + pBloom * 0.45f)
                                            * juce::jlimit (0.70f, 1.10f, activeReverbDiffusion.load()));
        const float reverbDamp = juce::jlimit (0.14f, 0.75f, 0.70f - pDeep * 0.48f);
        const int   delayMode  = activeDelayMode.load();
        const float delayTone  = juce::jlimit (0.0f, 1.0f, activeDelayFilter.load());
        const int   preDelaySamp = juce::jlimit (0, delayBuffer.getNumSamples() - 2,
            static_cast<int> (juce::jlimit (0.0f, 60.0f, activeReverbPreDelayMs.load()) * 0.001f * currentSampleRate));
        juce::ignoreUnused (delayTone); // reserved for feedback-tone filter (stateful) in future pass
        const float shimAmt    = doShimmer ? (activeShimmerAmt.load() * (0.25f + pDream * 0.75f) * pBloom) : 0.0f;

        const double lfoInc    = (0.09 + pMotion * 0.65) / currentSampleRate;
        const double chorusInc = (0.32 + pMotion * 0.75) / currentSampleRate;
        const float toneCoeff  = juce::jlimit (0.035f, 0.96f, 0.04f + pDeep * pDeep * 0.92f);

        const juce::SpinLock::ScopedTryLockType lock (sampleLock);
        const bool useWarp = warpEnabled.load() && warpReady.load() &&
                             activeWarpMode.load() != static_cast<int> (WarpMode::Off);
        juce::AudioBuffer<float>& activeBuf = useWarp ? warpedSampleBuffer : sampleBuffer;
        const int activeLen = useWarp ? warpedSampleLength.load() : loadedSampleLength.load();
        const bool canPlaySample = lock.isLocked() && activeLen > 64 && isPlaying;
        const int sampleLoopLen = canPlaySample
                                      ? juce::jlimit (64, activeBuf.getNumSamples(),
                                          juce::jmin (activeLen,
                                                      static_cast<int> (currentSampleRate * pTime)))
                                      : 64;

        const int delayLen   = juce::jmax (256, delayBuffer.getNumSamples());
        const int chorusLen  = juce::jmax (64, chorusBuffer.getNumSamples());
        const int shimmerLen = juce::jmax (128, shimmerBuffer.getNumSamples());
        const int freezeCap  = juce::jmax (128, frozenBuffer.getNumSamples());

        float localTransient = transientPulse.load() * 0.90f;
        float maxGr = 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = buffer.getSample (0, i);
            const float inR = (numChannels > 1) ? buffer.getSample (1, i) : inL;

            const float instAmp = juce::jmax (std::abs (inL), std::abs (inR));
            fastEnv += ((instAmp > fastEnv) ? 0.06f : 0.003f) * (instAmp - fastEnv);
            slowEnv += ((instAmp > slowEnv) ? 0.002f : 0.0005f) * (instAmp - slowEnv);
            if (fastEnv > slowEnv * 1.85f + 0.045f && localTransient < 0.30f)
                localTransient = 1.0f;

            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0) lfoPhase -= 1.0;
            const float lfo = static_cast<float> (std::sin (lfoPhase * juce::MathConstants<double>::twoPi));

            chorusPhase += chorusInc;
            if (chorusPhase >= 1.0) chorusPhase -= 1.0;
            const float chLfo = static_cast<float> (std::sin (chorusPhase * juce::MathConstants<double>::twoPi));

            // -----------------------------------------------------------------
            // A) 4-VOICE GRANULAR SLICER ENGINE (Offset, Length, Spray, Pan, Reverse!)
            // -----------------------------------------------------------------
            float drySampL = 0.0f;
            float drySampR = 0.0f;
            float granL = 0.0f;
            float granR = 0.0f;

            if (canPlaySample)
            {
                // Clean linear playback (anchor for Dry/Wet blend)
                linearReadPos += 1.0;
                while (linearReadPos >= sampleLoopLen) linearReadPos -= sampleLoopLen;
                const int li0 = juce::jlimit (0, sampleLoopLen - 1, static_cast<int> (linearReadPos));
                const int li1 = (li0 + 1) % sampleLoopLen;
                const float lf = static_cast<float> (linearReadPos - li0);
                drySampL = (activeBuf.getSample (0, li0) * (1.0f - lf) + activeBuf.getSample (0, li1) * lf) * sGain;
                drySampR = (activeBuf.getSample (1, li0) * (1.0f - lf) + activeBuf.getSample (1, li1) * lf) * sGain;

                // Multi-voice granular slicer — EXACT 1:1 slider response (Serum 2 / Grain Delay style)
                if (doGrain)
                {
                    // Exact grain length in ms from the length slider (zero hidden macro scaling!)
                    const double baseGrainSamples = juce::jlimit (
                        currentSampleRate * 0.035,
                        currentSampleRate * 0.90,
                        (gLenMs * 0.001) * currentSampleRate);

                    for (size_t v = 0; v < grainVoices.size(); ++v)
                    {
                        auto& gv = grainVoices[v];
                        gv.phase += 1.0 / juce::jmax (256.0, gv.lengthSamples);
                        if (gv.phase >= 1.0)
                        {
                            gv.phase -= 1.0;
                            // Exact spray width around offset (0 = locked tight, 1 = full sample scatter)
                            const double scatter = (fastRand01() - 0.5) * static_cast<double> (sampleLoopLen) * gSpray;
                            gv.startPos = static_cast<double> (sampleLoopLen) * gOffset + scatter;
                            while (gv.startPos < 0.0)            gv.startPos += sampleLoopLen;
                            while (gv.startPos >= sampleLoopLen) gv.startPos -= sampleLoopLen;

                            gv.lengthSamples = baseGrainSamples * (0.90 + fastRand01() * 0.20 * (0.25 + gSpray * 0.75));
                            gv.dir = (fastRand01() < revProb) ? -1.0 : 1.0;
                            // Balanced L/R stereo spread strictly scaled by pan slider (0 = center mono)
                            gv.pan = ((v % 2 == 0) ? -1.0f : 1.0f) * gSpread * (0.45f + fastRand01() * 0.55f);
                            // Voice 0 stays anchored at 1.0x; others get subtle harmonic scale ratios
                            gv.pitch = (v == 0) ? 1.0f : (v == 3 ? scalePitch : (1.0f + (scalePitch - 1.0f) * 0.5f));
                        }

                        double pos = gv.startPos + gv.dir * gv.phase * gv.lengthSamples * gv.pitch;
                        while (pos < 0.0)            pos += sampleLoopLen;
                        while (pos >= sampleLoopLen) pos -= sampleLoopLen;

                        const int i0 = juce::jlimit (0, sampleLoopLen - 1, static_cast<int> (pos));
                        const int i1 = (i0 + 1) % sampleLoopLen;
                        const float f = static_cast<float> (pos - i0);
                        const float sL = activeBuf.getSample (0, i0) * (1.0f - f) + activeBuf.getSample (0, i1) * f;
                        const float sR = activeBuf.getSample (1, i0) * (1.0f - f) + activeBuf.getSample (1, i1) * f;

                        // Smooth raised-cosine Hann window
                        const float win = 0.5f - 0.5f * static_cast<float> (std::cos (gv.phase * juce::MathConstants<double>::twoPi));
                        const float panL = std::sqrt (0.5f * (1.0f - gv.pan));
                        const float panR = std::sqrt (0.5f * (1.0f + gv.pan));

                        granL += sL * win * panL;
                        granR += sR * win * panR;
                    }

                    // Normalize 4 overlapping voices cleanly
                    granL *= 0.62f * sGain;
                    granR *= 0.62f * sGain;
                }
                else
                {
                    granL = drySampL;
                    granR = drySampR;
                }
            }

            // Source dry anchor vs wet granular transformed source
            const float cleanL = isSolo ? drySampL : (inL + drySampL * 0.75f);
            const float cleanR = isSolo ? drySampR : (inR + drySampR * 0.75f);

            const float grainMix = doGrain ? pGrain : 0.0f;
            float procL = isSolo
                              ? (drySampL * (1.0f - grainMix) + granL * grainMix)
                              : (inL * (1.0f - pDream * 0.35f) + (drySampL * (1.0f - grainMix) + granL * grainMix) * (0.45f + pDream * 0.55f));
            float procR = isSolo
                              ? (drySampR * (1.0f - grainMix) + granR * grainMix)
                              : (inR * (1.0f - pDream * 0.35f) + (drySampR * (1.0f - grainMix) + granR * grainMix) * (0.45f + pDream * 0.55f));

            // -----------------------------------------------------------------
            // A.5) IMPROVED REDUX2 (anti-alias pre-filter + jittered downsample
            //      + soft-shaped bit reduction + warm post-filter)
            // -----------------------------------------------------------------
            const float rRate   = juce::jlimit (0.18f, 1.0f, reduxSampleRate.load());
            const int   rBits   = juce::jlimit (3, 16, reduxBitDepth.load());
            const float rShape  = juce::jlimit (0.0f, 1.0f, reduxShape.load());
            const float rJitter = juce::jlimit (0.0f, 0.45f, reduxJitter.load());
            const float rAmt    = juce::jmax (1.0f - rRate, static_cast<float> (16 - rBits) / 13.0f);
            if (rAmt > 0.01f)
            {
                const float preCoeff = juce::jlimit (0.14f, 0.94f, 0.88f - rAmt * 0.48f);
                reduxPreL += preCoeff * (procL - reduxPreL);
                reduxPreR += preCoeff * (procR - reduxPreR);

                const float baseHold = 1.0f + (1.0f - rRate) * 14.0f;
                const float jitter   = (fastRand01() - 0.5f) * rJitter * 4.5f;
                const float holdStep = juce::jlimit (1.0f, 18.0f, baseHold + jitter);
                reduxPhase += 1.0f;
                if (reduxPhase >= holdStep)
                {
                    reduxPhase -= holdStep;
                    const float levels = std::pow (2.0f, static_cast<float> (rBits)) * 0.5f;
                    auto quantize = [levels, rShape] (float x)
                    {
                        const float shaped = (rShape < 0.98f)
                            ? std::tanh (x * (1.0f + (1.0f - rShape) * 1.4f)) / std::tanh (1.0f + (1.0f - rShape) * 1.4f)
                            : x;
                        return std::round (shaped * levels) / levels;
                    };
                    reduxHoldL = quantize (reduxPreL);
                    reduxHoldR = quantize (reduxPreR);
                }

                const float postCoeff = juce::jlimit (0.12f, 0.92f, 0.84f - rAmt * 0.42f);
                reduxPostL += postCoeff * (reduxHoldL - reduxPostL);
                reduxPostR += postCoeff * (reduxHoldR - reduxPostR);

                const float rMix = juce::jlimit (0.0f, 0.88f, rAmt * 0.92f);
                procL = procL * (1.0f - rMix) + reduxPostL * rMix;
                procR = procR * (1.0f - rMix) + reduxPostR * rMix;
            }

            // -----------------------------------------------------------------
            // B) DEEP: Resonant tone filter + subtle warmth
            // -----------------------------------------------------------------
            const float fCoeff = juce::jlimit (0.03f, 0.96f, toneCoeff + (doMotion ? lfo * pMotion * 0.20f : 0.0f));
            toneLpL += fCoeff * (procL - toneLpL);
            toneLpR += fCoeff * (procR - toneLpR);
            procL = std::tanh (toneLpL * (1.0f + (1.0f - pDeep) * 0.85f));
            procR = std::tanh (toneLpR * (1.0f + (1.0f - pDeep) * 0.85f));

            // -----------------------------------------------------------------
            // C) MOTION: Stereo chorus + gentle auto-pan
            // -----------------------------------------------------------------
            if (doMotion && pMotion > 0.01f)
            {
                chorusBuffer.setSample (0, chorusWritePos, procL);
                chorusBuffer.setSample (1, chorusWritePos, procR);
                const double modL = (0.011 + 0.005 * chLfo * pMotion) * currentSampleRate;
                const double modR = (0.015 - 0.005 * chLfo * pMotion) * currentSampleRate;

                auto readCh = [&] (int ch, double dSamp)
                {
                    double rp = static_cast<double> (chorusWritePos) - dSamp;
                    while (rp < 0.0) rp += chorusLen;
                    const int i0 = juce::jlimit (0, chorusLen - 1, static_cast<int> (rp));
                    const int i1 = (i0 + 1) % chorusLen;
                    const float f = static_cast<float> (rp - i0);
                    return chorusBuffer.getSample (ch, i0) * (1.0f - f) + chorusBuffer.getSample (ch, i1) * f;
                };

                procL = procL * 0.62f + readCh (0, modL) * 0.48f;
                procR = procR * 0.62f + readCh (1, modR) * 0.48f;
                if (++chorusWritePos >= chorusLen) chorusWritePos = 0;

                const float pan = lfo * pMotion * 0.35f;
                procL *= (1.0f - juce::jmax (0.0f, pan));
                procR *= (1.0f + juce::jmin (0.0f, pan));
            }

            // -----------------------------------------------------------------
            // C.5) CHROMA: Scale & Key Harmonic Color Resonator (+ Harmony boost)
            // -----------------------------------------------------------------
            const float pChroma = chromaAmount.load();
            const bool  hBoost  = harmonyEnabled.load();
            const float effChroma = juce::jlimit (0.0f, 1.0f, hBoost ? (0.35f + pChroma * 0.65f) : pChroma);
            if (effChroma > 0.005f)
            {
                const int curKey   = rootKey.load();
                const int curScale = scaleType.load();
                if (curKey != cachedChromaKey || curScale != cachedChromaScale)
                    updateChromaTuning (curKey, curScale);

                const float fb   = juce::jlimit (0.68f, 0.935f, (hBoost ? 0.80f : 0.72f) + effChroma * 0.16f);
                const float damp = hBoost ? 0.30f : 0.22f;
                float resL = 0.0f, resR = 0.0f;
                for (size_t t = 0; t < chromaBufL.size(); ++t)
                {
                    const size_t bufSz = chromaBufL[t].size();
                    const int dL = juce::jlimit (8, static_cast<int> (bufSz) - 2, chromaDelayL[t]);
                    const int dR = juce::jlimit (8, static_cast<int> (bufSz) - 2, chromaDelayR[t]);

                    const size_t rpL = (chromaIdxL[t] + bufSz - static_cast<size_t> (dL)) % bufSz;
                    const size_t rpR = (chromaIdxR[t] + bufSz - static_cast<size_t> (dR)) % bufSz;
                    const float tapL = chromaBufL[t][rpL];
                    const float tapR = chromaBufR[t][rpR];

                    chromaLpL[t] += damp * (tapL - chromaLpL[t]);
                    chromaLpR[t] += damp * (tapR - chromaLpR[t]);

                    chromaBufL[t][chromaIdxL[t]] = std::tanh (procL * 0.50f + chromaLpL[t] * fb);
                    chromaBufR[t][chromaIdxR[t]] = std::tanh (procR * 0.50f + chromaLpR[t] * fb);
                    if (++chromaIdxL[t] >= bufSz) chromaIdxL[t] = 0;
                    if (++chromaIdxR[t] >= bufSz) chromaIdxR[t] = 0;

                    resL += tapL;
                    resR += tapR;
                }
                const float norm = hBoost ? 0.26f : 0.20f;
                resL *= norm;
                resR *= norm;
                const float wetC = effChroma * (hBoost ? 0.92f : 0.72f);
                procL = procL * (1.0f - effChroma * 0.36f) + resL * wetC;
                procR = procR * (1.0f - effChroma * 0.36f) + resR * wetC;
            }

            // -----------------------------------------------------------------
            // D) BLOOM + SHIMMER + DIFFUSION DELAY + 6-COMB REVERB
            // -----------------------------------------------------------------
            float wetL = procL;
            float wetR = procR;

            if (doSpace)
            {
                shimmerBuffer.setSample (0, shimmerWritePos, procL * 0.6f);
                shimmerBuffer.setSample (1, shimmerWritePos, procR * 0.6f);
                if (++shimmerWritePos >= shimmerLen) shimmerWritePos = 0;

                const double shimInc = 1.0 / (0.14 * currentSampleRate);
                shimmerPhaseA += shimInc; if (shimmerPhaseA >= 1.0) shimmerPhaseA -= 1.0;
                shimmerPhaseB += shimInc; if (shimmerPhaseB >= 1.0) shimmerPhaseB -= 1.0;
                const float swA = 0.5f - 0.5f * static_cast<float> (std::cos (shimmerPhaseA * juce::MathConstants<double>::twoPi));
                const float swB = 0.5f - 0.5f * static_cast<float> (std::cos (shimmerPhaseB * juce::MathConstants<double>::twoPi));

                auto readShim = [&] (int ch, double phase)
                {
                    double rp = static_cast<double> (shimmerWritePos) - (1.0 - phase) * shimmerLen * 0.45;
                    while (rp < 0.0) rp += shimmerLen;
                    const int i0 = juce::jlimit (0, shimmerLen - 1, static_cast<int> (rp));
                    const int i1 = (i0 + 1) % shimmerLen;
                    const float f = static_cast<float> (rp - i0);
                    return shimmerBuffer.getSample (ch, i0) * (1.0f - f) + shimmerBuffer.getSample (ch, i1) * f;
                };

                const float shimL = (readShim (0, shimmerPhaseA) * swA + readShim (0, shimmerPhaseB) * swB) * shimAmt;
                const float shimR = (readShim (1, shimmerPhaseA) * swA + readShim (1, shimmerPhaseB) * swB) * shimAmt;

                // Ableton Echo/Delay: wobble-modulated fractional delay read + feedback darkening filter
                const double wobbleSamp = (doMotion ? (static_cast<double> (lfo) * pMotion * 0.0042 * currentSampleRate) : 0.0);
                double dReadF = static_cast<double> (delayWritePos) - static_cast<double> (delaySamples) + wobbleSamp;
                while (dReadF < 0.0)         dReadF += delayLen;
                while (dReadF >= delayLen)   dReadF -= delayLen;
                const int dI0 = juce::jlimit (0, delayLen - 1, static_cast<int> (dReadF));
                const int dI1 = (dI0 + 1) % delayLen;
                const float dFrac = static_cast<float> (dReadF - dI0);
                const float delL = delayBuffer.getSample (0, dI0) * (1.0f - dFrac) + delayBuffer.getSample (0, dI1) * dFrac;
                const float delR = delayBuffer.getSample (1, dI0) * (1.0f - dFrac) + delayBuffer.getSample (1, dI1) * dFrac;

                // Echo feedback LP damping (deep=0 dark warm canyon -> deep=1 bright open shimmer)
                const float echoCoeff = juce::jlimit (0.08f, 0.94f, 0.14f + pDeep * 0.78f);
                echoLpL += echoCoeff * (((delayMode == 1) ? delR : delL) - echoLpL);
                echoLpR += echoCoeff * (((delayMode == 1) ? delL : delR) - echoLpR);

                delayBuffer.setSample (0, delayWritePos, std::tanh ((procL + shimR * 0.40f) + echoLpL * delayFb));
                delayBuffer.setSample (1, delayWritePos, std::tanh ((procR + shimL * 0.40f) + echoLpR * delayFb));
                if (++delayWritePos >= delayLen) delayWritePos = 0;

                // Ableton Reverb observed: PreDelay; use as a small pre-delay tap for reverb feed (clean-room)
                int pdRead = delayWritePos - preDelaySamp;
                if (pdRead < 0) pdRead += delayLen;
                const float pdL = (preDelaySamp > 0) ? delayBuffer.getSample (0, pdRead) : procL;
                const float pdR = (preDelaySamp > 0) ? delayBuffer.getSample (1, pdRead) : procR;

                const float revInL = (pdL + delL * 0.45f + shimL * 0.70f) * 0.30f;
                const float revInR = (pdR + delR * 0.45f + shimR * 0.70f) * 0.30f;
                float revL = 0.0f;
                float revR = 0.0f;

                for (size_t c = 0; c < combBuffersL.size(); ++c)
                {
                    const float outCL = combBuffersL[c][combIdxL[c]];
                    combLpL[c] = outCL * (1.0f - reverbDamp) + combLpL[c] * reverbDamp;
                    combBuffersL[c][combIdxL[c]] = revInL + combLpL[c] * reverbRoom;
                    if (++combIdxL[c] >= combBuffersL[c].size()) combIdxL[c] = 0;
                    revL += outCL;

                    const float outCR = combBuffersR[c][combIdxR[c]];
                    combLpR[c] = outCR * (1.0f - reverbDamp) + combLpR[c] * reverbDamp;
                    combBuffersR[c][combIdxR[c]] = revInR + combLpR[c] * reverbRoom;
                    if (++combIdxR[c] >= combBuffersR[c].size()) combIdxR[c] = 0;
                    revR += outCR;
                }
                revL *= 0.22f;
                revR *= 0.22f;

                for (size_t a = 0; a < allpassBuffersL.size(); ++a)
                {
                    const float apL = allpassBuffersL[a][allpassIdxL[a]];
                    const float inAL = revL;
                    revL = -inAL + apL;
                    allpassBuffersL[a][allpassIdxL[a]] = inAL + apL * 0.5f;
                    if (++allpassIdxL[a] >= allpassBuffersL[a].size()) allpassIdxL[a] = 0;

                    const float apR = allpassBuffersR[a][allpassIdxR[a]];
                    const float inAR = revR;
                    revR = -inAR + apR;
                    allpassBuffersR[a][allpassIdxR[a]] = inAR + apR * 0.5f;
                    if (++allpassIdxR[a] >= allpassBuffersR[a].size()) allpassIdxR[a] = 0;
                }

                // Pure ambient bloom: aggressively fades out direct dry attack so wetL/wetR is pure space!
                wetL = procL * (1.0f - pBloom * 0.92f) + (delL * 0.48f + revL * 1.55f) * pBloom;
                wetR = procR * (1.0f - pBloom * 0.92f) + (delR * 0.48f + revR * 1.55f) * pBloom;
            }

            // -----------------------------------------------------------------
            // E) FET / SOLID-STATE / OPTO / VCA COMPRESSOR on the WET bus
            // -----------------------------------------------------------------
            const int cModel = compModel.load();
            const bool isFetLike = (cModel == static_cast<int> (CompModel::FB)
                                 || cModel == static_cast<int> (CompModel::FF1)
                                 || cModel == static_cast<int> (CompModel::FF2));
            const bool isOpto = (cModel == static_cast<int> (CompModel::Opto));

            const float det = juce::jmax (std::abs (wetL), std::abs (wetR));
            const float atkCoeff = isFetLike ? juce::jlimit (0.04f, 0.25f, 0.06f + pComp * 0.14f)
                                 : isOpto    ? 0.008f
                                             : 0.025f;
            const float relFast  = isFetLike ? 0.0045f : 0.0018f;
            const float relSlow  = isOpto    ? 0.00028f : 0.00055f;
            const float relCoeff = (det < compEnv * 0.5f) ? relSlow : relFast;
            compEnv += ((det > compEnv) ? atkCoeff : relCoeff) * (det - compEnv);

            float gr = 1.0f;
            const float thresh = (isFetLike ? 0.20f : 0.26f) + (1.0f - pComp) * 0.50f;
            const float knee   = isOpto ? 0.18f : (0.08f + pComp * 0.08f);
            if (pComp > 0.01f && compEnv > thresh - knee * 0.5f)
            {
                const float ratio = isFetLike ? (2.5f + pComp * 6.0f) : (1.5f + pComp * 4.0f);
                if (compEnv < thresh + knee * 0.5f)
                {
                    const float x = (compEnv - (thresh - knee * 0.5f)) / knee;
                    const float effOver = 1.0f + x * x * (knee * 0.5f / juce::jmax (0.05f, thresh));
                    gr = std::pow (effOver, (1.0f / ratio) - 1.0f);
                }
                else
                {
                    const float over = compEnv / thresh;
                    gr = std::pow (over, (1.0f / ratio) - 1.0f);
                }
                if (gr < maxGr) maxGr = gr;
            }

            const float drive  = 1.0f + pComp * (isFetLike ? 0.36f : 0.14f);
            const float makeup = 1.0f + pComp * (isFetLike ? 0.38f : 0.30f);
            wetL = std::tanh (wetL * gr * drive) * (makeup / drive);
            wetR = std::tanh (wetR * gr * drive) * (makeup / drive);

            // -----------------------------------------------------------------
            // F) INDEPENDENT DRY & WET (Ableton OBufferDryWetGainProcessor pi/2 curve!)
            //    Default: dry=0.0 (ZERO dry bleed!), wet=1.0 (100% pure ambient wet!)
            // -----------------------------------------------------------------
            const float dryGain = (pDryLevel <= 0.001f) ? 0.0f : std::sin (pDryLevel * juce::MathConstants<float>::halfPi);
            const float wetGain = (pWetLevel <= 0.001f) ? 0.0f : std::sin (pWetLevel * juce::MathConstants<float>::halfPi);
            float outL = cleanL * dryGain + wetL * wetGain;
            float outR = cleanR * dryGain + wetR * wetGain;

            buffer.setSample (0, i, outL);
            if (numChannels > 1)
                buffer.setSample (1, i, outR);

            frozenBuffer.setSample (0, freezeWritePos, outL);
            frozenBuffer.setSample (1, freezeWritePos, outR);
            if (++freezeWritePos >= freezeCap) freezeWritePos = 0;
            frozenLength = juce::jmin (freezeCap, frozenLength + 1);
        }

        compReduction.store (1.0f - maxGr);
        transientPulse.store (localTransient);
        if (canPlaySample && sampleLoopLen > 0)
            playheadNorm.store (static_cast<float> (grainVoices[0].startPos / static_cast<double> (sampleLoopLen)));
    }

private:
    // Maps active rootKey (C..B) + scaleType directly to 5 tuned Chroma harmonic color resonators
    // Includes Chroma's Phrygian Dominant ("p-dom") in addition to major/minor/dorian/pent!
    void updateChromaTuning (int root, int scaleIdx) noexcept
    {
        cachedChromaKey   = root;
        cachedChromaScale = scaleIdx;

        static constexpr std::array<int, 5> chromDeg  { 0, 4, 7, 10, 12 };
        static constexpr std::array<int, 5> majorDeg  { 0, 4, 7, 11, 12 };
        static constexpr std::array<int, 5> minorDeg  { 0, 3, 7, 10, 12 };
        static constexpr std::array<int, 5> dorianDeg { 0, 3, 7, 9,  12 };
        static constexpr std::array<int, 5> pentDeg   { 0, 3, 5, 7,  10 };
        static constexpr std::array<int, 5> phrygDeg  { 0, 1, 4, 7,  10 }; // Phrygian Dominant (Chroma p-dom)

        const auto& deg = (scaleIdx == 1) ? majorDeg
                        : (scaleIdx == 2) ? minorDeg
                        : (scaleIdx == 3) ? dorianDeg
                        : (scaleIdx == 4) ? pentDeg
                        : (scaleIdx == 5) ? phrygDeg
                                          : chromDeg;

        const double rootHz = 130.81278265 * std::pow (2.0, static_cast<double> (root) / 12.0);
        for (size_t t = 0; t < chromaDelayL.size(); ++t)
        {
            const double octMul = (t == 0) ? 1.0 : 2.0;
            const double hzL = rootHz * octMul * std::pow (2.0, static_cast<double> (deg[t]) / 12.0);
            const double hzR = hzL * 1.0032;
            chromaDelayL[t] = juce::jmax (16, static_cast<int> (std::round (currentSampleRate / hzL)));
            chromaDelayR[t] = juce::jmax (16, static_cast<int> (std::round (currentSampleRate / hzR)));
        }
    }

    static float computeScalePitchRatio (int degreeOffset, int /*root*/, int scaleIdx) noexcept
    {
        if (scaleIdx == 0 || degreeOffset == 0)
            return 1.0f;

        static constexpr std::array<int, 7> majorScale  { 0, 2, 4, 5, 7, 9, 11 };
        static constexpr std::array<int, 7> minorScale  { 0, 2, 3, 5, 7, 8, 10 };
        static constexpr std::array<int, 7> dorianScale { 0, 2, 3, 5, 7, 9, 10 };
        static constexpr std::array<int, 5> pentScale   { 0, 3, 5, 7, 10 };
        static constexpr std::array<int, 7> phrygScale  { 0, 1, 4, 5, 7, 8, 10 };

        int semis = 0;
        if (scaleIdx == 4)
        {
            const int idx = ((degreeOffset % 5) + 5) % 5;
            const int oct = (degreeOffset >= 0) ? (degreeOffset / 5) : ((degreeOffset - 4) / 5);
            semis = pentScale[static_cast<size_t> (idx)] + oct * 12;
        }
        else
        {
            const auto& sc = (scaleIdx == 1) ? majorScale
                           : (scaleIdx == 3) ? dorianScale
                           : (scaleIdx == 5) ? phrygScale
                                             : minorScale;
            const int idx = ((degreeOffset % 7) + 7) % 7;
            const int oct = (degreeOffset >= 0) ? (degreeOffset / 7) : ((degreeOffset - 6) / 7);
            semis = sc[static_cast<size_t> (idx)] + oct * 12;
        }

        return std::pow (2.0f, static_cast<float> (juce::jlimit (-12, 12, semis)) / 12.0f);
    }

    // Noticeable, musical randomization across granular slicer + space + macros
    void generateNoticeableRecipe (int slot, uint32_t seed)
    {
        std::mt19937 rng (seed);
        std::uniform_real_distribution<float> u01 (0.0f, 1.0f);
        static constexpr std::array<int, 7> musicalOffsets { -7, -5, 0, 4, 5, 7, 12 };

        VariationRecipe r;
        r.seed = seed;
        r.dream          = 0.38f + u01 (rng) * 0.50f;
        r.grain          = 0.30f + u01 (rng) * 0.58f;
        r.bloom          = 0.42f + u01 (rng) * 0.48f;
        r.motion         = 0.18f + u01 (rng) * 0.62f;
        r.deep           = 0.32f + u01 (rng) * 0.58f;
        r.grainOffset    = u01 (rng) * 0.80f;
        r.grainLengthMs  = 65.0f + u01 (rng) * 580.0f;
        r.grainSpray     = 0.12f + u01 (rng) * 0.72f;
        r.grainPanSpread = 0.35f + u01 (rng) * 0.65f;
        r.reverseChance  = u01 (rng) * 0.65f;
        r.scaleDegreeOffset = musicalOffsets[static_cast<size_t> (rng() % musicalOffsets.size())];
        r.shimmerAmount  = 0.25f + u01 (rng) * 0.55f;
        r.delayFeedback  = 0.28f + u01 (rng) * 0.42f;
        r.reverbRoom     = 0.68f + u01 (rng) * 0.24f;
        r.delayDivIndex  = static_cast<int> (rng() % 5);
        // Ableton-informed (observed): Reverb PreDelay, Delay ping-pong/filter
        r.reverbPreDelayMs = 5.0f + u01 (rng) * 45.0f;          // 5..50 ms
        r.reverbDiffusion  = 0.55f + u01 (rng) * 0.45f;         // 0.55..1.0
        r.delayMode        = (rng() % 4 == 0) ? 1 : 0;          // ~25% ping-pong
        r.delayFilter      = 0.15f + u01 (rng) * 0.65f;         // feedback tone

        // Auto-randomized warp recipe: every randomization gives the incoming
        // sample a distinct, musically bounded time/pitch transformation.
        static constexpr std::array<int, 5> warpModes {
            static_cast<int> (WarpMode::Beats),
            static_cast<int> (WarpMode::Tones),
            static_cast<int> (WarpMode::Texture),
            static_cast<int> (WarpMode::ComplexPro),
            static_cast<int> (WarpMode::Reverse)
        };
        static constexpr std::array<float, 8> musicalRatios {
            0.75f, 0.80f, 0.875f, 1.0f, 1.125f, 1.25f, 1.333f, 1.5f
        };
        r.warpMode         = warpModes[static_cast<size_t> (rng() % warpModes.size())];
        r.warpAmount       = 0.45f + u01 (rng) * 0.50f;
        r.warpRatio        = musicalRatios[static_cast<size_t> (rng() % musicalRatios.size())]
                             + (u01 (rng) - 0.5f) * 0.06f;
        r.warpMarkerCount  = 3 + static_cast<int> (rng() % 5);       // 3..7 markers
        r.warpMarkerJitter = 0.08f + u01 (rng) * 0.24f;
        r.warpReverseProb  = 0.10f + u01 (rng) * 0.55f;
        r.warpSeed         = seed ^ 0xA4AA5EEDu;

        // Auto-randomized compressor model + Redux (downsample/bit-reduce) recipe.
        // Live Compressor2 Model options (REA-extracted): VCA=0, Opto=1, FB=2, FF1=3, FF2=4.
        // FB/FF1/FF2 are the fast FET-like circuit choices; randomize among them for grit.
        static constexpr std::array<int, 5> compModels {
            static_cast<int> (CompModel::VCA),
            static_cast<int> (CompModel::Opto),
            static_cast<int> (CompModel::FB),
            static_cast<int> (CompModel::FF1),
            static_cast<int> (CompModel::FF2)
        };
        r.compModel   = compModels[static_cast<size_t> (rng() % compModels.size())];
        // Bias toward FET-like models (FB/FF1/FF2) for 60% of recipes
        if (u01 (rng) < 0.60f)
            r.compModel = compModels[2 + static_cast<size_t> (rng() % 3)]; // FB/FF1/FF2

        // Redux2: SampleRate (downsample), BitDepth (quantization), QuantizerShape, Jitter
        r.reduxSampleRate = 0.25f + u01 (rng) * 0.75f;   // 0.25..1.0 downsample factor
        r.reduxBitDepth   = 1  + static_cast<int> (rng() % 16);  // 1..16 bits
        r.reduxShape      = u01 (rng);                          // 0..1 quantizer shape
        r.reduxJitter     = u01 (rng) * 0.40f;                  // 0..0.4 clock jitter

        variations[static_cast<size_t> (slot)] = r;
    }

    void applyVariation (int slot, bool updateParams)
    {
        const auto& r = variations[static_cast<size_t> (slot)];
        activeScaleOffset.store (r.scaleDegreeOffset);
        activeShimmerAmt.store (r.shimmerAmount);
        activeDelayFb.store (r.delayFeedback);
        activeReverbRoom.store (r.reverbRoom);
        activeDelayDiv.store (r.delayDivIndex);
        activeReverbPreDelayMs.store (r.reverbPreDelayMs);
        activeReverbDiffusion.store (r.reverbDiffusion);
        activeDelayMode.store (r.delayMode);
        activeDelayFilter.store (r.delayFilter);
        activeWarpMode.store (r.warpMode);
        activeWarpAmount.store (r.warpAmount);
        activeWarpRatio.store (r.warpRatio);
        activeWarpMarkerCount.store (r.warpMarkerCount);
        activeWarpMarkerJitter.store (r.warpMarkerJitter);
        activeWarpReverseProb.store (r.warpReverseProb);
        activeWarpSeed.store (r.warpSeed);

        if (updateParams)
        {
            dream.store (r.dream);
            grain.store (r.grain);
            bloom.store (r.bloom);
            motion.store (r.motion);
            deep.store (r.deep);
            grainOffset.store (r.grainOffset);
            grainLengthMs.store (r.grainLengthMs);
            grainSpray.store (r.grainSpray);
            grainPanSpread.store (r.grainPanSpread);
            reverseChance.store (r.reverseChance);
            compModel.store (r.compModel);
            reduxSampleRate.store (r.reduxSampleRate);
            reduxBitDepth.store (r.reduxBitDepth);
            reduxShape.store (r.reduxShape);
            reduxJitter.store (r.reduxJitter);
        }
        renderWarpedSample();
        warpDirty.store (false);
    }

    // -----------------------------------------------------------------
    // WARP DSP: radix-2 FFT + phase vocoder (REA-extracted algorithm)
    // -----------------------------------------------------------------
    static void warpFft (float* re, float* im, int n, bool inverse) noexcept
    {
        for (int i = 1, j = 0; i < n; ++i)
        {
            int bit = n >> 1;
            while (j & bit) { j ^= bit; bit >>= 1; }
            j ^= bit;
            if (i < j)
            {
                std::swap (re[i], re[j]);
                std::swap (im[i], im[j]);
            }
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const double ang = ((inverse ? 2.0 : -2.0) * juce::MathConstants<double>::pi) / static_cast<double> (len);
            const float wr = static_cast<float> (std::cos (ang));
            const float wi = static_cast<float> (std::sin (ang));
            for (int i = 0; i < n; i += len)
            {
                float cr = 1.0f, ci = 0.0f;
                for (int k = 0; k < len / 2; ++k)
                {
                    const float ur = re[i + k], ui = im[i + k];
                    const float vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci;
                    const float vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
                    re[i + k] = ur + vr;              im[i + k] = ui + vi;
                    re[i + k + len / 2] = ur - vr;    im[i + k + len / 2] = ui - vi;
                    const float ncr = cr * wr - ci * wi;
                    ci = cr * wi + ci * wr;
                    cr = ncr;
                }
            }
        }
        if (inverse)
        {
            const float invN = 1.0f / static_cast<float> (n);
            for (int i = 0; i < n; ++i) { re[i] *= invN; im[i] *= invN; }
        }
    }

    static float warpPrincarg (float phase) noexcept
    {
        return phase - juce::MathConstants<float>::twoPi *
            std::round (phase / juce::MathConstants<float>::twoPi);
    }

    /** Phase-vocoder stretch: fixed synthesis hop, variable analysis hop,
        true-frequency phase propagation + Hann overlap-add. */
    static std::vector<float> warpStretchPhaseVocoder (const float* in, int inLen, float ratio,
                                                       int fftSize, int synthHop,
                                                       std::vector<float>& hann) noexcept
    {
        const float r = juce::jlimit (0.5f, 2.0f, ratio);
        const int analysisHop = juce::jmax (1, static_cast<int> (std::round (synthHop / r)));
        const float actualRatio = static_cast<float> (synthHop) / static_cast<float> (analysisHop);
        const int halfBins = fftSize / 2;
        const int frameCount = juce::jmax (1, static_cast<int> (std::ceil (static_cast<double> (inLen + fftSize) / analysisHop)) + 1);
        const int outAlloc = static_cast<int> (std::ceil (inLen * actualRatio)) + fftSize;
        std::vector<float> out (static_cast<size_t> (juce::jmax (1, outAlloc)), 0.0f);
        std::vector<float> wsum (out.size(), 0.0f);
        std::vector<float> re (static_cast<size_t> (fftSize)), im (static_cast<size_t> (fftSize));
        std::vector<float> prevPhase (static_cast<size_t> (halfBins + 1), 0.0f);
        std::vector<float> synthPhase (static_cast<size_t> (halfBins + 1), 0.0f);

        for (int m = 0; m < frameCount; ++m)
        {
            const int inOffset = m * analysisHop;
            for (int i = 0; i < fftSize; ++i)
            {
                const int j = inOffset + i;
                re[static_cast<size_t> (i)] = (j < inLen ? in[j] : 0.0f) * hann[static_cast<size_t> (i)];
                im[static_cast<size_t> (i)] = 0.0f;
            }
            warpFft (re.data(), im.data(), fftSize, false);

            for (int k = 0; k <= halfBins; ++k)
            {
                const float rk = re[static_cast<size_t> (k)];
                const float ik = im[static_cast<size_t> (k)];
                const float mag = std::hypot (rk, ik);
                const float phi = std::atan2 (ik, rk);
                const float binFreq = juce::MathConstants<float>::twoPi * static_cast<float> (k) / static_cast<float> (fftSize);
                float psi;
                if (m == 0)
                    psi = phi;
                else
                {
                    const float delta = warpPrincarg (phi - prevPhase[static_cast<size_t> (k)] - binFreq * static_cast<float> (analysisHop));
                    const float trueFreq = binFreq + delta / static_cast<float> (analysisHop);
                    psi = synthPhase[static_cast<size_t> (k)] + trueFreq * static_cast<float> (synthHop);
                }
                prevPhase[static_cast<size_t> (k)] = phi;
                synthPhase[static_cast<size_t> (k)] = psi;

                re[static_cast<size_t> (k)] = mag * std::cos (psi);
                im[static_cast<size_t> (k)] = (k == 0 || k == halfBins) ? 0.0f : mag * std::sin (psi);
                if (k > 0 && k < halfBins)
                {
                    re[static_cast<size_t> (fftSize - k)] = re[static_cast<size_t> (k)];
                    im[static_cast<size_t> (fftSize - k)] = -im[static_cast<size_t> (k)];
                }
            }
            warpFft (re.data(), im.data(), fftSize, true);

            const int outOffset = m * synthHop;
            for (int i = 0; i < fftSize; ++i)
            {
                const int j = outOffset + i;
                if (j < static_cast<int> (out.size()))
                {
                    out[static_cast<size_t> (j)] += re[static_cast<size_t> (i)] * hann[static_cast<size_t> (i)];
                    wsum[static_cast<size_t> (j)] += hann[static_cast<size_t> (i)] * hann[static_cast<size_t> (i)];
                }
            }
        }
        const int trimmed = juce::jmax (1, static_cast<int> (std::round (inLen * actualRatio)));
        out.resize (static_cast<size_t> (trimmed));
        for (int i = 0; i < trimmed; ++i)
            if (wsum[static_cast<size_t> (i)] > 1e-9f)
                out[static_cast<size_t> (i)] /= wsum[static_cast<size_t> (i)];
        return out;
    }

    /** Time-domain marker stretch (linear read-rate warp, optional reverse / flux). */
    static std::vector<float> warpStretchLinear (const float* in, int inLen, float ratio,
                                                 bool reverse, float flux, uint32_t& rngStateIn) noexcept
    {
        const float r = juce::jlimit (0.5f, 2.0f, ratio);
        const int outLen = juce::jmax (1, static_cast<int> (std::round (inLen * r)));
        std::vector<float> out (static_cast<size_t> (outLen), 0.0f);
        float pos = reverse ? static_cast<float> (inLen - 1) : 0.0f;
        const float dir = reverse ? -1.0f : 1.0f;
        for (int i = 0; i < outLen; ++i)
        {
            const int i0 = juce::jlimit (0, inLen - 1, static_cast<int> (pos));
            const int i1 = juce::jlimit (0, inLen - 1, i0 + (reverse ? -1 : 1));
            const float f = pos - static_cast<float> (i0);
            out[static_cast<size_t> (i)] = in[i0] * (1.0f - f) + in[i1] * f;
            rngStateIn = rngStateIn * 1664525u + 1013904223u;
            const float jitter = flux * (static_cast<float> ((rngStateIn >> 8) & 0x00FFFFFFu) / 16777216.0f - 0.5f);
            pos += dir * (1.0f / r) * (1.0f + jitter);
            if (pos < 0.0f) pos += static_cast<float> (inLen);
            if (pos >= static_cast<float> (inLen)) pos -= static_cast<float> (inLen);
        }
        return out;
    }

    void renderWarpedSample()
    {
        const juce::SpinLock::ScopedTryLockType lock (sampleLock);
        if (! lock.isLocked())
            return;

        const int srcLen = loadedSampleLength.load();
        const int mode = activeWarpMode.load();
        const float amount = activeWarpAmount.load();
        if (srcLen < 512 || mode == static_cast<int> (WarpMode::Off) || amount <= 0.001f)
        {
            warpedSampleBuffer.clear();
            warpedSampleLength.store (0);
            warpReady.store (false);
            return;
        }

        std::mt19937 rng (activeWarpSeed.load());
        std::uniform_real_distribution<float> u01 (0.0f, 1.0f);
        const int count = juce::jlimit (3, 7, activeWarpMarkerCount.load());
        const float jitter = activeWarpMarkerJitter.load();
        std::vector<double> bounds;
        bounds.push_back (0.0);
        for (int i = 1; i < count; ++i)
        {
            const double base = static_cast<double> (i) / static_cast<double> (count);
            bounds.push_back (juce::jlimit (0.02, 0.98, base + (u01 (rng) - 0.5) * 2.0 * static_cast<double> (jitter) / static_cast<double> (count)));
        }
        bounds.push_back (1.0);
        for (size_t i = 1; i < bounds.size(); ++i)
            if (bounds[i] <= bounds[i - 1]) bounds[i] = bounds[i - 1] + 0.01;
        bounds.back() = 1.0;

        const bool usePV = (mode == static_cast<int> (WarpMode::Tones) ||
                            mode == static_cast<int> (WarpMode::ComplexPro));
        const int fftSize = (mode == static_cast<int> (WarpMode::Tones)) ? 2048 : 1024;
        const int synthHop = fftSize / 4;
        std::vector<float> hann (static_cast<size_t> (fftSize));
        for (int i = 0; i < fftSize; ++i)
            hann[static_cast<size_t> (i)] = 0.5f - 0.5f * static_cast<float> (std::cos (juce::MathConstants<double>::twoPi * i / fftSize));

        const float globalRatio = 1.0f + (activeWarpRatio.load() - 1.0f) * amount;
        const float revProb = activeWarpReverseProb.load() * amount;
        const float flux = (mode == static_cast<int> (WarpMode::Texture)) ? 0.18f * amount : 0.0f;

        std::vector<float> renderedL, renderedR;
        renderedL.reserve (static_cast<size_t> (srcLen) * 2);
        renderedR.reserve (static_cast<size_t> (srcLen) * 2);
        std::vector<float> segSrcL, segSrcR;
        const int fade = 96;
        const float* baseL = sampleBuffer.getReadPointer (0);
        const float* baseR = sampleBuffer.getReadPointer (1);

        for (size_t s = 0; s + 1 < bounds.size(); ++s)
        {
            const int a = juce::jlimit (0, srcLen - 2, static_cast<int> (std::round (bounds[s] * srcLen)));
            const int b = juce::jlimit (a + 64, srcLen, static_cast<int> (std::round (bounds[s + 1] * srcLen)));
            const int segLen = b - a;
            const float segRatio = juce::jlimit (0.5f, 2.0f,
                globalRatio * (1.0f + (u01 (rng) - 0.5f) * 2.0f * jitter));
            const bool reverse = (u01 (rng) < revProb);

            segSrcL.assign (baseL + a, baseL + b);
            segSrcR.assign (baseR + a, baseR + b);
            std::vector<float> warpedSegL, warpedSegR;
            if (usePV)
            {
                warpedSegL = warpStretchPhaseVocoder (segSrcL.data(), segLen, segRatio, fftSize, synthHop, hann);
                warpedSegR = warpStretchPhaseVocoder (segSrcR.data(), segLen, segRatio, fftSize, synthHop, hann);
            }
            else
            {
                warpedSegL = warpStretchLinear (segSrcL.data(), segLen, segRatio, reverse, flux, rngState);
                warpedSegR = warpStretchLinear (segSrcR.data(), segLen, segRatio, reverse, flux, rngState);
            }
            const int n = juce::jmin (static_cast<int> (warpedSegL.size()), static_cast<int> (warpedSegR.size()));

            // Equal-power seam crossfade to keep marker boundaries click-free
            if (! renderedL.empty() && fade > 1)
            {
                const int xf = juce::jmin (fade, static_cast<int> (renderedL.size()), n);
                for (int k = 0; k < xf; ++k)
                {
                    const float t = static_cast<float> (k) / static_cast<float> (xf);
                    const float gOut = std::cos (t * juce::MathConstants<float>::halfPi);
                    const float gIn  = std::sin (t * juce::MathConstants<float>::halfPi);
                    renderedL[renderedL.size() - static_cast<size_t> (xf) + static_cast<size_t> (k)] *= gOut;
                    renderedR[renderedR.size() - static_cast<size_t> (xf) + static_cast<size_t> (k)] *= gOut;
                    warpedSegL[static_cast<size_t> (k)] *= gIn;
                    warpedSegR[static_cast<size_t> (k)] *= gIn;
                }
            }
            renderedL.insert (renderedL.end(), warpedSegL.begin(), warpedSegL.begin() + n);
            renderedR.insert (renderedR.end(), warpedSegR.begin(), warpedSegR.begin() + n);
        }

        const int cap = warpedSampleBuffer.getNumSamples();
        const int outLen = juce::jlimit (0, cap, static_cast<int> (renderedL.size()));
        warpedSampleBuffer.clear();
        if (outLen > 0)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                float* dst = warpedSampleBuffer.getWritePointer (ch);
                const auto& src = (ch == 0) ? renderedL : renderedR;
                for (int i = 0; i < outLen; ++i) dst[i] = src[static_cast<size_t> (i)];
            }
        }
        warpedSampleLength.store (outLen);
        warpReady.store (outLen > 64);
    }

    float fastRand01() noexcept
    {
        rngState = rngState * 1664525u + 1013904223u;
        return static_cast<float> ((rngState >> 8) & 0x00FFFFFFu) / 16777216.0f;
    }

    juce::AudioFormatManager formatManager;
    double currentSampleRate { 48000.0 };

    mutable juce::SpinLock sampleLock;
    juce::AudioBuffer<float> sampleBuffer;
    juce::AudioBuffer<float> warpedSampleBuffer;
    std::atomic<int> warpedSampleLength { 0 };
    std::atomic<bool> warpReady { false };
    std::atomic<bool> warpDirty { false };
    std::array<float, 120> waveformPeaks {};
    juce::String loadedFileName;
    std::atomic<int> loadedSampleLength { 0 };
    std::atomic<bool> hasSampleLoaded { false };

    std::array<GrainVoice, 4> grainVoices {};
    double linearReadPos { 0.0 };

    juce::AudioBuffer<float> shimmerBuffer;
    int shimmerWritePos { 0 };
    double shimmerPhaseA { 0.0 }, shimmerPhaseB { 0.5 };

    juce::AudioBuffer<float> frozenBuffer;
    int freezeWritePos { 0 }, freezeReadPos { 0 }, frozenLength { 0 };

    juce::AudioBuffer<float> delayBuffer;
    int delayWritePos { 0 };

    juce::AudioBuffer<float> chorusBuffer;
    int chorusWritePos { 0 };

    std::array<std::vector<float>, 6> combBuffersL, combBuffersR;
    std::array<size_t, 6> combIdxL {}, combIdxR {};
    std::array<float, 6> combLpL {}, combLpR {};

    std::array<std::vector<float>, 3> allpassBuffersL, allpassBuffersR;
    std::array<size_t, 3> allpassIdxL {}, allpassIdxR {};

    double lfoPhase { 0.0 }, chorusPhase { 0.0 };
    float toneLpL { 0.0f }, toneLpR { 0.0f };
    float compEnv { 0.0f };
    float fastEnv { 0.0f }, slowEnv { 0.0f };
    uint32_t rngState { 0xA4A41337u };

    std::array<VariationRecipe, 4> variations {};
    std::atomic<int> activeSlot { 0 };

    std::atomic<int> activeScaleOffset { 0 };
    std::atomic<int> activeDelayDiv { 2 };
    std::atomic<float> activeShimmerAmt { 0.45f };
    std::atomic<float> activeDelayFb { 0.52f };
    std::atomic<float> activeReverbRoom { 0.86f };
    std::atomic<float> activeReverbPreDelayMs { 0.0f };
    std::atomic<float> activeReverbDiffusion  { 1.0f };
    std::atomic<int>   activeDelayMode        { 1 }; // 1=ping-pong preserves prior behavior
    std::atomic<float> activeDelayFilter      { 0.35f };

    std::atomic<bool> warpEnabled        { true };
    std::atomic<int>  activeWarpMode     { static_cast<int> (WarpMode::ComplexPro) };
    std::atomic<float> activeWarpAmount  { 0.65f };
    std::atomic<float> activeWarpRatio   { 1.0f };
    std::atomic<int>  activeWarpMarkerCount  { 4 };
    std::atomic<float> activeWarpMarkerJitter { 0.18f };
    std::atomic<float> activeWarpReverseProb  { 0.25f };
    std::atomic<uint32_t> activeWarpSeed { 0xA4AAu };

    std::atomic<float> dream   { 0.62f };
    std::atomic<float> grain   { 0.55f };
    std::atomic<float> bloom   { 0.68f };
    std::atomic<float> motion  { 0.42f };
    std::atomic<float> deep    { 0.64f };
    std::atomic<float> timeSec { 14.0f };

    std::atomic<float> grainOffset    { 0.15f };
    std::atomic<float> grainLengthMs  { 260.0f };
    std::atomic<float> grainSpray     { 0.35f };
    std::atomic<float> grainPanSpread { 0.72f };
    std::atomic<float> reverseChance  { 0.30f };

    std::atomic<float> dryWet     { 1.0f };
    std::atomic<float> dryLevel   { 0.0f }; // default: ZERO dry signal bleed!
    std::atomic<float> wetLevel   { 1.0f }; // default: 100% pure ambient wet!
    std::atomic<float> compAmount { 0.45f };
    std::atomic<int>   compModel  { static_cast<int> (CompModel::VCA) };
    std::atomic<float> reduxSampleRate { 1.0f };
    std::atomic<int>   reduxBitDepth   { 16 };
    std::atomic<float> reduxShape      { 1.0f };
    std::atomic<float> reduxJitter     { 0.0f };
    std::atomic<float> chromaAmount    { 0.42f };
    std::atomic<bool>  harmonyEnabled  { false };
    std::array<std::vector<float>, 5> chromaBufL, chromaBufR;
    std::array<size_t, 5> chromaIdxL {}, chromaIdxR {};
    std::array<float, 5> chromaLpL {}, chromaLpR {};
    std::array<int, 5> chromaDelayL { 320, 250, 210, 180, 160 };
    std::array<int, 5> chromaDelayR { 321, 251, 211, 181, 161 };
    int cachedChromaKey { -1 };
    int cachedChromaScale { -1 };
    float echoLpL { 0.0f }, echoLpR { 0.0f };
    float reduxPreL { 0.0f }, reduxPreR { 0.0f };
    float reduxHoldL { 0.0f }, reduxHoldR { 0.0f };
    float reduxPostL { 0.0f }, reduxPostR { 0.0f };
    float reduxPhase { 0.0f };
    std::atomic<bool> samplePlaying { true };
    std::atomic<bool> sampleSolo    { false };
    std::atomic<bool> bypassed      { false };
    std::atomic<float> sampleGain   { 1.0f };

    std::atomic<bool> enableGranular { true };
    std::atomic<bool> enableShimmer  { true };
    std::atomic<bool> enableSpace    { true };
    std::atomic<bool> enableMotion   { true };
    std::atomic<int> rhythmMode      { 2 };
    std::atomic<int> rootKey         { 0 };
    std::atomic<int> scaleType       { 2 };
    std::atomic<int> directionMood   { 4 };
    std::atomic<bool> isFrozen       { false };
    std::atomic<float> hostBpm       { 120.0f };
    std::atomic<int> currentMood     { 0 };
    std::atomic<float> lastRms       { 0.0f };
    std::atomic<float> transientPulse { 0.0f };
    std::atomic<float> compReduction { 0.0f };
    std::atomic<float> playheadNorm  { 0.0f };
};
