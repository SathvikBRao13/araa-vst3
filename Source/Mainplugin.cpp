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
            juce::StringArray { "free", "major", "minor", "dorian", "pent" }, 2));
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
