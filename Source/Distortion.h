#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <memory>

enum DistortionType {
    SoftClip,
    HardClip,
    Foldback,
    Downsample
};

class Distortion {
    float sampleRate = 44100.0f;

    //Downsample variables
    std::array<float, 8> hold = {0.0f};
    int holdCounter = 0;

    juce::SmoothedValue<float> smoothedDrive;
    juce::SmoothedValue<float> smoothedThresh;
    juce::SmoothedValue<float> smoothedOutput;
    juce::SmoothedValue<float> smoothedMix;


    int passes = 1;

    DistortionType distortionAlg = SoftClip;

    bool activated = true;

    //Oversampling
    static constexpr size_t oversamplingOrder = 2;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    int oversamplingFactor = 1;
    bool oversamplingEnabled = true;
    bool wasOversampling = true;

    //When oversampling is off, delays the signal by the oversampling latency so total latency never changes
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> bypassDelay;

    //Runs the distortion algorithm over a block at whatever rate the block is at.
    //holdScale: multiplier on Downsample hold length. smootherStep: smoother steps per sample.
    void processDistortion(juce::dsp::AudioBlock<float> block, int holdScale, int smootherStep);

public:
    Distortion();

    void setActivation(const bool status) {activated = status;}
    bool getActivation() const {return activated;}

    [[nodiscard]] DistortionType getDistortionType() const;
    void setDrive(float drive_);
    void setThresh(float thresh_);
    void setMix(float mix_);
    void setOutput(float output_);
    void setNumPasses(int passes_);
    void setDistortionType(DistortionType type);
    void setOversampling(const bool enabled) {oversamplingEnabled = enabled;}
    void prepare(const juce::dsp::ProcessSpec& spec, float drive, float thresh, float mix, float output, int numPasses);
    void distProcess(juce::AudioBuffer<float>& buffer);

    //Latency (in base-rate samples) introduced by the oversampling filters. Report this to the host.
    [[nodiscard]] float getLatencyInSamples() const {
        return oversampler ? oversampler->getLatencyInSamples() : 0.0f;
    }
};
