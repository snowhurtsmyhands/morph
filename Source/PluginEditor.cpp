#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const auto backgroundColour = juce::Colour::fromRGB (6, 13, 20);
    const auto panelColour      = juce::Colour::fromRGBA (11, 21, 31, 210);
    const auto lineColour       = juce::Colour::fromRGB (120, 150, 170);
    const auto cyanGlow         = juce::Colour::fromRGB (82, 225, 255);
    const auto violetGlow       = juce::Colour::fromRGB (138, 92, 255);
    const auto dimText          = juce::Colour::fromRGB (108, 127, 145);
    const auto brightText       = juce::Colour::fromRGB (216, 228, 236);
}

MorphMatchAudioProcessorEditor::MorphFieldComponent::MorphFieldComponent (MorphMatchAudioProcessor& p)
    : processor (p)
{
    juce::Random rng;
    particles.reserve (180);

    for (int i = 0; i < 180; ++i)
    {
        Particle particle;
        particle.base = { rng.nextFloat(), rng.nextFloat() };
        particle.phase = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        particle.speed = juce::jmap (rng.nextFloat(), 0.2f, 1.0f);
        particle.size  = juce::jmap (rng.nextFloat(), 0.8f, 2.2f);
        particles.push_back (particle);
    }

    startTimerHz (30);
}

