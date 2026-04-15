#include "PluginProcessor.h"
#include "PluginEditor.h"

MorphMatchAudioProcessor::MorphMatchAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    morphParameter = parameters.getRawParameterValue ("morph");
}

void MorphMatchAudioProcessor::prepareToPlay (double sampleRate, int)
{
    widthAmount.reset (sampleRate, 0.06);
    widthAmount.setCurrentAndTargetValue (1.0f);
}

void MorphMatchAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool MorphMatchAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != juce::AudioChannelSet::stereo() || mainOut != juce::AudioChannelSet::stereo())
        return false;

    return true;
}
#endif

void MorphMatchAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midiMessages);

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    if (buffer.getNumChannels() < 2)
        return;

    const auto morph = juce::jlimit (0.0f, 1.0f, getMorphAmount());

    // Placeholder DSP: gentle stereo-field enhancement tied to the Morph slider.
    // This keeps the prototype audible while the reference-matching engine is built later.
    const auto sideScale = 1.0f + (0.6f * morph);
    widthAmount.setTargetValue (sideScale);

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mid  = 0.5f * (left[sample] + right[sample]);
        const auto side = 0.5f * (left[sample] - right[sample]) * widthAmount.getNextValue();

        left[sample]  = mid + side;
        right[sample] = mid - side;
    }
}

juce::AudioProcessorEditor* MorphMatchAudioProcessor::createEditor()
{
    return new MorphMatchAudioProcessorEditor (*this);
}

bool MorphMatchAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String MorphMatchAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MorphMatchAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool MorphMatchAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool MorphMatchAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double MorphMatchAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int MorphMatchAudioProcessor::getNumPrograms()
{
    return 1;
}

int MorphMatchAudioProcessor::getCurrentProgram()
{
    return 0;
}

void MorphMatchAudioProcessor::setCurrentProgram (int)
{
}

const juce::String MorphMatchAudioProcessor::getProgramName (int)
{
    return {};
}

void MorphMatchAudioProcessor::changeProgramName (int, const juce::String&)
{
}

void MorphMatchAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = parameters.copyState(); state.isValid())
    {
        std::unique_ptr<juce::XmlElement> xml (state.createXml());
        copyXmlToBinary (*xml, destData);
    }
}

void MorphMatchAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));

    if (xmlState != nullptr && xmlState->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xmlState));
}

float MorphMatchAudioProcessor::getMorphAmount() const noexcept
{
    return morphParameter != nullptr ? morphParameter->load() : 0.0f;
}

juce::AudioProcessorValueTreeState::ParameterLayout MorphMatchAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "morph", 1 },
        "Morph",
        juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f },
        0.0f));

    return { layout.begin(), layout.end() };
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MorphMatchAudioProcessor();
}
