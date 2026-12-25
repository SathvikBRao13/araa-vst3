#include <JuceHeader.h>
#include "ARAA_VST3_Backend.hpp"
#include "ARAA_VST3_Frontend.hpp"

class ARAA_PluginProcessor : public juce::AudioProcessor
{
public:
    ARAA_PluginProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
        addParameter (dreamParam = new juce::AudioParameterFloat (
            juce::ParameterID { "dream", 1 }, "dream", 0.0f, 1.0f, 0.62f));
        addParameter (grainParam = new juce::AudioParameterFloat (
            juce::ParameterID { "grain", 1 }, "grain", 0.0f, 1.0f, 0.55f));
        addParameter (bloomParam = new juce::AudioParameterFloat (
            juce::ParameterID { "bloom", 1 }, "bloom", 0.0f, 1.0f, 0.68f));
        addParameter (motionParam = new juce::AudioParameterFloat (
            juce::ParameterID { "motion", 1 }, "motion", 0.0f, 1.0f, 0.42f));
        addParameter (deepParam = new juce::AudioParameterFloat (
            juce::ParameterID { "deep", 1 }, "deep", 0.0f, 1.0f, 0.64f));
        addParameter (timeParam = new juce::AudioParameterFloat (
            juce::ParameterID { "time", 1 }, "time", 3.0f, 30.0f, 14.0f));
        addParameter (dryWetParam = new juce::AudioParameterFloat (
            juce::ParameterID { "dryWet", 1 }, "dryWet", 0.0f, 1.0f, 0.75f));
        addParameter (compParam = new juce::AudioParameterFloat (
            juce::ParameterID { "comp", 1 }, "comp", 0.0f, 1.0f, 0.45f));
        addParameter (freezeParam = new juce::AudioParameterBool (
            juce::ParameterID { "freeze", 1 }, "freeze", false));
        addParameter (playParam = new juce::AudioParameterBool (
            juce::ParameterID { "samplePlay", 1 }, "samplePlay", true));
        addParameter (soloParam = new juce::AudioParameterBool (
            juce::ParameterID { "sampleSolo", 1 }, "sampleSolo", false));
        addParameter (sampleGainParam = new juce::AudioParameterFloat (
            juce::ParameterID { "sampleGain", 1 }, "sampleGain", 0.0f, 2.5f, 1.0f));
        addParameter (moodParam = new juce::AudioParameterChoice (
            juce::ParameterID { "mood", 1 }, "mood",
            juce::StringArray { "dreamy", "dark", "cinematic", "energetic", "araa pink" }, 4));
        addParameter (rootKeyParam = new juce::AudioParameterChoice (
            juce::ParameterID { "rootKey", 1 }, "rootKey",
            juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
        addParameter (scaleParam = new juce::AudioParameterChoice (
            juce::ParameterID { "scale", 1 }, "scale",
            juce::StringArray { "free", "major", "minor", "dorian", "pent", "p-dom" }, 2));

        // REA-extracted Warp feature (auto-randomized per A/B/C/D variation)
        addParameter (warpEnabledParam = new juce::AudioParameterBool (
            juce::ParameterID { "warp", 1 }, "warp", true));
        addParameter (warpModeParam = new juce::AudioParameterChoice (
            juce::ParameterID { "warpMode", 1 }, "warpMode",
            juce::StringArray { "off", "beats", "tones", "texture", "complexPro", "reverse" }, 2));
        addParameter (warpAmountParam = new juce::AudioParameterFloat (
            juce::ParameterID { "warpAmount", 1 }, "warpAmount", 0.0f, 1.0f, 0.55f));
        addParameter (warpRatioParam = new juce::AudioParameterFloat (
            juce::ParameterID { "warpRatio", 1 }, "warpRatio", 0.5f, 2.0f, 0.92f));

        // Compressor model (REA-extracted Live Compressor2 Model: VCA=0, Opto=1, FB/FF1/FF2=FET-like)
        addParameter (compModelParam = new juce::AudioParameterChoice (
            juce::ParameterID { "compModel", 1 }, "compModel",
            juce::StringArray { "VCA", "Opto", "FB", "FF1", "FF2" }, 0));

        // Redux2 downsample + bit-reduction (REA-extracted Live Redux2)
        addParameter (reduxSampleRateParam = new juce::AudioParameterFloat (
            juce::ParameterID { "reduxRate", 1 }, "reduxRate", 0.0f, 1.0f, 1.0f));
        addParameter (reduxBitDepthParam = new juce::AudioParameterFloat (
            juce::ParameterID { "reduxBits", 1 }, "reduxBits", 1.0f, 16.0f, 16.0f));
        addParameter (reduxShapeParam = new juce::AudioParameterFloat (
            juce::ParameterID { "reduxShape", 1 }, "reduxShape", 0.0f, 1.0f, 1.0f));
        addParameter (reduxJitterParam = new juce::AudioParameterFloat (
            juce::ParameterID { "reduxJitter", 1 }, "reduxJitter", 0.0f, 1.0f, 0.0f));

        // Chroma-inspired scale/key color harmonics + Harmony boost toggle
        addParameter (chromaParam = new juce::AudioParameterFloat (
            juce::ParameterID { "chroma", 1 }, "chroma", 0.0f, 1.0f, 0.42f));
        addParameter (harmonyParam = new juce::AudioParameterBool (
            juce::ParameterID { "harmony", 1 }, "harmony", false));

        // Independent Dry / Wet level controls (Ableton pi/2 curve; default pure wet!)
        addParameter (dryLevelParam = new juce::AudioParameterFloat (
            juce::ParameterID { "dryLevel", 1 }, "dryLevel", 0.0f, 1.0f, 0.0f));
        addParameter (wetLevelParam = new juce::AudioParameterFloat (
            juce::ParameterID { "wetLevel", 1 }, "wetLevel", 0.0f, 1.0f, 1.0f));
    }

    ~ARAA_PluginProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override { backend.prepareToPlay (sampleRate, samplesPerBlock); }
    void releaseResources() override { backend.releaseResources(); }

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        const auto& outSet = layouts.getMainOutputChannelSet();
        if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
            return false;
        return layouts.getMainInputChannelSet() == outSet;
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    backend.setHostBpm (*bpm);

        backend.setDream (dreamParam->get());
        backend.setGrain (grainParam->get());
        backend.setBloom (bloomParam->get());
        backend.setMotion (motionParam->get());
        backend.setDeep (deepParam->get());
        backend.setTimeSec (timeParam->get());
        backend.setDryWet (dryWetParam->get());
        backend.setCompAmount (compParam->get());
        backend.setFreeze (freezeParam->get());
        backend.setSamplePlaying (playParam->get());
        backend.setSampleSolo (soloParam->get());
        backend.setSampleGain (sampleGainParam->get());
        backend.setDirectionMood (moodParam->getIndex());
        backend.setRootKey (rootKeyParam->getIndex());
        backend.setScaleType (scaleParam->getIndex());
        backend.setWarpEnabled (warpEnabledParam->get());
        backend.setWarpMode (warpModeParam->getIndex());
        backend.setWarpAmount (warpAmountParam->get());
        backend.setWarpRatio (warpRatioParam->get());
        backend.setCompModel (compModelParam->getIndex());
        backend.setReduxSampleRate (reduxSampleRateParam->get());
        backend.setReduxBitDepth (static_cast<int> (reduxBitDepthParam->get()));
        backend.setReduxShape (reduxShapeParam->get());
        backend.setReduxJitter (reduxJitterParam->get());
        backend.setChromaAmount (chromaParam->get());
        backend.setHarmonyEnabled (harmonyParam->get());
        backend.setDryLevel (dryLevelParam->get());
        backend.setWetLevel (wetLevelParam->get());

        backend.processBlock (buffer);
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "araa"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override
    {
        juce::MemoryOutputStream s (destData, true);
        s.writeFloat (dreamParam->get());
        s.writeFloat (grainParam->get());
        s.writeFloat (bloomParam->get());
        s.writeFloat (motionParam->get());
        s.writeFloat (deepParam->get());
        s.writeFloat (timeParam->get());
        s.writeFloat (dryWetParam->get());
        s.writeFloat (compParam->get());
        s.writeBool (freezeParam->get());
        s.writeBool (playParam->get());
        s.writeBool (soloParam->get());
        s.writeFloat (sampleGainParam->get());
        s.writeInt (moodParam->getIndex());
        s.writeInt (rootKeyParam->getIndex());
        s.writeInt (scaleParam->getIndex());
        // Warp state appended for backward compatibility with older projects
        s.writeBool (warpEnabledParam->get());
        s.writeInt (warpModeParam->getIndex());
        s.writeFloat (warpAmountParam->get());
        s.writeFloat (warpRatioParam->get());
        s.writeInt (compModelParam->getIndex());
        s.writeFloat (reduxSampleRateParam->get());
        s.writeFloat (reduxBitDepthParam->get());
        s.writeFloat (reduxShapeParam->get());
        s.writeFloat (reduxJitterParam->get());
        s.writeFloat (chromaParam->get());
        s.writeBool  (harmonyParam->get());
        s.writeFloat (dryLevelParam->get());
        s.writeFloat (wetLevelParam->get());
    }

    void setStateInformation (const void* data, int sizeInBytes) override
    {
        if (sizeInBytes < 51)
            return;
        juce::MemoryInputStream s (data, static_cast<size_t> (sizeInBytes), false);
        *dreamParam      = s.readFloat();
        *grainParam      = s.readFloat();
        *bloomParam      = s.readFloat();
        *motionParam     = s.readFloat();
        *deepParam       = s.readFloat();
        *timeParam       = s.readFloat();
        *dryWetParam     = s.readFloat();
        *compParam       = s.readFloat();
        *freezeParam     = s.readBool();
        *playParam       = s.readBool();
        *soloParam       = s.readBool();
        *sampleGainParam = s.readFloat();
        *moodParam       = s.readInt();
        *rootKeyParam    = s.readInt();
        *scaleParam      = s.readInt();
        if (sizeInBytes >= 72)
        {
            *warpEnabledParam = s.readBool();
            *warpModeParam    = s.readInt();
            *warpAmountParam  = s.readFloat();
            *warpRatioParam   = s.readFloat();
        }
        if (sizeInBytes >= 76)
        {
            *compModelParam  = s.readInt();
            *reduxSampleRateParam = s.readFloat();
            *reduxBitDepthParam   = s.readFloat();
            *reduxShapeParam      = s.readFloat();
            *reduxJitterParam     = s.readFloat();
        }
        if (sizeInBytes >= 101)
        {
            *chromaParam  = s.readFloat();
            *harmonyParam = s.readBool();
        }
        if (sizeInBytes >= 109)
        {
            *dryLevelParam = s.readFloat();
            *wetLevelParam = s.readFloat();
        }
    }

    ARAA_VST3_Backend& getBackend() noexcept { return backend; }

    ARAA_VST3_Frontend::ParamCallbacks makeCallbacks (std::function<void (bool)> resizeFn)
    {
        auto getMacro = [this] (int i) -> juce::AudioParameterFloat*
        {
            switch (i)
            {
                case 0:  return dreamParam;
                case 1:  return grainParam;
                case 2:  return bloomParam;
                case 3:  return motionParam;
                case 4:  return deepParam;
                case 5:  return timeParam;
                default: return nullptr;
            }
        };

        ARAA_VST3_Frontend::ParamCallbacks cb;
        cb.beginMacro = [getMacro] (int i) { if (auto* p = getMacro (i)) p->beginChangeGesture(); };
        cb.endMacro   = [getMacro] (int i) { if (auto* p = getMacro (i)) p->endChangeGesture(); };
        cb.setMacro   = [this, getMacro] (int i, float v)
        {
            if (auto* p = getMacro (i))
            {
                p->setValueNotifyingHost (p->convertTo0to1 (v));
                if (i == 0) backend.setDream (v);
                else if (i == 1) backend.setGrain (v);
                else if (i == 2) backend.setBloom (v);
                else if (i == 3) backend.setMotion (v);
                else if (i == 4) backend.setDeep (v);
                else if (i == 5) backend.setTimeSec (v);
            }
        };
        cb.setDryWet = [this] (float v)
        {
            dryWetParam->beginChangeGesture();
            dryWetParam->setValueNotifyingHost (dryWetParam->convertTo0to1 (v));
            dryWetParam->endChangeGesture();
            backend.setDryWet (v);
        };
        cb.setComp = [this] (float v)
        {
            compParam->beginChangeGesture();
            compParam->setValueNotifyingHost (compParam->convertTo0to1 (v));
            compParam->endChangeGesture();
            backend.setCompAmount (v);
        };
        cb.setCompModel = [this] (int m)
        {
            compModelParam->setValueNotifyingHost (static_cast<float> (m));
            backend.setCompModel (m);
        };
        cb.setReduxSampleRate = [this] (float v)
        {
            reduxSampleRateParam->beginChangeGesture();
            reduxSampleRateParam->setValueNotifyingHost (reduxSampleRateParam->convertTo0to1 (v));
            reduxSampleRateParam->endChangeGesture();
            backend.setReduxSampleRate (v);
        };
        cb.setReduxBitDepth = [this] (int b)
        {
            reduxBitDepthParam->setValueNotifyingHost (static_cast<float> (b));
            backend.setReduxBitDepth (b);
        };
        cb.setReduxShape = [this] (float v)
        {
            reduxShapeParam->beginChangeGesture();
            reduxShapeParam->setValueNotifyingHost (reduxShapeParam->convertTo0to1 (v));
            reduxShapeParam->endChangeGesture();
            backend.setReduxShape (v);
        };
        cb.setReduxJitter = [this] (float v)
        {
            reduxJitterParam->beginChangeGesture();
            reduxJitterParam->setValueNotifyingHost (reduxJitterParam->convertTo0to1 (v));
            reduxJitterParam->endChangeGesture();
            backend.setReduxJitter (v);
        };
        cb.setChroma = [this] (float v)
        {
            chromaParam->beginChangeGesture();
            chromaParam->setValueNotifyingHost (chromaParam->convertTo0to1 (v));
            chromaParam->endChangeGesture();
            backend.setChromaAmount (v);
        };
        cb.setHarmony = [this] (bool b)
        {
            harmonyParam->beginChangeGesture();
            harmonyParam->setValueNotifyingHost (b ? 1.0f : 0.0f);
            harmonyParam->endChangeGesture();
            backend.setHarmonyEnabled (b);
        };
        cb.setDryLevel = [this] (float v)
        {
            dryLevelParam->beginChangeGesture();
            dryLevelParam->setValueNotifyingHost (dryLevelParam->convertTo0to1 (v));
            dryLevelParam->endChangeGesture();
            backend.setDryLevel (v);
        };
        cb.setWetLevel = [this] (float v)
        {
            wetLevelParam->beginChangeGesture();
            wetLevelParam->setValueNotifyingHost (wetLevelParam->convertTo0to1 (v));
            wetLevelParam->endChangeGesture();
            backend.setWetLevel (v);
        };
        cb.setFreeze = [this] (bool f)
        {
            freezeParam->beginChangeGesture();
            freezeParam->setValueNotifyingHost (f ? 1.0f : 0.0f);
            freezeParam->endChangeGesture();
            backend.setFreeze (f);
        };
        cb.setSamplePlaying = [this] (bool pl)
        {
            playParam->beginChangeGesture();
            playParam->setValueNotifyingHost (pl ? 1.0f : 0.0f);
            playParam->endChangeGesture();
            backend.setSamplePlaying (pl);
        };
        cb.setSolo = [this] (bool s)
        {
            soloParam->beginChangeGesture();
            soloParam->setValueNotifyingHost (s ? 1.0f : 0.0f);
            soloParam->endChangeGesture();
            backend.setSampleSolo (s);
        };
        cb.setBypass = [this] (bool b)
        {
            backend.setBypassed (b);
        };
        cb.setSampleGain = [this] (float gVal)
        {
            sampleGainParam->beginChangeGesture();
            sampleGainParam->setValueNotifyingHost (sampleGainParam->convertTo0to1 (gVal));
            sampleGainParam->endChangeGesture();
            backend.setSampleGain (gVal);
        };
        cb.setMood = [this] (int m)
        {
            moodParam->beginChangeGesture();
            moodParam->setValueNotifyingHost (moodParam->convertTo0to1 (static_cast<float> (m)));
            moodParam->endChangeGesture();
            backend.setDirectionMood (m);
        };
        cb.setRootKey = [this] (int k)
        {
            rootKeyParam->beginChangeGesture();
            rootKeyParam->setValueNotifyingHost (rootKeyParam->convertTo0to1 (static_cast<float> (k)));
            rootKeyParam->endChangeGesture();
            backend.setRootKey (k);
        };
        cb.setScale = [this] (int sc)
        {
            scaleParam->beginChangeGesture();
            scaleParam->setValueNotifyingHost (scaleParam->convertTo0to1 (static_cast<float> (sc)));
            scaleParam->endChangeGesture();
            backend.setScaleType (sc);
        };
        cb.setWarpEnabled = [this] (bool b)
        {
            warpEnabledParam->beginChangeGesture();
            warpEnabledParam->setValueNotifyingHost (b ? 1.0f : 0.0f);
            warpEnabledParam->endChangeGesture();
            backend.setWarpEnabled (b);
        };
        cb.setWarpMode = [this] (int m)
        {
            warpModeParam->beginChangeGesture();
            warpModeParam->setValueNotifyingHost (warpModeParam->convertTo0to1 (static_cast<float> (m)));
            warpModeParam->endChangeGesture();
            backend.setWarpMode (m);
            backend.tickWarpRender();
        };
        cb.setWarpAmount = [this] (float v)
        {
            warpAmountParam->beginChangeGesture();
            warpAmountParam->setValueNotifyingHost (warpAmountParam->convertTo0to1 (v));
            warpAmountParam->endChangeGesture();
            backend.setWarpAmount (v);
            backend.tickWarpRender();
        };
        cb.setWarpRatio = [this] (float r)
        {
            warpRatioParam->beginChangeGesture();
            warpRatioParam->setValueNotifyingHost (warpRatioParam->convertTo0to1 (r));
            warpRatioParam->endChangeGesture();
            backend.setWarpRatio (r);
            backend.tickWarpRender();
        };
        cb.syncWarpParams = [this] (int mode, float amount, float ratio)
        {
            warpModeParam->setValueNotifyingHost (warpModeParam->convertTo0to1 (static_cast<float> (mode)));
            warpAmountParam->setValueNotifyingHost (warpAmountParam->convertTo0to1 (amount));
            warpRatioParam->setValueNotifyingHost (warpRatioParam->convertTo0to1 (ratio));
        };
        cb.toggleAdvancedHeight = std::move (resizeFn);
        return cb;
    }

private:
    ARAA_VST3_Backend backend;

    juce::AudioParameterFloat*  dreamParam      { nullptr };
    juce::AudioParameterFloat*  grainParam      { nullptr };
    juce::AudioParameterFloat*  bloomParam      { nullptr };
    juce::AudioParameterFloat*  motionParam     { nullptr };
    juce::AudioParameterFloat*  deepParam       { nullptr };
    juce::AudioParameterFloat*  timeParam       { nullptr };
    juce::AudioParameterFloat*  dryWetParam     { nullptr };
    juce::AudioParameterFloat*  compParam       { nullptr };
    juce::AudioParameterBool*   freezeParam     { nullptr };
    juce::AudioParameterBool*   playParam       { nullptr };
    juce::AudioParameterBool*   soloParam       { nullptr };
    juce::AudioParameterFloat*  sampleGainParam { nullptr };
    juce::AudioParameterChoice* moodParam       { nullptr };
    juce::AudioParameterChoice* rootKeyParam    { nullptr };
    juce::AudioParameterChoice* scaleParam      { nullptr };
    juce::AudioParameterBool*   warpEnabledParam { nullptr };
    juce::AudioParameterChoice* warpModeParam   { nullptr };
    juce::AudioParameterFloat*  warpAmountParam { nullptr };
    juce::AudioParameterFloat*  warpRatioParam  { nullptr };
    juce::AudioParameterChoice* compModelParam  { nullptr };
    juce::AudioParameterFloat*  reduxSampleRateParam { nullptr };
    juce::AudioParameterFloat*  reduxBitDepthParam   { nullptr };
    juce::AudioParameterFloat*  reduxShapeParam      { nullptr };
    juce::AudioParameterFloat*  reduxJitterParam     { nullptr };
    juce::AudioParameterFloat*  chromaParam          { nullptr };
    juce::AudioParameterBool*   harmonyParam         { nullptr };
    juce::AudioParameterFloat*  dryLevelParam        { nullptr };
    juce::AudioParameterFloat*  wetLevelParam        { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ARAA_PluginProcessor)
};

class ARAA_PluginEditor : public juce::AudioProcessorEditor
{
public:
    explicit ARAA_PluginEditor (ARAA_PluginProcessor& p)
        : AudioProcessorEditor (&p),
          frontend (p.getBackend(), p.makeCallbacks ([this] (bool expanded)
          {
              setSize (820, expanded ? 620 : 450);
          }))
    {
        setSize (820, 450);
        addAndMakeVisible (frontend);
    }

    void resized() override
    {
        frontend.setBounds (getLocalBounds());
    }

private:
    ARAA_VST3_Frontend frontend;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ARAA_PluginEditor)
};

juce::AudioProcessorEditor* ARAA_PluginProcessor::createEditor()
{
    return new ARAA_PluginEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ARAA_PluginProcessor();
}
