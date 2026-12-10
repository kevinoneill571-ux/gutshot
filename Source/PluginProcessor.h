#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

class GutshotProcessor : public juce::AudioProcessor
{
public:
    GutshotProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Peak levels for the editor's meters (written by audio thread, swapped out by UI).
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f };

private:
    void updateFilters();

    std::atomic<float>* pDrive; std::atomic<float>* pStyle; std::atomic<float>* pFb;
    std::atomic<float>* pAuto;  std::atomic<float>* pLow;   std::atomic<float>* pHigh;
    std::atomic<float>* pTone;  std::atomic<float>* pThump; std::atomic<float>* pMix;
    std::atomic<float>* pOut;

    using Filter = juce::dsp::IIR::Filter<float>;
    using Coefs  = juce::dsp::IIR::Coefficients<float>;
    using ACoefs = juce::dsp::IIR::ArrayCoefficients<float>;

    struct Stage
    {
        Coefs::Ptr coefs = new Coefs (1, 0, 0, 1, 0, 0);
        std::array<Filter, 2> f;
        float last = -1.0f; // cache key, so coefficients only change when a value does
        void init() { for (auto& x : f) { x.coefficients = coefs; x.reset(); } }
        float process (int ch, float s) noexcept { return f[(size_t) ch].processSample (s); }
    };

    Stage tiltLo, tiltHi, styleEq, bite, dcBlock, lowCut, highCut, styleLp, sub;
    bool lowCutOn = false, highCutOn = false;
    int lastStyle = -1;

    juce::dsp::Oversampling<float> oversampling { 2, 2,
        juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 8192 };
    juce::AudioBuffer<float> dryBuf;

    juce::SmoothedValue<float> gainS, mixS, outS, compS, thumpS;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GutshotProcessor)
};
