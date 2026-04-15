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
        void resized() override;

    private:
        struct Particle
        {
            juce::Point<float> base;
            float phase = 0.0f;
            float speed = 0.0f;
            float size = 1.0f;
        };

        MorphMatchAudioProcessor& processor;
        std::vector<Particle> particles;
        float animationPhase = 0.0f;

        juce::Path buildCurve (juce::Rectangle<float> area, float amount, float bias) const;
        void timerCallback() override;
    };

    class ReferenceSelectionComponent final : public juce::Component
    {
    public:
        ReferenceSelectionComponent();

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent& event) override;
        void mouseDrag (const juce::MouseEvent& event) override;
        void mouseDoubleClick (const juce::MouseEvent& event) override;

    private:
        enum class DragMode { none, leftHandle, rightHandle, body };

        float selectionStart = 0.18f;
        float selectionEnd   = 0.74f;
        float dragAnchor = 0.0f;
        float startAtDrag = 0.0f;
        float endAtDrag = 0.0f;
        DragMode dragMode = DragMode::none;

        juce::Rectangle<float> getWaveArea() const;
        juce::Rectangle<float> getSelectionBounds() const;
        float xToNorm (float x) const;
    };

    MorphMatchAudioProcessor& audioProcessor;
    MorphFieldComponent morphField;
    ReferenceSelectionComponent referenceSelection;

    juce::TextButton panelToggle { ">" };
    juce::TextButton toneButton   { "TONE" };
    juce::TextButton widthButton  { "WIDTH" };
    juce::TextButton bothButton   { "BOTH" };
    juce::Label brandLabel;
    juce::Label hintLabel;

    juce::Slider morphSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;

    bool panelOpen = true;

    void timerCallback() override;
    void styleButton (juce::Button& button, bool active = false);
    void updatePanelVisibility();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphMatchAudioProcessorEditor)
};
