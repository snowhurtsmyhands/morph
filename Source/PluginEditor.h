#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class MorphMatchAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit MorphMatchAudioProcessorEditor (MorphMatchAudioProcessor&);
    ~MorphMatchAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class MorphFieldComponent final : public juce::Component,
                                      private juce::Timer
    {
    public:
        explicit MorphFieldComponent (MorphMatchAudioProcessor& p);
        void paint (juce::Graphics&) override;

    private:
        struct Particle
        {
            float lane = 0.0f;
            float pathPhase = 0.0f;
            float orbitPhase = 0.0f;
            float speed = 0.0f;
            float depth = 0.0f;
            float seed = 0.0f;
        };

        MorphMatchAudioProcessor& processor;
        std::vector<Particle> particles;
        float animationPhase = 0.0f;

        juce::Point<float> sampleSplinePoint (float t, float laneWarp, juce::Rectangle<float> area) const;
        void timerCallback() override;
    };

    MorphMatchAudioProcessor& audioProcessor;
    MorphFieldComponent morphField;

    juce::Component drawerPanel;
    juce::TextButton panelToggle { "☰" };

    juce::TextButton toneButton   { "Tone" };
    juce::TextButton widthButton  { "Width" };
    juce::TextButton bothButton   { "Both" };

    juce::TextButton importReferenceButton  { "Import Reference Track" };
    juce::TextButton captureReferenceButton { "Capture From Input" };
    juce::TextButton clearReferenceButton   { "Clear / Replace Reference" };

    juce::Label referenceStateLabel;
    juce::Label drawerInfoLabel;

    juce::Slider morphSlider;
    juce::Label morphValueLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;

    bool drawerOpen = false;

    void timerCallback() override;
    void styleButton (juce::Button& button, bool active = false);
    void updateDrawerVisibility();
    void updateModeButtons();
    void setMode (MorphMatchAudioProcessor::MorphMode mode);
    void refreshReferenceState();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphMatchAudioProcessorEditor)
};