juce::Path MorphMatchAudioProcessorEditor::MorphFieldComponent::buildCurve (juce::Rectangle<float> area,
                                                                             float amount,
                                                                             float bias) const
{
    juce::Path path;
    const int points = 90;

    for (int i = 0; i < points; ++i)
    {
        const auto t = static_cast<float> (i) / static_cast<float> (points - 1);
        const auto x = area.getX() + t * area.getWidth();

        const auto lowSlope   = 0.18f + (0.08f * bias);
        const auto midDip     = std::sin ((t * 2.8f + 0.15f + bias) * juce::MathConstants<float>::pi) * 0.10f;
        const auto highBend   = std::pow (t, 2.8f) * (0.42f + 0.08f * amount);
        const auto motionTerm = std::sin (t * 8.0f + animationPhase * (0.7f + bias)) * 0.012f;

        const auto yNorm = juce::jlimit (0.08f, 0.95f,
            0.22f + lowSlope + (t * 0.20f) + highBend + midDip + motionTerm - (amount * 0.13f));
        const auto y = area.getY() + yNorm * area.getHeight();

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    return path;
}

void MorphMatchAudioProcessorEditor::MorphFieldComponent::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (18.0f, 12.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour::fromRGBA (18, 28, 38, 120),
                                             area.getTopLeft(),
                                             juce::Colour::fromRGBA (4, 10, 16, 0),
                                             area.getBottomRight(),
                                             false));
    g.fillRoundedRectangle (area, 14.0f);

    const auto morph = processor.getMorphAmount();
    const auto currentCurve = buildCurve (area, morph * 0.35f, 0.0f);
    const auto targetCurve  = buildCurve (area, 1.0f, 0.38f);
    const auto mergedCurve  = buildCurve (area, juce::jmap (morph, 0.0f, 1.0f, 0.15f, 1.0f), 0.18f);

    for (int i = 0; i < 5; ++i)
    {
        const auto alpha = juce::jmap (static_cast<float> (i), 0.0f, 4.0f, 0.10f, 0.0f);
        g.setColour (cyanGlow.withAlpha (alpha));
        g.strokePath (targetCurve, juce::PathStrokeType (4.5f + static_cast<float> (i) * 3.0f,
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
    }

    g.setColour (cyanGlow.withAlpha (0.85f));
    g.strokePath (targetCurve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (lineColour.withAlpha (0.78f));
    g.strokePath (currentCurve, juce::PathStrokeType (1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (violetGlow.withAlpha (0.35f * morph));
    g.strokePath (mergedCurve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto spread = juce::jmap (morph, 0.0f, 1.0f, 0.06f, 0.34f);
    const auto centerX = area.getCentreX();
    const auto centerY = area.getCentreY();

    for (const auto& particle : particles)
    {
        const auto oscillation = std::sin (animationPhase * particle.speed + particle.phase);
        const auto pulse       = std::cos (animationPhase * 0.65f + particle.phase * 0.5f);
        const auto x = centerX + (particle.base.x - 0.5f) * area.getWidth() * spread
                        + oscillation * 10.0f + (particle.base.y - 0.5f) * morph * 18.0f;
        const auto y = area.getY() + particle.base.y * area.getHeight() + pulse * 6.0f;

        const auto glow = juce::jlimit (0.05f, 0.95f, 0.12f + morph * 0.55f + (particle.base.y * 0.12f));
        const auto size = particle.size + morph * 1.25f;

        g.setColour (juce::Colour::fromFloatRGBA (0.38f + morph * 0.18f, 0.9f, 1.0f, glow * 0.36f));
        g.fillEllipse (x - size * 2.0f, y - size * 2.0f, size * 4.0f, size * 4.0f);
        g.setColour (juce::Colour::fromFloatRGBA (0.95f, 1.0f, 1.0f, glow * 0.75f));
        g.fillEllipse (x - size * 0.5f, y - size * 0.5f, size, size);
    }

    g.setColour (brightText.withAlpha (0.9f));
    g.setFont (juce::FontOptions { 14.0f, juce::Font::bold });
    g.drawText ("MORPH FIELD", area.removeFromTop (24.0f), juce::Justification::centredTop, false);
}

void MorphMatchAudioProcessorEditor::MorphFieldComponent::resized()
{
}

void MorphMatchAudioProcessorEditor::MorphFieldComponent::timerCallback()
{
    animationPhase += 0.042f;
    repaint();
}

MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::ReferenceSelectionComponent()
{
    setInterceptsMouseClicks (true, false);
}

juce::Rectangle<float> MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::getWaveArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 14.0f).withTrimmedTop (22.0f).withTrimmedBottom (18.0f);
}

juce::Rectangle<float> MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::getSelectionBounds() const
{
    auto area = getWaveArea();
    return { area.getX() + selectionStart * area.getWidth(), area.getY(), (selectionEnd - selectionStart) * area.getWidth(), area.getHeight() };
}

float MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::xToNorm (float x) const
{
    auto area = getWaveArea();
    return juce::jlimit (0.0f, 1.0f, (x - area.getX()) / juce::jmax (1.0f, area.getWidth()));
}

void MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::paint (juce::Graphics& g)
{
    auto area = getWaveArea();

    g.setColour (panelColour);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 14.0f);

    g.setColour (dimText.withAlpha (0.8f));
    g.setFont (juce::FontOptions { 12.0f });
    g.drawText ("REFERENCE CAPTURE", 18, 6, 180, 18, juce::Justification::left);

    g.setColour (juce::Colour::fromRGBA (18, 52, 68, 180));
    g.fillRoundedRectangle (area, 8.0f);

    juce::Path waveform;
    const int points = 150;
    for (int i = 0; i < points; ++i)
    {
        const auto t = static_cast<float> (i) / static_cast<float> (points - 1);
        const auto x = area.getX() + t * area.getWidth();
        const auto amplitude = (0.23f + 0.11f * std::sin (t * 12.0f) + 0.05f * std::sin (t * 33.0f))
                                * (1.0f - 0.35f * t);
        const auto y1 = area.getCentreY() - area.getHeight() * amplitude * 0.48f;
        const auto y2 = area.getCentreY() + area.getHeight() * amplitude * 0.48f;
        waveform.startNewSubPath (x, y1);
        waveform.lineTo (x, y2);
    }

    g.setColour (cyanGlow.withAlpha (0.20f));
    g.strokePath (waveform, juce::PathStrokeType (1.0f));

    auto selection = getSelectionBounds();
    g.setColour (cyanGlow.withAlpha (0.18f));
    g.fillRoundedRectangle (selection, 8.0f);

    g.setColour (cyanGlow.withAlpha (0.85f));
    g.drawRoundedRectangle (selection, 8.0f, 1.2f);

    const float handleWidth = 5.0f;
    auto leftHandle = juce::Rectangle<float> (selection.getX() - handleWidth * 0.5f, selection.getY(), handleWidth, selection.getHeight());
    auto rightHandle = juce::Rectangle<float> (selection.getRight() - handleWidth * 0.5f, selection.getY(), handleWidth, selection.getHeight());

    g.setColour (brightText.withAlpha (0.95f));
    g.fillRoundedRectangle (leftHandle, 2.0f);
    g.fillRoundedRectangle (rightHandle, 2.0f);

    g.setColour (dimText.withAlpha (0.7f));
    g.setFont (juce::FontOptions { 11.0f });
    g.drawText ("AUTO: full sound / SELECT: chorus, drop, phrase", 18, getHeight() - 20, 280, 16, juce::Justification::left);
}

void MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::resized()
{
}

void MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::mouseDown (const juce::MouseEvent& event)
{
    auto selection = getSelectionBounds();
    const auto x = event.position.x;
    const auto left = selection.getX();
    const auto right = selection.getRight();

    dragAnchor = xToNorm (x);
    startAtDrag = selectionStart;
    endAtDrag = selectionEnd;

    if (std::abs (x - left) < 10.0f)
        dragMode = DragMode::leftHandle;
    else if (std::abs (x - right) < 10.0f)
        dragMode = DragMode::rightHandle;
    else if (selection.contains (event.position))
        dragMode = DragMode::body;
    else
        dragMode = DragMode::none;
}

void MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::mouseDrag (const juce::MouseEvent& event)
{
    const auto current = xToNorm (event.position.x);
    const auto delta = current - dragAnchor;

    switch (dragMode)
    {
        case DragMode::leftHandle:
            selectionStart = juce::jlimit (0.0f, selectionEnd - 0.05f, startAtDrag + delta);
            break;
        case DragMode::rightHandle:
            selectionEnd = juce::jlimit (selectionStart + 0.05f, 1.0f, endAtDrag + delta);
            break;
        case DragMode::body:
        {
            const auto width = endAtDrag - startAtDrag;
            auto newStart = juce::jlimit (0.0f, 1.0f - width, startAtDrag + delta);
            selectionStart = newStart;
            selectionEnd = newStart + width;
            break;
        }
        case DragMode::none:
            break;
    }

    repaint();
}

void MorphMatchAudioProcessorEditor::ReferenceSelectionComponent::mouseDoubleClick (const juce::MouseEvent&)
{
    selectionStart = 0.42f;
    selectionEnd = 0.72f;
    repaint();
}

MorphMatchAudioProcessorEditor::MorphMatchAudioProcessorEditor (MorphMatchAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      morphField (p)
{
    setSize (920, 560);
    setOpaque (true);

    brandLabel.setText ("MORPH", juce::dontSendNotification);
    brandLabel.setColour (juce::Label::textColourId, brightText);
    brandLabel.setFont (juce::FontOptions { 28.0f, juce::Font::bold });
    brandLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (brandLabel);

    hintLabel.setText ("Reference tone + stereo field morphing", juce::dontSendNotification);
    hintLabel.setColour (juce::Label::textColourId, dimText);
    hintLabel.setFont (juce::FontOptions { 13.5f });
    hintLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (hintLabel);

    panelToggle.onClick = [this]
    {
        panelOpen = ! panelOpen;
        panelToggle.setButtonText (panelOpen ? ">" : "<");
        updatePanelVisibility();
        resized();
    };
    styleButton (panelToggle, true);
    addAndMakeVisible (panelToggle);

    styleButton (toneButton);
    styleButton (widthButton);
    styleButton (bothButton, true);

    addAndMakeVisible (toneButton);
    addAndMakeVisible (widthButton);
    addAndMakeVisible (bothButton);
    addAndMakeVisible (morphField);
    addAndMakeVisible (referenceSelection);

    morphSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    morphSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    morphSlider.setRange (0.0, 1.0, 0.001);
    morphSlider.setColour (juce::Slider::trackColourId, cyanGlow.withAlpha (0.75f));
    morphSlider.setColour (juce::Slider::thumbColourId, brightText);
    morphSlider.setColour (juce::Slider::backgroundColourId, juce::Colour::fromRGB (34, 48, 62));
    addAndMakeVisible (morphSlider);

    morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.getValueTreeState(), "morph", morphSlider);

    startTimerHz (24);
    updatePanelVisibility();
}

void MorphMatchAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);

    juce::ColourGradient bg (juce::Colour::fromRGB (10, 18, 28), 0.0f, 0.0f,
                             juce::Colour::fromRGB (3, 7, 12), 0.0f, static_cast<float> (getHeight()), false);
    bg.addColour (0.55, juce::Colour::fromRGB (7, 16, 24));
    g.setGradientFill (bg);
    g.fillRect (getLocalBounds());

    g.setColour (juce::Colour::fromRGBA (86, 239, 255, 18));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (8.0f), 18.0f, 1.0f);

    auto sliderBounds = morphSlider.getBounds().toFloat();
    g.setColour (brightText.withAlpha (0.92f));
    g.setFont (juce::FontOptions { 14.5f, juce::Font::bold });
    g.drawText ("MORPH", juce::roundToInt (sliderBounds.getX()), juce::roundToInt (sliderBounds.getY() - 22.0f), 90, 18, juce::Justification::left, false);

    g.setColour (dimText.withAlpha (0.95f));
    g.setFont (juce::FontOptions { 12.5f });
    g.drawText (juce::String (juce::roundToInt (morphSlider.getValue() * 100.0)) + "%",
                juce::roundToInt (sliderBounds.getRight() - 50.0f), juce::roundToInt (sliderBounds.getY() - 22.0f), 50, 18,
                juce::Justification::right, false);
}

void MorphMatchAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (18);
    auto header = bounds.removeFromTop (48);

    brandLabel.setBounds (header.removeFromLeft (160));
    hintLabel.setBounds (header.removeFromLeft (280));
    panelToggle.setBounds (getWidth() - 58, 18, 40, 28);

    auto topControls = bounds.removeFromTop (36);
    toneButton.setBounds (topControls.removeFromLeft (84));
    topControls.removeFromLeft (10);
    widthButton.setBounds (topControls.removeFromLeft (92));
    topControls.removeFromLeft (10);
    bothButton.setBounds (topControls.removeFromLeft (82));

    bounds.removeFromTop (8);

    auto mainField = bounds.removeFromTop (panelOpen ? 300 : 388);
    morphField.setBounds (mainField);

    bounds.removeFromTop (12);

    if (panelOpen)
    {
        referenceSelection.setBounds (bounds.removeFromTop (130));
        bounds.removeFromTop (14);
    }
    else
    {
        referenceSelection.setBounds (0, 0, 0, 0);
    }

    morphSlider.setBounds (bounds.removeFromTop (28).withTrimmedLeft (120).withTrimmedRight (120));
}

void MorphMatchAudioProcessorEditor::timerCallback()
{
    repaint (morphSlider.getBounds().expanded (0, 26));
}

void MorphMatchAudioProcessorEditor::styleButton (juce::Button& button, bool active)
{
    button.setColour (juce::TextButton::buttonColourId,
                      active ? cyanGlow.withAlpha (0.14f) : juce::Colour::fromRGBA (24, 34, 45, 180));
    button.setColour (juce::TextButton::buttonOnColourId,
                      cyanGlow.withAlpha (0.16f));
    button.setColour (juce::TextButton::textColourOffId,
                      active ? brightText : dimText.brighter (0.2f));
    button.setColour (juce::TextButton::textColourOnId,
                      brightText);
}

void MorphMatchAudioProcessorEditor::updatePanelVisibility()
{
    toneButton.setVisible (panelOpen);
    widthButton.setVisible (panelOpen);
    bothButton.setVisible (panelOpen);
    referenceSelection.setVisible (panelOpen);
}
