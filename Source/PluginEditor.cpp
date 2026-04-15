#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const auto backgroundColour = juce::Colour::fromRGB (4, 9, 15);
    const auto panelColour      = juce::Colour::fromRGBA (13, 23, 33, 236);
    const auto cyanGlow         = juce::Colour::fromRGB (76, 226, 255);
    const auto violetGlow       = juce::Colour::fromRGB (160, 110, 255);
    const auto dimText          = juce::Colour::fromRGB (113, 132, 151);
    const auto brightText       = juce::Colour::fromRGB (218, 231, 238);

    constexpr int particleCount = 260;
}

MorphMatchAudioProcessorEditor::MorphFieldComponent::MorphFieldComponent (MorphMatchAudioProcessor& p)
    : processor (p)
{
    juce::Random rng;
    particles.reserve (particleCount);

    for (int i = 0; i < particleCount; ++i)
    {
        Particle particle;
        particle.lane = rng.nextFloat();
        particle.pathPhase = rng.nextFloat();
        particle.orbitPhase = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        particle.speed = juce::jmap (rng.nextFloat(), 0.08f, 0.34f);
        particle.depth = rng.nextFloat();
        particle.seed = rng.nextFloat();
        particles.push_back (particle);
    }

    startTimerHz (60);
}

juce::Point<float> MorphMatchAudioProcessorEditor::MorphFieldComponent::sampleSplinePoint (float t, float laneWarp, juce::Rectangle<float> area) const
{
    const auto x = area.getX() + t * area.getWidth();

    const auto waveA = std::sin ((t * 3.2f + laneWarp * 0.85f + animationPhase * 0.11f) * juce::MathConstants<float>::twoPi) * 0.10f;
    const auto waveB = std::sin ((t * 0.95f + laneWarp * 0.33f + animationPhase * 0.07f) * juce::MathConstants<float>::twoPi) * 0.15f;
    const auto waveC = std::cos ((t * 7.2f + laneWarp * 1.7f + animationPhase * 0.19f) * juce::MathConstants<float>::twoPi) * 0.035f;

    const auto yNorm = juce::jlimit (0.06f, 0.94f, 0.36f + waveA + waveB + waveC);
    const auto y = area.getY() + yNorm * area.getHeight();

    return { x, y };
}

