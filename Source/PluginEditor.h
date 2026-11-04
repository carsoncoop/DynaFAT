#pragma once

#include <juce_audio_utils/gui/juce_AudioVisualiserComponent.h>
#include "PluginProcessor.h"
#include "Distortion.h"
#include "EnvelopeFollower.h"
#include "Compressor.h"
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

    juce::Label distortionHeader{"distortionHeader", "DISTORTION"};
    juce::Label compressionHeader{"compressionHeader", "COMPRESSION"};
    juce::Label envelopeHeader{"envelopeHeader", "DYNAMICS"};

    //Distortion
    juce::ToggleButton distortionButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment distortionButtonAttachment;

    juce::TextButton algButton;

    juce::Slider satSlider;
    juce::Slider threshSlider;
    juce::Slider outputSlider;
    juce::Slider mixSlider;

    juce::Label satLabel{"Drive Label", "Drive"};
    juce::Label threshLabel{"Thresh Label", "Thresh"};
    juce::Label outputLabel{"Output Label", "Output"};
    juce::Label mixLabel{"Mix Label", "Mix"};
    juce::AudioProcessorValueTreeState::SliderAttachment satSliderAttachment;
    juce::AudioProcessorValueTreeState::SliderAttachment threshSliderAttachment;
    juce::AudioProcessorValueTreeState::SliderAttachment outputSliderAttachment;
    juce::AudioProcessorValueTreeState::SliderAttachment mixSliderAttachment;

    juce::Slider distortionPassesSlider;
    juce::Label distortionPassesLabel{"distortionPasses", "Passes"};
    juce::AudioProcessorValueTreeState::SliderAttachment distortionPassesSliderAttachment;

    juce::ToggleButton oversampleButton{"Oversample"};
    juce::AudioProcessorValueTreeState::ButtonAttachment oversampleButtonAttachment;

    DetailedVisualiser visual {1};


    //Compressor
    juce::ToggleButton compressorButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment compressorButtonAttachment;

    juce::Slider compThreshHighSlider, compThreshLowSlider, compRatioSlider, compAttackSlider, compReleaseSlider;
    juce::AudioProcessorValueTreeState::SliderAttachment
        compThreshHighSliderAttachment,
        compThreshLowSliderAttachment,
        compRatioSliderAttachment,
        compAttackSliderAttachment,
        compReleaseSliderAttachment;
    juce::Label compThreshHighLabel{"compThreshHighLabel", "High Thresh"};
    juce::Label compThreshLowLabel{"compThreshLowLabel", "Low Thresh"};
    juce::Label compRatioLabel{"compRatioLabel", "Ratio"};
    juce::Label compAttackLabel{"compAttackLabel", "Attack"};
    juce::Label compReleaseLabel{"compReleaseLabel", "Release"};

    juce::Slider compressorPassesSlider;
    juce::Label compressorPassesLabel{"compressorPasses", "Passes"};
    juce::AudioProcessorValueTreeState::SliderAttachment compressorPassesSliderAttachment;


    //Envelope Follower
    juce::ToggleButton envelopeButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment envelopeButtonAttachment;

    juce::Slider envAttackSlider, envReleaseSlider, envDynamixSlider;
    juce::AudioProcessorValueTreeState::SliderAttachment envAttackSliderAttachment, envReleaseSliderAttachment, envDynamixSliderAttachment;

    juce::Label envAttackLabel{"envAttackLabel", "Attack"};
    juce::Label envReleaseLabel{"envReleaseLabel", "Release"};
    juce::Label envDynamixLabel{"envDynamixLabel", "DynaMix"};

    //General
    juce::Slider masterGainSlider;
    juce::AudioProcessorValueTreeState::SliderAttachment masterGainSliderAttachment;

    juce::Label masterGainLabel{"masterGain", "Master Vol."};

    juce::TextButton routingButton;

    //Text choice button attachments
    juce::ComboBox algBox, routingBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> algAttachment, routingAttachment;
    void applyAlgorithmUI (int idx);



    //Filter
    /*juce::TextButton filterTypeButton;
    juce::ToggleButton preButton;
    juce::ToggleButton postButton;
    juce::ToggleButton offButton;

    juce::AudioProcessorValueTreeState::SliderAttachment cutoffSliderAttachment;
    juce::AudioProcessorValueTreeState::SliderAttachment resoSliderAttachment;

    juce::Slider cutoffSlider;
    juce::Slider resoSlider;

    juce::Label cutoffLabel{"Cutoff Label", "Cutoff (Hz)"};
    juce::Label resoLabel{"Resonance Label", "Res/Q"};
    juce::Label preLabel{"Pre Label", "Pre"};
    juce::Label postLabel{"Post Label", "Post"};
    juce::Label offLabel{"Off Label", "Off"};*/
    //melatonin::Inspector inspector { *this };
};

