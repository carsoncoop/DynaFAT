#include "Distortion.h"

Distortion::Distortion(){}


DistortionType Distortion::getDistortionType() const {
    return distortionAlg;
}

void Distortion::setDrive(const float drive_) {
    smoothedDrive.setTargetValue(drive_);
}

void Distortion::setThresh(const float thresh_) {
    smoothedThresh.setTargetValue(thresh_);
}

void Distortion::setMix(const float mix_) {
    smoothedMix.setTargetValue(mix_);
}

void Distortion::setOutput(const float output_) {
    smoothedOutput.setTargetValue(output_);
}

void Distortion::setNumPasses(int passes_) {
    passes = passes_;
}

void Distortion::setDistortionType(DistortionType type) {
    distortionAlg = type;
}

void Distortion::prepare (const juce::dsp::ProcessSpec& spec, const float drive, const float thresh, const float mix, const float output, const int numPasses)
{
    constexpr double rampSeconds = 0.02;

    //Allocating here is fine: prepare() runs from prepareToPlay, not the audio thread
    oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
        spec.numChannels, oversamplingOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
        true,   //max quality filters
        true);  //integer latency, so it can be reported to the host exactly
    oversampler->initProcessing(spec.maximumBlockSize);
    oversampler->reset();
    oversamplingFactor = static_cast<int>(oversampler->getOversamplingFactor());

    //Bypass path delay, matched to the oversampling latency
    const int latency = juce::roundToInt(oversampler->getLatencyInSamples());
    bypassDelay.prepare(spec);
    bypassDelay.setMaximumDelayInSamples(juce::jmax(1, latency));
    bypassDelay.setDelay(static_cast<float>(latency));
    bypassDelay.reset();
    wasOversampling = oversamplingEnabled;

    //Smoothers tick once per OVERSAMPLED sample, so they need the oversampled rate
    sampleRate = static_cast<float>(spec.sampleRate);
    const double osRate = spec.sampleRate * oversamplingFactor;

    smoothedDrive.reset(osRate, rampSeconds);
    smoothedThresh.reset(osRate, rampSeconds);
    smoothedOutput.reset(osRate, rampSeconds);
    smoothedMix.reset(osRate, rampSeconds);

    // Jump straight to the starting values, no ramp
    smoothedDrive.setCurrentAndTargetValue(drive);
    smoothedThresh.setCurrentAndTargetValue(thresh);
    smoothedOutput.setCurrentAndTargetValue(output);
    smoothedMix.setCurrentAndTargetValue(mix);

    passes = numPasses;

    hold.fill (0.0f);
    holdCounter = 0;
}

void Distortion::distProcess (juce::AudioBuffer<float>& buffer){

        juce::dsp::AudioBlock<float> block (buffer);

        //On toggle, clear the history of the path being switched to so stale samples aren't heard
        if (oversamplingEnabled != wasOversampling) {
            oversampler->reset();
            bypassDelay.reset();
            holdCounter = 0;
            wasOversampling = oversamplingEnabled;
        }

        if (oversamplingEnabled) {
            //Upsample: upBlock has oversamplingFactor times as many samples as buffer
            auto upBlock = oversampler->processSamplesUp (block);
            processDistortion (upBlock, oversamplingFactor, 1);
            //Filter out everything above the original Nyquist and write back into buffer
            oversampler->processSamplesDown (block);
        }
        else {
            //Smoothers run at the oversampled rate, so step them oversamplingFactor times per base-rate sample
            processDistortion (block, 1, oversamplingFactor);
            //Delay by the oversampling latency so the plugin's total latency is the same in both modes
            bypassDelay.process (juce::dsp::ProcessContextReplacing<float> (block));
        }
}

void Distortion::processDistortion (juce::dsp::AudioBlock<float> block, const int holdScale, const int smootherStep){

        const int numSamples = static_cast<int> (block.getNumSamples());
        const int numChannels = static_cast<int> (block.getNumChannels());

        for (int s = 0; s < numSamples; s++){

            const float drive = smoothedDrive.skip (smootherStep);
            const float thresh = smoothedThresh.skip (smootherStep);
            const float mix = smoothedMix.skip (smootherStep);
            const float output = smoothedOutput.skip (smootherStep);

            //Scaled by holdScale so the hold time (in ms) is the same whether or not we're oversampling
            const int holdLength = juce::jmax (1, static_cast<int> (juce::Decibels::gainToDecibels (drive))) * holdScale;
            const bool captureSample = (holdCounter == 0);

            for (int c = 0; c < numChannels; c++) {
                const float dry = block.getSample (c, s);
                float signal = dry;

                //Each pass distorts the previous pass's output. Output gain and mix are applied once, after all passes.
                for (int p = 0; p < passes; p++) {
                switch (distortionAlg)
                {
                    case SoftClip:{
                        // signal = thresh * std::tanh ((signal * drive) / thresh);
                        // break;
                        const float z = juce::jlimit (-juce::MathConstants<float>::halfPi,
                                   juce::MathConstants<float>::halfPi,
                                   signal * drive / thresh);
                        const float z2 = z * z;
                        signal = thresh * z * (1.0f - z2 * (1.0f / 6.0f - z2 * (1.0f / 120.0f - z2 / 5040.0f)));
                        break;
                    }
                    case HardClip: {
                        signal = juce::jlimit (-thresh, thresh, signal * drive);
                        break;
                    }
                    case Foldback:
                        signal = std::abs (std::abs (std::fmod ((signal * drive) - thresh, 4.0f * thresh)) - 2.0f * thresh) - thresh;
                        break;

                    case Downsample:
                        if (captureSample)
                            hold[c] = signal;
                        signal = hold[c];
                        break;
                }
                }

                signal *= output;
                block.setSample (c, s, dry * (1.0f - mix / 100.0f) + mix / 100.0f * signal);
            }
            if (++holdCounter >= holdLength)
                holdCounter = 0;
    }
}