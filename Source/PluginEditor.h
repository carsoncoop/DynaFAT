#pragma once

#include <array>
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
//The whole UI, laid out at a fixed base size. The editor scales it to the window size with a transform,
//so nothing in here needs to know the current scale. Every control is bound to its parameter through an
//attachment; the processor reads all parameters (including on/off and routing) in processBlock.
class DynaPanel final : public juce::Component, private juce::Timer
{
public:
    explicit DynaPanel (AudioPluginAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    //Unscaled height: taller while the advanced drawer is open
    int getBaseHeight() const;
    bool isAdvancedOpen() const { return advancedButton.getToggleState(); }

    //Called after the user opens or closes the advanced drawer, so the editor can resize the window
    std::function<void()> onAdvancedToggled;

private:
    void timerCallback() override;

    AudioPluginAudioProcessor& processorRef;

    //Header------------------------------------------------------------------------------------------------------------
    DetailedVisualiser visual {1};
    Knob masterKnob;
    juce::ToggleButton advancedButton;

    //Distortion--------------------------------------------------------------------------------------------------------
    juce::ToggleButton distortionButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment distortionButtonAttachment;
    juce::ComboBox algBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> algAttachment;
    Knob driveKnob, mixKnob, outputKnob;
    Stepper distortionPasses;

    //Multiband---------------------------------------------------------------------------------------------------------
    juce::ToggleButton compressorButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment compressorButtonAttachment;
    Knob ratioKnob;
    Stepper compressorPasses;

    //Dynamics----------------------------------------------------------------------------------------------------------
    juce::ToggleButton envelopeButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment envelopeButtonAttachment;
    Knob dynamixKnob;

    //Advanced drawer---------------------------------------------------------------------------------------------------
    juce::TextButton routingButton;
    std::unique_ptr<juce::ParameterAttachment> routingAttachment;
    Knob threshKnob;
    juce::ToggleButton oversampleButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment oversampleButtonAttachment;
    RangeBar threshRange;
    Knob compAttackKnob, compReleaseKnob;
    Knob envAttackKnob, envReleaseKnob, envCurveKnob;

    //Computed in resized(), used by paint()
    juce::Rectangle<int> headerArea, distortionCard, multibandCard, dynamicsCard;
    juce::Rectangle<int> drawerTitleArea, routingLabelArea, distortionDrawer, multibandDrawer, dynamicsDrawer;

    std::array<juce::Component*, 9> drawerComponents();
    void setAdvancedOpen (bool open);
    void setupPowerButton (juce::ToggleButton& button);
    void applyAlgorithmUI (int idx);
    void updateSectionDimming();
};

//==============================================================================
//Owns the look and feel and scales the panel to the window. The window keeps the panel's aspect ratio,
//and its scale is saved with the plugin state so it reopens at the same size.
class AudioPluginAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AudioPluginAudioProcessorEditor (AudioPluginAudioProcessor&);
    ~AudioPluginAudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateSizeLimits();
    void setScale (float scale);

    AudioPluginAudioProcessor& processorRef;

    //Declared before the panel so it outlives every component
    DynaLookAndFeel lookAndFeel;
    DynaPanel panel;

    //melatonin::Inspector inspector { *this };
};
