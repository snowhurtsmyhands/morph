#include "PluginProcessor.h"
#include "PluginEditor.h"

MorphMatchAudioProcessor::MorphMatchAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    morphParameter = parameters.getRawParameterValue ("morph");
    modeParameter = parameters.getRawParameterValue ("mode");
}

void MorphMatchAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    widthAmount.reset (sampleRate, 0.06);
    widthAmount.setCurrentAndTargetValue (1.0f);

    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (samplesPerBlock), 1 };
    lowShelfFilterL.prepare (spec);
    lowShelfFilterR.prepare (spec);
    highShelfFilterL.prepare (spec);
    highShelfFilterR.prepare (spec);

    *lowShelfFilterL.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (sampleRate, 250.0f, 0.707f, 1.0f);
    *lowShelfFilterR.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (sampleRate, 250.0f, 0.707f, 1.0f);
    *highShelfFilterL.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, 3000.0f, 0.707f, 1.0f);
    *highShelfFilterR.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, 3000.0f, 0.707f, 1.0f);

    latestInputSnapshot.setSize (2, juce::jmax (256, samplesPerBlock));
    latestInputSnapshot.clear();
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
    const auto mode = getMorphMode();

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    const auto numSamples = buffer.getNumSamples();

    float rmsAccum = 0.0f;
    float peak = 0.0f;
    float lowEnergy = 0.0f;
    float highEnergy = 0.0f;
    float sideEnergy = 0.0f;
    float midEnergy = 0.0f;

    if (latestInputSnapshot.getNumSamples() != numSamples)
        latestInputSnapshot.setSize (2, numSamples, false, false, true);

    latestInputSnapshot.copyFrom (0, 0, buffer, 0, 0, numSamples);
    latestInputSnapshot.copyFrom (1, 0, buffer, 1, 0, numSamples);

    float targetLowGain = 1.0f;
    float targetHighGain = 1.0f;
    float targetWidth = 1.0f;

    {
        const juce::ScopedLock sl (referenceLock);
        if (referenceModel.valid)
        {
            targetLowGain = juce::jlimit (0.7f, 1.4f, 1.0f + referenceModel.lowHighBalance * 0.4f);
            targetHighGain = juce::jlimit (0.7f, 1.4f, 1.0f - referenceModel.lowHighBalance * 0.4f);
            targetWidth = juce::jlimit (0.65f, 1.8f, 0.85f + referenceModel.stereoWidth);
        }
    }

    const auto toneActive = (mode == MorphMode::tone || mode == MorphMode::both);
    const auto widthActive = (mode == MorphMode::width || mode == MorphMode::both);

    const auto lowGain = toneActive ? juce::jmap (morph, 1.0f, targetLowGain) : 1.0f;
    const auto highGain = toneActive ? juce::jmap (morph, 1.0f, targetHighGain) : 1.0f;

    *lowShelfFilterL.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (getSampleRate(), 250.0f, 0.707f, lowGain);
    *lowShelfFilterR.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (getSampleRate(), 250.0f, 0.707f, lowGain);
    *highShelfFilterL.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (getSampleRate(), 3000.0f, 0.707f, highGain);
    *highShelfFilterR.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (getSampleRate(), 3000.0f, 0.707f, highGain);

    widthAmount.setTargetValue (widthActive ? juce::jmap (morph, 1.0f, targetWidth) : 1.0f);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        auto l = left[sample];
        auto r = right[sample];

        if (toneActive)
        {
            l = highShelfFilterL.processSample (lowShelfFilterL.processSample (l));
            r = highShelfFilterR.processSample (lowShelfFilterR.processSample (r));
        }

        const auto mid = 0.5f * (l + r);
        const auto side = 0.5f * (l - r) * widthAmount.getNextValue();

        left[sample] = mid + side;
        right[sample] = mid - side;

        const auto absL = std::abs (left[sample]);
        const auto absR = std::abs (right[sample]);
        const auto absMid = std::abs (mid);
        const auto absSide = std::abs (side);

        const auto mono = 0.5f * (absL + absR);
        rmsAccum += mono * mono;
        peak = juce::jmax (peak, juce::jmax (absL, absR));
        sideEnergy += absSide;
        midEnergy += absMid + 1.0e-5f;

        if ((sample & 1) == 0)
            lowEnergy += absL + absR;
        else
            highEnergy += absL + absR;
    }

    const auto rms = std::sqrt (rmsAccum / static_cast<float> (juce::jmax (1, numSamples)));
    const auto transient = juce::jlimit (0.0f, 1.0f, (rms - previousRms) * 8.0f + 0.5f);
    previousRms = rms;

    const auto centroid = juce::jlimit (0.0f, 1.0f, highEnergy / juce::jmax (1.0f, highEnergy + lowEnergy));
    const auto lowHigh = juce::jlimit (-1.0f, 1.0f, (lowEnergy - highEnergy) / juce::jmax (1.0f, lowEnergy + highEnergy));
    const auto width = juce::jlimit (0.0f, 1.2f, sideEnergy / juce::jmax (1.0f, midEnergy));

    constexpr float smoothing = 0.15f;

    rmsValue.store (juce::jmap (smoothing, rmsValue.load(), rms));
    peakValue.store (juce::jmap (smoothing, peakValue.load(), peak));
    centroidValue.store (juce::jmap (smoothing, centroidValue.load(), centroid));
    lowHighValue.store (juce::jmap (smoothing, lowHighValue.load(), lowHigh));
    stereoWidthValue.store (juce::jmap (smoothing, stereoWidthValue.load(), width));
    transientValue.store (juce::jmap (smoothing, transientValue.load(), transient));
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

