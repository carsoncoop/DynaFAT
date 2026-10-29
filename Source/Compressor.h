//Use followEnv on pre- and post-sample. Then, processedSample *= computeCorrectionGain(...)
#pragma once
#include <array>
#include <vector>
#include <juce_dsp/juce_dsp.h>

class Compressor {
    double sampleRate = 44100.0f;
    unsigned int numChannels = 2;

    //Each pass needs its own filter and envelope state.
    static constexpr int maxPasses = 4;

    //2d arrays flattened to 1d. To access elements: myArray[(channelNum * 8) + bandNum]
    //Arrays are initialized to the maximum possible size (8 channels, and 3 bands). Usually only 1 or 2 channels are used.
    //One envelope array per pass: envByPass[passIndex][(channelNum * 8) + bandNum]
    std::array<std::array<float, 8 * 3>, maxPasses> envByPass = {};
    std::array<float, 8 * 3> smoothedGainDbChannelByBand = {};

    static constexpr int numBands = 3;
    std::array<juce::AudioBuffer<float>, numBands> bandBuffers;

    juce::SmoothedValue<float> smoothedCompThreshHigh;
    juce::SmoothedValue<float> smoothedCompThreshLow;
    juce::SmoothedValue<float> smoothedCompRatio;
    juce::SmoothedValue<float> smoothedCompAttack;
    juce::SmoothedValue<float> smoothedCompRelease;

    //Per-sample parameter values, updated once per sample in advanceParameters()
    float currentThreshHigh = 0.0f;
    float currentThreshLow = 0.0f;
    float currentRatio = 1.0f;
    float envAttackCoeff = 1.0f;
    float envReleaseCoeff = 1.0f;

    int passes = 1;

    bool activated = true;

    //Band splitting (middle band is created later). One set of crossovers per pass.
    std::array<juce::dsp::LinkwitzRileyFilter<float>, maxPasses> lowCrossoverWide;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, maxPasses> highCrossoverWide;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, maxPasses> lowCrossoverNarrow;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, maxPasses> highCrossoverNarrow;

    enum BandIndex {
        lowBand = 0,
        midBand = 1,
        highBand = 2
    };

public:
    void prepare(const juce::dsp::ProcessSpec& spec, float envAttackMs, float envReleaseMs,
                float thresh_dB_high, float thresh_dB_low, int passes_, float ratio);

    //Envelope of the first pass
    std::array<float, 8 * 3> getEnvPerChannel() const { return envByPass[0]; }

    void setActivation(const bool status) {activated = status;}
    bool getActivation() const {return activated;}

    //attack/release for envelope measurements
    void setEnvAttack(float envAttackMs);
    void setEnvRelease(float envReleaseMs);

    //ratio & thresh
    void setRatio(float ratio);
    void setThreshHigh(float thresh_dB_high);
    void setThreshLow(float thresh_dB_low);
    void setNumPasses(int passes);

    //Advance all smoothed parameters by one sample. Call once per sample, before processing any channel.
    void advanceParameters();

    void followEnv (float inputSample, int channelIndex, int bandIndx, int passIndex);

    // Compute the correction gain (returns linear multiplier)
    //Do math in dB
    [[nodiscard]] float computeGainChange (int channelIndex, int bandIndex, int passIndex);

    float compProcessSample(float inputSample, int channelIndex);
};
