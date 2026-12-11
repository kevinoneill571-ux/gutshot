#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Saturation.h"

using namespace juce;

namespace
{
    String signedDb (float v)
    {
        if (std::abs (v) < 0.05f) return "0.0 dB";
        return (v > 0 ? "+" : "") + String (v, 1) + " dB";
    }
}

AudioProcessorValueTreeState::ParameterLayout GutshotProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    using Attr = AudioParameterFloatAttributes;

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 }, "Drive",
        NormalisableRange<float> (0.0f, 10.0f, 0.01f), 3.5f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Circuit",
        StringArray { "Tape", "Tube", "Iron", "FET", "Diode" }, 1));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "fingerblast", 1 }, "Slam It!", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "autogain", 1 }, "Auto Gain", true));

    NormalisableRange<float> lowR (20.0f, 500.0f, 0.1f);
    lowR.setSkewForCentre (100.0f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lowR, 20.0f,
        Attr().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));

    NormalisableRange<float> highR (1000.0f, 20000.0f, 1.0f);
    highR.setSkewForCentre (4472.0f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", highR, 20000.0f,
        Attr().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 19900.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone",
        NormalisableRange<float> (-6.0f, 6.0f, 0.01f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
            { return std::abs (v) < 0.05f ? String ("FLAT") : signedDb (v); })));

    auto pct = Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + "%"; });
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "thump", 1 }, "Thump",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pct));

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
        NormalisableRange<float> (-24.0f, 12.0f, 0.01f), 0.0f,
        Attr().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return signedDb (v); })));

    return l;
}

GutshotProcessor::GutshotProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GUTSHOT", createLayout())
{
    pDrive = apvts.getRawParameterValue ("drive");
    pStyle = apvts.getRawParameterValue ("style");
    pFb    = apvts.getRawParameterValue ("fingerblast");
    pAuto  = apvts.getRawParameterValue ("autogain");
    pLow   = apvts.getRawParameterValue ("lowcut");
    pHigh  = apvts.getRawParameterValue ("highcut");
    pTone  = apvts.getRawParameterValue ("tone");
    pThump = apvts.getRawParameterValue ("thump");
    pMix   = apvts.getRawParameterValue ("mix");
    pOut   = apvts.getRawParameterValue ("output");
}

bool GutshotProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void GutshotProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    oversampling.prepare (2, samplesPerBlock);
    oversampling.reset();
    const int latency = (int) std::ceil (oversampling.latencyInSamples());
    osPad = jlimit (0, 8, (int) std::lround ((latency - oversampling.latencyInSamples()) * oversampling.factor()));
    osPadState = {};
    setLatencySamples (latency);

    dsp::ProcessSpec spec { sampleRate, (uint32) samplesPerBlock, 2 };
    dryDelay.prepare (spec);
    dryDelay.setDelay ((float) latency);
    dryBuf.setSize (2, samplesPerBlock);

    for (auto* f : { &lowCut, &highCut })
        f->prepare (sampleRate, 2);
    cutsStarted = false;

    for (auto* s : { &tiltLo, &tiltHi, &styleEq, &bite, &dcBlock, &styleLp, &sub })
    {
        s->init();
        s->last = -12345.0f;
    }
    lastStyle = -1;
    *sub.coefs = ACoefs::makeLowPass (sr, 110.0f, 0.707f);

    gainS.reset (sampleRate * 4.0, 0.03);  // runs at the 4x oversampled rate
    for (auto* s : { &mixS, &outS, &compS, &thumpS })
        s->reset (sampleRate, 0.03);

    const bool fb = pFb->load() > 0.5f;
    const float g = sat::driveGain (pDrive->load(), fb);
    gainS.setCurrentAndTargetValue (g);
    compS.setCurrentAndTargetValue (pAuto->load() > 0.5f ? sat::autoGainComp (g) : 1.0f);
    mixS.setCurrentAndTargetValue (pMix->load() * 0.01f);
    outS.setCurrentAndTargetValue (Decibels::decibelsToGain (pOut->load()));
    thumpS.setCurrentAndTargetValue (pThump->load() * 0.01f);
}