void MorphMatchAudioProcessorEditor::MorphFieldComponent::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (14.0f);
    auto features = processor.getVisualFeatures();
    const auto morph = processor.getMorphAmount();
    const auto mode = processor.getMorphMode();

    const auto energy = juce::jlimit (0.0f, 1.0f, features.rms * 2.2f);
    const auto peak = juce::jlimit (0.0f, 1.0f, features.peak * 1.5f);
    const auto transient = juce::jlimit (0.0f, 1.0f, features.transient);

    const auto gradientAlpha = 0.16f + peak * 0.22f + morph * 0.20f;
    g.setGradientFill (juce::ColourGradient (juce::Colour::fromFloatRGBA (0.05f, 0.11f + features.spectralCentroid * 0.18f, 0.14f, gradientAlpha),
                                             area.getTopLeft(),
                                             juce::Colour::fromFloatRGBA (0.02f, 0.03f, 0.07f, 0.95f),
                                             area.getBottomRight(),
                                             false));
    g.fillRoundedRectangle (area, 16.0f);

    const auto laneCount = 6;
    for (int lane = 0; lane < laneCount; ++lane)
    {
        const auto laneNorm = static_cast<float> (lane) / static_cast<float> (laneCount - 1);
        juce::Path line;

        for (int i = 0; i < 90; ++i)
        {
            const auto t = static_cast<float> (i) / 89.0f;
            const auto point = sampleSplinePoint (t, laneNorm, area);
            const auto yOffsetTone = (mode == MorphMatchAudioProcessor::MorphMode::tone || mode == MorphMatchAudioProcessor::MorphMode::both)
                                        ? (features.lowHighBalance * (laneNorm - 0.5f) * area.getHeight() * 0.18f)
                                        : 0.0f;
            const auto yOffsetWidth = (mode == MorphMatchAudioProcessor::MorphMode::width || mode == MorphMatchAudioProcessor::MorphMode::both)
                                        ? (features.stereoWidth * std::sin (laneNorm * juce::MathConstants<float>::pi) * 8.0f)
                                        : 0.0f;

            const auto p = juce::Point<float> (point.x, point.y + yOffsetTone + yOffsetWidth);

            if (i == 0)
                line.startNewSubPath (p);
            else
                line.lineTo (p);
        }

        const auto alpha = 0.10f + morph * 0.20f + energy * 0.12f;
        g.setColour ((lane % 2 == 0 ? cyanGlow : violetGlow).withAlpha (alpha));
        g.strokePath (line, juce::PathStrokeType (1.0f + laneNorm * 1.4f));
    }

    for (const auto& particle : particles)
    {
        auto t = std::fmod (particle.pathPhase + animationPhase * particle.speed + morph * (0.06f + particle.seed * 0.08f), 1.0f);
        if (t < 0.0f)
            t += 1.0f;

        const auto splinePoint = sampleSplinePoint (t, particle.lane + morph * 0.25f, area);
        const auto toneLift = (mode == MorphMatchAudioProcessor::MorphMode::tone || mode == MorphMatchAudioProcessor::MorphMode::both)
                                ? (features.spectralCentroid - 0.5f) * (1.0f - t) * 90.0f
                                : 0.0f;

        const auto widthSpread = (mode == MorphMatchAudioProcessor::MorphMode::width || mode == MorphMatchAudioProcessor::MorphMode::both)
                                    ? (particle.lane - 0.5f) * features.stereoWidth * (8.0f + 40.0f * morph)
                                    : 0.0f;

        const auto orbitRadius = (2.0f + 9.0f * particle.depth) * (0.25f + morph * 0.85f);
        const auto orbitPhase = particle.orbitPhase + animationPhase * (0.8f + particle.depth * 1.4f);

        const auto x = splinePoint.x + std::cos (orbitPhase) * orbitRadius + widthSpread;
        const auto y = splinePoint.y + std::sin (orbitPhase * 0.77f) * orbitRadius + toneLift;

        const auto depthScale = juce::jmap (particle.depth, 0.35f, 1.9f);
        const auto particleSize = depthScale * (0.9f + peak * 1.4f + transient * 1.3f);
        const auto brightness = juce::jlimit (0.05f, 1.0f, 0.25f + energy * 0.35f + morph * 0.30f + transient * 0.20f);

        g.setColour (juce::Colour::fromFloatRGBA (0.42f + features.spectralCentroid * 0.20f,
                                                  0.85f,
                                                  1.0f,
                                                  0.10f * brightness));
        g.fillEllipse (x - particleSize * 2.2f, y - particleSize * 2.2f, particleSize * 4.4f, particleSize * 4.4f);

        g.setColour (juce::Colour::fromFloatRGBA (0.95f, 0.98f, 1.0f, 0.45f * brightness));
        g.fillEllipse (x - particleSize * 0.5f, y - particleSize * 0.5f, particleSize, particleSize);
    }
}

void MorphMatchAudioProcessorEditor::MorphFieldComponent::timerCallback()
{
    animationPhase += 0.0125f;
    repaint();
}

