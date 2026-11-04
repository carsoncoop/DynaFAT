#pragma once

#include <juce_audio_utils/gui/juce_AudioVisualiserComponent.h>
#include "PluginProcessor.h"
#include "DynaLookAndFeel.h"
#include "DynaComponents.h"
//#include "melatonin_inspector/melatonin_inspector.h"


class DetailedVisualiser final : public juce::AudioVisualiserComponent
{
public:
    using AudioVisualiserComponent::AudioVisualiserComponent;

    void paintChannel (juce::Graphics& g, juce::Rectangle<float> area,
                       const juce::Range<float>* levels, int numLevels, int nextSample) override
    {
        juce::Path p;
        getChannelAsPath (p, levels, numLevels, nextSample);

        //Transform the path before stroking so the line width isn't stretched by the vertical scaling
        p.applyTransform (juce::AffineTransform::fromTargetPoints (0.0f, -1.0f,              area.getX(), area.getY(),
                                                                   0.0f, 1.0f,               area.getX(), area.getBottom(),
                                                                   (float) numLevels, -1.0f, area.getRight(), area.getY()));
        g.fillPath (p);
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
};

//==============================================================================
//Layout and styling follow UI_DESIGN.md. Every control is bound to its parameter through an attachment;
//the processor reads all parameters (including on/off and routing) in processBlock.
class AudioPluginAudioProcessorEditor final : public juce::AudioProcessorEditor, juce::Timer
{
public:
    explicit AudioPluginAudioProcessorEditor (AudioPluginAudioProcessor&);
    ~AudioPluginAudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

    void timerCallback() override;

private:
    AudioPluginAudioProcessor& processorRef;

    //Declared before every component so it outlives them
    DynaLookAndFeel lookAndFeel;

    //Header------------------------------------------------------------------------------------------------------------
    juce::TextButton routingButton;
    std::unique_ptr<juce::ParameterAttachment> routingAttachment;
    DetailedVisualiser visual {1};
    Knob masterKnob;

    //Distortion--------------------------------------------------------------------------------------------------------
    juce::ToggleButton distortionButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment distortionButtonAttachment;
    juce::ComboBox algBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> algAttachment;
    Knob driveKnob, threshKnob, mixKnob, outputKnob;
    Stepper distortionPasses;
    juce::ToggleButton oversampleButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment oversampleButtonAttachment;

    //Multiband---------------------------------------------------------------------------------------------------------
    juce::ToggleButton compressorButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment compressorButtonAttachment;
    RangeBar threshRange;
    Knob ratioKnob, compAttackKnob, compReleaseKnob;
    Stepper compressorPasses;

    //Dynamics----------------------------------------------------------------------------------------------------------
    juce::ToggleButton envelopeButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment envelopeButtonAttachment;
    Knob dynamixKnob, envAttackKnob, envReleaseKnob;

    //Computed in resized(), used by paint()
    juce::Rectangle<int> headerArea, distortionCard, multibandCard, dynamicsCard;

    void setupPowerButton (juce::ToggleButton& button);
    void applyAlgorithmUI (int idx);
    void updateSectionDimming();

    //melatonin::Inspector inspector { *this };
};