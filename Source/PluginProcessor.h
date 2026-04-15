#pragma once

#include <JuceHeader.h>

class MorphMatchAudioProcessor final : public juce::AudioProcessor
{
public:
    enum class MorphMode : int
    {
        tone = 0,
        width,
        both
    };

    struct VisualFeatures
    {
        float rms = 0.0f;
        float peak = 0.0f;
        float spectralCentroid = 0.0f;
        float lowHighBalance = 0.0f;
        float stereoWidth = 0.0f;
        float transient = 0.0f;
    };

    struct ReferenceModel
    {
        bool valid = false;
        juce::String name { "No reference loaded" };
        float centroidNorm = 0.5f;
        float lowHighBalance = 0.0f;
        float stereoWidth = 0.0f;
    };

    MorphMatchAudioProcessor();
    ~MorphMatchAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return parameters; }
    float getMorphAmount() const noexcept;
    MorphMode getMorphMode() const noexcept;

    VisualFeatures getVisualFeatures() const noexcept;
    ReferenceModel getReferenceModel() const;

    bool importReferenceFile (const juce::File& file);
    bool captureReferenceFromInput();
    void clearReference();

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    bool analyseBufferAsReference (const juce::AudioBuffer<float>& source, const juce::String& name);

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* morphParameter = nullptr;
    std::atomic<float>* modeParameter = nullptr;

    juce::dsp::IIR::Filter<float> lowShelfFilterL;
    juce::dsp::IIR::Filter<float> lowShelfFilterR;
    juce::dsp::IIR::Filter<float> highShelfFilterL;
    juce::dsp::IIR::Filter<float> highShelfFilterR;

    juce::SmoothedValue<float> widthAmount;

    std::atomic<float> rmsValue { 0.0f };
    std::atomic<float> peakValue { 0.0f };
    std::atomic<float> centroidValue { 0.5f };
    std::atomic<float> lowHighValue { 0.0f };
    std::atomic<float> stereoWidthValue { 0.0f };
    std::atomic<float> transientValue { 0.0f };

    float previousRms = 0.0f;

    juce::CriticalSection referenceLock;
    ReferenceModel referenceModel;
    juce::AudioBuffer<float> latestInputSnapshot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphMatchAudioProcessor)
};