MorphMatchAudioProcessorEditor::MorphMatchAudioProcessorEditor (MorphMatchAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      morphField (p)
{
    setSize (920, 560);
    setOpaque (true);

    panelToggle.onClick = [this]
    {
        drawerOpen = ! drawerOpen;
        updateDrawerVisibility();
        resized();
    };
    styleButton (panelToggle, true);
    addAndMakeVisible (panelToggle);

    styleButton (toneButton);
    styleButton (widthButton);
    styleButton (bothButton, true);

    toneButton.onClick = [this] { setMode (MorphMatchAudioProcessor::MorphMode::tone); };
    widthButton.onClick = [this] { setMode (MorphMatchAudioProcessor::MorphMode::width); };
    bothButton.onClick = [this] { setMode (MorphMatchAudioProcessor::MorphMode::both); };

    addAndMakeVisible (morphField);
    addAndMakeVisible (morphSlider);
    addAndMakeVisible (morphValueLabel);

    morphSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    morphSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    morphSlider.setRange (0.0, 1.0, 0.001);
    morphSlider.setColour (juce::Slider::trackColourId, cyanGlow.withAlpha (0.9f));
    morphSlider.setColour (juce::Slider::thumbColourId, brightText);
    morphSlider.setColour (juce::Slider::backgroundColourId, juce::Colour::fromRGB (25, 39, 51));

    morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.getValueTreeState(), "morph", morphSlider);

    drawerPanel.setInterceptsMouseClicks (false, true);
    addAndMakeVisible (drawerPanel);

    addAndMakeVisible (toneButton);
    addAndMakeVisible (widthButton);
    addAndMakeVisible (bothButton);
    addAndMakeVisible (importReferenceButton);
    addAndMakeVisible (captureReferenceButton);
    addAndMakeVisible (clearReferenceButton);
    addAndMakeVisible (referenceStateLabel);
    addAndMakeVisible (drawerInfoLabel);

    styleButton (importReferenceButton);
    styleButton (captureReferenceButton);
    styleButton (clearReferenceButton);

    importReferenceButton.onClick = [this]
    {
        juce::FileChooser chooser ("Import Reference Track", {}, "*.wav;*.aiff;*.mp3;*.flac");
        if (chooser.browseForFileToOpen())
            audioProcessor.importReferenceFile (chooser.getResult());
        refreshReferenceState();
    };

    captureReferenceButton.onClick = [this]
    {
        audioProcessor.captureReferenceFromInput();
        refreshReferenceState();
    };

    clearReferenceButton.onClick = [this]
    {
        audioProcessor.clearReference();
        refreshReferenceState();
    };

    referenceStateLabel.setFont (juce::FontOptions { 13.0f, juce::Font::bold });
    referenceStateLabel.setColour (juce::Label::textColourId, brightText);
    referenceStateLabel.setJustificationType (juce::Justification::centredLeft);

    drawerInfoLabel.setFont (juce::FontOptions { 11.5f });
    drawerInfoLabel.setColour (juce::Label::textColourId, dimText);
    drawerInfoLabel.setJustificationType (juce::Justification::topLeft);
    drawerInfoLabel.setText ("Tone = spectral/tonal morph\nWidth = stereo-field morph\nBoth = tone + width\n\n0% preserves source\n100% approaches reference model", juce::dontSendNotification);

    morphValueLabel.setFont (juce::FontOptions { 12.0f, juce::Font::bold });
    morphValueLabel.setColour (juce::Label::textColourId, brightText);
    morphValueLabel.setJustificationType (juce::Justification::centred);

    updateModeButtons();
    updateDrawerVisibility();
    refreshReferenceState();

    startTimerHz (24);
}

void MorphMatchAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);

    if (drawerOpen)
    {
        auto drawerBounds = getLocalBounds().removeFromRight (300).toFloat().reduced (10.0f);
        g.setColour (panelColour);
        g.fillRoundedRectangle (drawerBounds, 12.0f);
    }

    g.setColour (brightText.withAlpha (0.8f));
    g.setFont (juce::FontOptions { 12.0f });
    g.drawText ("Morph", morphSlider.getX(), morphSlider.getY() - 18, 80, 16, juce::Justification::left);
}

void MorphMatchAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();

    constexpr int toggleSize = 26;
    panelToggle.setBounds (getWidth() - toggleSize - 12, 12, toggleSize, toggleSize);

    const auto drawerWidth = drawerOpen ? 300 : 0;
    auto mainBounds = bounds.withTrimmedRight (drawerWidth).reduced (10);

    morphField.setBounds (mainBounds.withTrimmedBottom (84));

    auto sliderArea = mainBounds.removeFromBottom (62).reduced (8, 8);
    morphSlider.setBounds (sliderArea.removeFromLeft (juce::jmax (260, sliderArea.getWidth() - 100)).reduced (12, 12));
    morphValueLabel.setBounds (sliderArea.reduced (8, 8));

    if (drawerOpen)
    {
        auto drawerBounds = bounds.removeFromRight (drawerWidth).reduced (20, 24);

        auto modeRow = drawerBounds.removeFromTop (34);
        toneButton.setBounds (modeRow.removeFromLeft (80).reduced (2));
        widthButton.setBounds (modeRow.removeFromLeft (80).reduced (2));
        bothButton.setBounds (modeRow.removeFromLeft (80).reduced (2));

        drawerBounds.removeFromTop (10);
        referenceStateLabel.setBounds (drawerBounds.removeFromTop (26));

        drawerBounds.removeFromTop (8);
        importReferenceButton.setBounds (drawerBounds.removeFromTop (32));
        drawerBounds.removeFromTop (6);
        captureReferenceButton.setBounds (drawerBounds.removeFromTop (32));
        drawerBounds.removeFromTop (6);
        clearReferenceButton.setBounds (drawerBounds.removeFromTop (32));
        drawerBounds.removeFromTop (12);

        drawerInfoLabel.setBounds (drawerBounds.removeFromTop (145));
    }
    else
    {
        toneButton.setBounds (0, 0, 0, 0);
        widthButton.setBounds (0, 0, 0, 0);
        bothButton.setBounds (0, 0, 0, 0);
        importReferenceButton.setBounds (0, 0, 0, 0);
        captureReferenceButton.setBounds (0, 0, 0, 0);
        clearReferenceButton.setBounds (0, 0, 0, 0);
        referenceStateLabel.setBounds (0, 0, 0, 0);
        drawerInfoLabel.setBounds (0, 0, 0, 0);
    }
}

void MorphMatchAudioProcessorEditor::timerCallback()
{
    const auto morphPercent = static_cast<int> (std::round (audioProcessor.getMorphAmount() * 100.0f));
    morphValueLabel.setText (juce::String (morphPercent) + "%", juce::dontSendNotification);

    updateModeButtons();
    refreshReferenceState();
}

void MorphMatchAudioProcessorEditor::styleButton (juce::Button& button, bool active)
{
    button.setColour (juce::TextButton::buttonColourId,
                      active ? juce::Colour::fromRGBA (56, 112, 131, 220)
                             : juce::Colour::fromRGBA (26, 45, 58, 190));
    button.setColour (juce::TextButton::buttonOnColourId, juce::Colour::fromRGBA (66, 126, 147, 220));
    button.setColour (juce::TextButton::textColourOffId, brightText);
    button.setColour (juce::TextButton::textColourOnId, brightText);
}

void MorphMatchAudioProcessorEditor::updateDrawerVisibility()
{
    const auto visible = drawerOpen;
    toneButton.setVisible (visible);
    widthButton.setVisible (visible);
    bothButton.setVisible (visible);
    importReferenceButton.setVisible (visible);
    captureReferenceButton.setVisible (visible);
    clearReferenceButton.setVisible (visible);
    referenceStateLabel.setVisible (visible);
    drawerInfoLabel.setVisible (visible);

    panelToggle.setButtonText (drawerOpen ? "×" : "☰");
}

void MorphMatchAudioProcessorEditor::updateModeButtons()
{
    const auto mode = audioProcessor.getMorphMode();
    styleButton (toneButton, mode == MorphMatchAudioProcessor::MorphMode::tone);
    styleButton (widthButton, mode == MorphMatchAudioProcessor::MorphMode::width);
    styleButton (bothButton, mode == MorphMatchAudioProcessor::MorphMode::both);
}

void MorphMatchAudioProcessorEditor::setMode (MorphMatchAudioProcessor::MorphMode mode)
{
    auto* param = audioProcessor.getValueTreeState().getParameter ("mode");
    if (param == nullptr)
        return;

    const auto idx = static_cast<float> (static_cast<int> (mode));
    const auto normalised = param->convertTo0to1 (idx);
    param->setValueNotifyingHost (normalised);
    updateModeButtons();
}

void MorphMatchAudioProcessorEditor::refreshReferenceState()
{
    const auto ref = audioProcessor.getReferenceModel();
    referenceStateLabel.setText ("Reference: " + ref.name, juce::dontSendNotification);
}