MorphMatchAudioProcessor::MorphMode MorphMatchAudioProcessor::getMorphMode() const noexcept
{
    const auto raw = modeParameter != nullptr ? modeParameter->load() : 2.0f;
    const auto modeInt = juce::jlimit (0, 2, static_cast<int> (std::round (raw)));
    return static_cast<MorphMode> (modeInt);
}

MorphMatchAudioProcessor::VisualFeatures MorphMatchAudioProcessor::getVisualFeatures() const noexcept
{
    return {
        rmsValue.load(),
        peakValue.load(),
        centroidValue.load(),
        lowHighValue.load(),
        stereoWidthValue.load(),
        transientValue.load()
    };
}

MorphMatchAudioProcessor::ReferenceModel MorphMatchAudioProcessor::getReferenceModel() const
{
    const juce::ScopedLock sl (referenceLock);
    return referenceModel;
}

bool MorphMatchAudioProcessor::analyseBufferAsReference (const juce::AudioBuffer<float>& source, const juce::String& name)
{
    if (source.getNumChannels() < 2 || source.getNumSamples() <= 0)
        return false;

    double lowEnergy = 0.0;
    double highEnergy = 0.0;
    double sideEnergy = 0.0;
    double midEnergy = 0.0;

    for (int i = 0; i < source.getNumSamples(); ++i)
    {
        const auto l = source.getSample (0, i);
        const auto r = source.getSample (1, i);
        const auto mid = 0.5f * (l + r);
        const auto side = 0.5f * (l - r);

        const auto absMid = std::abs (mid);
        const auto absSide = std::abs (side);

        midEnergy += absMid;
        sideEnergy += absSide;

        if (i % 2 == 0)
            lowEnergy += std::abs (l) + std::abs (r);
        else
            highEnergy += std::abs (l) + std::abs (r);
    }

    ReferenceModel model;
    model.valid = true;
    model.name = name;
    model.centroidNorm = static_cast<float> (highEnergy / juce::jmax (1.0, highEnergy + lowEnergy));
    model.lowHighBalance = juce::jlimit (-1.0f, 1.0f, static_cast<float> ((lowEnergy - highEnergy) / juce::jmax (1.0, lowEnergy + highEnergy)));
    model.stereoWidth = juce::jlimit (0.0f, 1.0f, static_cast<float> (sideEnergy / juce::jmax (1.0, midEnergy)));

    const juce::ScopedLock sl (referenceLock);
    referenceModel = model;
    return true;
}

bool MorphMatchAudioProcessor::importReferenceFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    juce::AudioFormatManager manager;
    manager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (manager.createReaderFor (file));
    if (reader == nullptr)
        return false;

    const auto readSamples = static_cast<int> (juce::jmin<int64> (reader->lengthInSamples, reader->sampleRate * 20.0));
    juce::AudioBuffer<float> temp (juce::jmax (2, static_cast<int> (reader->numChannels)), readSamples);
    reader->read (&temp, 0, readSamples, 0, true, true);

    if (temp.getNumChannels() > 2)
    {
        juce::AudioBuffer<float> stereo (2, readSamples);
        stereo.copyFrom (0, 0, temp, 0, 0, readSamples);
        stereo.copyFrom (1, 0, temp, 1, 0, readSamples);
        return analyseBufferAsReference (stereo, file.getFileName());
    }

    return analyseBufferAsReference (temp, file.getFileName());
}

bool MorphMatchAudioProcessor::captureReferenceFromInput()
{
    return analyseBufferAsReference (latestInputSnapshot, "Captured from input");
}

void MorphMatchAudioProcessor::clearReference()
{
    const juce::ScopedLock sl (referenceLock);
    referenceModel = {};
}

juce::AudioProcessorValueTreeState::ParameterLayout MorphMatchAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "morph", 1 },
        "Morph",
        juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f },
        0.0f));

    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 },
        "Mode",
        juce::StringArray { "Tone", "Width", "Both" },
        2));

    return { layout.begin(), layout.end() };
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MorphMatchAudioProcessor();
}