void GutshotProcessor::updateFilters()
{
    const auto update = [] (Stage& st, float key, auto makeCoefs)
    {
        if (! exactlyEqual (key, st.last)) { *st.coefs = makeCoefs(); st.last = key; }
    };
    const double nyqSafe = sr * 0.45;

    const float tone = pTone->load();
    update (tiltLo, tone, [&] { return ACoefs::makeLowShelf  (sr, 250.0f, 0.707f, Decibels::decibelsToGain (-tone)); });
    update (tiltHi, tone, [&] { return ACoefs::makeHighShelf (sr, 3000.0f, 0.707f, Decibels::decibelsToGain (tone)); });

    const int style = jlimit (0, sat::numStyles - 1, (int) pStyle->load());
    const auto& info = sat::styles[style];
    update (styleEq, (float) style, [&] { return ACoefs::makePeakFilter (sr, info.eqFreq, info.eqQ, Decibels::decibelsToGain (info.eqGainDb)); });
    update (styleLp, (float) style, [&] { return ACoefs::makeLowPass (sr, (float) jmin ((double) info.postLowpass, nyqSafe), 0.5f); });

    const float fb = pFb->load() > 0.5f ? 1.0f : 0.0f;
    update (bite, fb, [&] { return ACoefs::makePeakFilter (sr, 1700.0f, 0.9f, Decibels::decibelsToGain (fb * 6.0f)); });

    // Fixed 20 Hz DC blocker. Thump no longer moves it: the saturated lows and their
    // harmonics stay in, and Thump only adds the clean sub on top (see processBlock).
    update (dcBlock, 20.0f, [&] { return ACoefs::makeHighPass (sr, 20.0f, 0.707f); });

    const float low = pLow->load();
    lowCutOn = low > 20.5f;
    lowCutHz = low;

    const float high = pHigh->load();
    highCutOn = high < 19900.0f;
    highCutHz = high;

    if (! cutsStarted)   // first block: start the cuts at their settings, without a glide
    {
        lowCut.reset (lowCutOn, lowCutHz);
        highCut.reset (highCutOn, highCutHz);
        cutsStarted = true;
    }
}

void GutshotProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int numCh = jmin (getTotalNumInputChannels(), buffer.getNumChannels(), 2);
    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
    if (numCh == 0 || n == 0)
        return;

    updateFilters();

    const bool fb = pFb->load() > 0.5f;
    const int style = jlimit (0, sat::numStyles - 1, (int) pStyle->load());
    const float g = sat::driveGain (pDrive->load(), fb);
    gainS.setTargetValue (g);
    compS.setTargetValue (pAuto->load() > 0.5f ? sat::autoGainComp (g) : 1.0f);
    mixS.setTargetValue (pMix->load() * 0.01f);
    outS.setTargetValue (Decibels::decibelsToGain (pOut->load()));
    thumpS.setTargetValue (pThump->load() * 0.01f);

    // Input meter
    float ip = 0.0f;
    for (int ch = 0; ch < numCh; ++ch)
        ip = jmax (ip, buffer.getMagnitude (ch, 0, n));
    inPeak.store (jmax (inPeak.load(), ip));

    // Dry path, delayed to line up with the oversampled wet path (no comb filtering on Mix).
    if (dryBuf.getNumSamples() < n)
        dryBuf.setSize (2, n, false, false, true);
    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* in = buffer.getReadPointer (ch);
        float* d = dryBuf.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            dryDelay.pushSample (ch, in[i]);
            d[i] = dryDelay.popSample (ch);
        }
    }

    // Pre-shaper colour: tone tilt, circuit EQ, FINGERBLAST bite
    for (int ch = 0; ch < numCh; ++ch)
    {
        float* x = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            float s = tiltLo.process (ch, x[i]);
            s = tiltHi.process (ch, s);
            s = styleEq.process (ch, s);
            x[i] = bite.process (ch, s);
        }
    }

    // Saturate at 4x to keep aliasing down
    float* const* os = oversampling.processUp (buffer.getArrayOfReadPointers(), numCh, n);
    const int osN = n * oversampling.factor();
    for (int i = 0; i < osN; ++i)
    {
        const float gg = gainS.getNextValue();
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* p = os[ch];
            p[i] = sat::shape (style, fb, p[i] * gg);
        }
    }
    if (osPad > 0)   // round the latency up to a whole base-rate sample
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto& z = osPadState[(size_t) ch];
            float* p = os[ch];
            for (int i = 0; i < osN; ++i)
            {
                const float v = p[i];
                p[i] = z[0];
                for (int k = 0; k < osPad - 1; ++k) z[(size_t) k] = z[(size_t) k + 1];
                z[(size_t) osPad - 1] = v;
            }
        }
    oversampling.processDown (buffer.getArrayOfWritePointers(), numCh, n);

    // Post filters + mix
    float op = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float mix = mixS.getNextValue(), comp = compS.getNextValue();
        const float outG = outS.getNextValue(), th = thumpS.getNextValue();

        lowCut.tick (lowCutOn, lowCutHz);
        highCut.tick (highCutOn, highCutHz);
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* x = buffer.getWritePointer (ch);
            float w = dcBlock.process (ch, x[i]); // blocks DC from asymmetric curves
            w = (float) highCut.process (ch, lowCut.process (ch, w));
            w = styleLp.process (ch, w);

            const float d = dryBuf.getSample (ch, i);
            const float cleanSub = sub.process (ch, d);
            const float y = (d * (1.0f - mix) + w * mix * comp + cleanSub * th * mix) * outG;
            x[i] = y;
            op = jmax (op, std::abs (y));
        }
    }
    outPeak.store (jmax (outPeak.load(), op));
}

void GutshotProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void GutshotProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* GutshotProcessor::createEditor() { return new GutshotEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GutshotProcessor(); }
