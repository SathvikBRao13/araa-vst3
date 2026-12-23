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
    };

    ARAA_VST3_Backend()
    {
        formatManager.registerBasicFormats();
        for (int i = 0; i < 4; ++i)
            generateNoticeableRecipe (i, static_cast<uint32_t> (104729u * (i + 1) + 7919u));
        applyVariation (0, false);

        for (size_t v = 0; v < grainVoices.size(); ++v)
        {
            grainVoices[v].phase = static_cast<double> (v) * 0.25;
            grainVoices[v].pan = (v % 2 == 0) ? -0.5f : 0.5f;
        }
    }

    void prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 0.0) ? sampleRate : 48000.0;

        sampleBuffer.setSize (2, static_cast<int> (currentSampleRate * 30.0), false, true, true);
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
        return true;
    }

    void clearSample()
    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        sampleBuffer.clear();
        waveformPeaks.fill (0.0f);
        loadedFileName.clear();
        loadedSampleLength.store (0);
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
    void setCompAmount (float v)   { compAmount.store (juce::jlimit (0.0f, 1.0f, v)); }
    void setSamplePlaying (bool p) { samplePlaying.store (p); }
    void setSampleSolo (bool s)    { sampleSolo.store (s); }
    void setSampleGain (float g)   { sampleGain.store (juce::jlimit (0.0f, 2.5f, g)); }

    float getDryWet() const noexcept      { return dryWet.load(); }
    float getCompAmount() const noexcept  { return compAmount.load(); }
    bool isSamplePlaying() const noexcept { return samplePlaying.load(); }
    bool getSampleSolo() const noexcept   { return sampleSolo.load(); }
    float getSampleGain() const noexcept  { return sampleGain.load(); }

    // Engine toggles & musicality
    void setGranularEnabled (bool b) { enableGranular.store (b); }
    void setShimmerEnabled (bool b)  { enableShimmer.store (b); }
    void setSpaceEnabled (bool b)    { enableSpace.store (b); }
    void setMotionEnabled (bool b)   { enableMotion.store (b); }
    void setRhythmMode (int m)       { rhythmMode.store (juce::jlimit (0, 2, m)); }
    void setRootKey (int k)          { rootKey.store (juce::jlimit (0, 11, k)); }
    void setScaleType (int s)        { scaleType.store (juce::jlimit (0, 4, s)); }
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
        const float pDryWet  = dryWet.load();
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
        const float reverbRoom = juce::jlimit (0.42f, 0.94f, activeReverbRoom.load() * (0.55f + pBloom * 0.45f));
        const float reverbDamp = juce::jlimit (0.14f, 0.75f, 0.70f - pDeep * 0.48f);
        const float shimAmt    = doShimmer ? (activeShimmerAmt.load() * (0.25f + pDream * 0.75f) * pBloom) : 0.0f;

        const double lfoInc    = (0.09 + pMotion * 0.65) / currentSampleRate;
        const double chorusInc = (0.32 + pMotion * 0.75) / currentSampleRate;
        const float toneCoeff  = juce::jlimit (0.035f, 0.96f, 0.04f + pDeep * pDeep * 0.92f);

        const juce::SpinLock::ScopedTryLockType lock (sampleLock);
        const bool canPlaySample = lock.isLocked() && loadedSampleLength.load() > 64 && isPlaying;
        const int sampleLoopLen = canPlaySample
                                      ? juce::jlimit (64, sampleBuffer.getNumSamples(),
                                          juce::jmin (loadedSampleLength.load(),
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
                drySampL = (sampleBuffer.getSample (0, li0) * (1.0f - lf) + sampleBuffer.getSample (0, li1) * lf) * sGain;
                drySampR = (sampleBuffer.getSample (1, li0) * (1.0f - lf) + sampleBuffer.getSample (1, li1) * lf) * sGain;

                // Multi-voice granular slicer
                if (doGrain)
                {
                    const double baseGrainSamples = juce::jlimit (
                        currentSampleRate * 0.035,
                        currentSampleRate * 0.90,
                        (gLenMs * 0.001) * currentSampleRate * (1.0 - pGrain * 0.35 + (pTime / 30.0) * 0.45));

                    for (size_t v = 0; v < grainVoices.size(); ++v)
                    {
                        auto& gv = grainVoices[v];
                        gv.phase += 1.0 / juce::jmax (256.0, gv.lengthSamples);
                        if (gv.phase >= 1.0)
                        {
                            gv.phase -= 1.0;
                            const double scatter = (fastRand01() - 0.5) * static_cast<double> (sampleLoopLen) * gSpray * 0.75;
                            gv.startPos = static_cast<double> (sampleLoopLen) * gOffset + scatter;
                            while (gv.startPos < 0.0)            gv.startPos += sampleLoopLen;
                            while (gv.startPos >= sampleLoopLen) gv.startPos -= sampleLoopLen;

                            gv.lengthSamples = baseGrainSamples * (0.75 + fastRand01() * 0.55);
                            gv.dir = (fastRand01() < revProb) ? -1.0 : 1.0;
                            gv.pan = (fastRand01() * 2.0f - 1.0f) * gSpread;
                            // Voice 0 stays anchored at 1.0x; others get subtle harmonic scale ratios
                            gv.pitch = (v == 0) ? 1.0f : (v == 3 ? scalePitch : (1.0f + (scalePitch - 1.0f) * 0.5f));
                        }

                        double pos = gv.startPos + gv.dir * gv.phase * gv.lengthSamples * gv.pitch;
                        while (pos < 0.0)            pos += sampleLoopLen;
                        while (pos >= sampleLoopLen) pos -= sampleLoopLen;

                        const int i0 = juce::jlimit (0, sampleLoopLen - 1, static_cast<int> (pos));
                        const int i1 = (i0 + 1) % sampleLoopLen;
                        const float f = static_cast<float> (pos - i0);
                        const float sL = sampleBuffer.getSample (0, i0) * (1.0f - f) + sampleBuffer.getSample (0, i1) * f;
                        const float sR = sampleBuffer.getSample (1, i0) * (1.0f - f) + sampleBuffer.getSample (1, i1) * f;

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

            const float grainMix = doGrain ? (0.20f + pGrain * 0.80f) : 0.0f;
            float procL = isSolo
                              ? (drySampL * (1.0f - grainMix) + granL * grainMix)
                              : (inL * (1.0f - pDream * 0.35f) + (drySampL * (1.0f - grainMix) + granL * grainMix) * (0.45f + pDream * 0.55f));
            float procR = isSolo
                              ? (drySampR * (1.0f - grainMix) + granR * grainMix)
                              : (inR * (1.0f - pDream * 0.35f) + (drySampR * (1.0f - grainMix) + granR * grainMix) * (0.45f + pDream * 0.55f));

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

                int dRead = delayWritePos - delaySamples;
                if (dRead < 0) dRead += delayLen;
                const float delL = delayBuffer.getSample (0, dRead);
                const float delR = delayBuffer.getSample (1, dRead);

                delayBuffer.setSample (0, delayWritePos, std::tanh ((procL + shimR * 0.40f) + delR * delayFb));
                delayBuffer.setSample (1, delayWritePos, std::tanh ((procR + shimL * 0.40f) + delL * delayFb));
                if (++delayWritePos >= delayLen) delayWritePos = 0;

                const float revInL = (procL + delL * 0.45f + shimL * 0.70f) * 0.30f;
                const float revInR = (procR + delR * 0.45f + shimR * 0.70f) * 0.30f;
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

                wetL = procL * (1.0f - pBloom * 0.30f) + (delL * 0.42f + revL * 1.45f) * pBloom;
                wetR = procR * (1.0f - pBloom * 0.30f) + (delR * 0.42f + revR * 1.45f) * pBloom;
            }

            // -----------------------------------------------------------------
            // E) GLOBAL DRY / WET BLEND (smart curve keeps FX alive!)
            // -----------------------------------------------------------------
            float outL = cleanL * (1.0f - pDryWet) + wetL * pDryWet;
            float outR = cleanR * (1.0f - pDryWet) + wetR * pDryWet;

            // -----------------------------------------------------------------
            // F) MASTER SOFT-KNEE GLUE COMPRESSOR (stops clutter & mud!)
            // -----------------------------------------------------------------
            const float det = juce::jmax (std::abs (outL), std::abs (outR));
            compEnv += ((det > compEnv) ? 0.015f : 0.0006f) * (det - compEnv);

            float gr = 1.0f;
            const float thresh = 0.28f + (1.0f - pComp) * 0.50f;
            if (pComp > 0.01f && compEnv > thresh)
            {
                const float over = compEnv / thresh;
                const float ratio = 1.0f + pComp * 4.0f;
                gr = std::pow (over, (1.0f / ratio) - 1.0f);
                if (gr < maxGr) maxGr = gr;
            }

            const float makeup = 1.0f + pComp * 0.32f;
            outL = std::tanh (outL * gr * makeup);
            outR = std::tanh (outR * gr * makeup);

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
    static float computeScalePitchRatio (int degreeOffset, int /*root*/, int scaleIdx) noexcept
    {
        if (scaleIdx == 0 || degreeOffset == 0)
            return 1.0f;

        static constexpr std::array<int, 7> majorScale  { 0, 2, 4, 5, 7, 9, 11 };
        static constexpr std::array<int, 7> minorScale  { 0, 2, 3, 5, 7, 8, 10 };
        static constexpr std::array<int, 7> dorianScale { 0, 2, 3, 5, 7, 9, 10 };
        static constexpr std::array<int, 5> pentScale   { 0, 3, 5, 7, 10 };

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
        }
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

    std::atomic<float> dryWet     { 0.75f };
    std::atomic<float> compAmount { 0.45f };
    std::atomic<bool> samplePlaying { true };
    std::atomic<bool> sampleSolo    { false };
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
