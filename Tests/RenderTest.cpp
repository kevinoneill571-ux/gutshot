// Offline smoke test: loads the built GUTSHOT.vst3, runs a 50 Hz sine through every
// circuit with and without FINGERBLAST, and reports output level, harmonics and NaNs.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>

using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::cerr << "usage: RenderTest <path to .vst3>\n"; return 2; }

    AudioPluginFormatManager fm;
    fm.addDefaultFormats();
    OwnedArray<PluginDescription> types;
    for (auto* f : fm.getFormats())
        f->findAllTypesForFile (types, argv[1]);
    if (types.isEmpty()) { std::cerr << "plugin not found\n"; return 1; }

    String err;
    auto plugin = fm.createPluginInstance (*types[0], 48000.0, 512, err);
    if (! plugin) { std::cerr << err << "\n"; return 1; }
    plugin->setPlayConfigDetails (2, 2, 48000.0, 512);
    plugin->prepareToPlay (48000.0, 512);

    auto param = [&] (const String& name) -> AudioProcessorParameter* {
        for (auto* p : plugin->getParameters()) if (p->getName (64) == name) return p;
        return nullptr;
    };

    const char* styles[] = { "Tape", "Tube", "Iron", "FET", "Diode" };
    int failures = 0;
    std::cout << "latency " << plugin->getLatencySamples() << " samples\n";
    for (int fb = 0; fb < 2; ++fb)
        for (int s = 0; s < 5; ++s)
        {
            param ("Circuit")->setValueNotifyingHost ((float) s / 4.0f);
            param ("Slam It!")->setValueNotifyingHost ((float) fb);
            param ("Drive")->setValueNotifyingHost (0.7f);
            plugin->reset();

            AudioBuffer<float> buf (2, 512);
            MidiBuffer midi;
            double phase = 0, sumIn = 0, sumOut = 0, sumHarm = 0; bool bad = false;
            for (int block = 0; block < 94; ++block) // ~1 s
            {
                for (int i = 0; i < 512; ++i)
                {
                    const float v = 0.5f * (float) std::sin (phase);
                    phase += MathConstants<double>::twoPi * 50.0 / 48000.0;
                    buf.setSample (0, i, v); buf.setSample (1, i, v);
                    if (block > 20) sumIn += v * v;
                }
                plugin->processBlock (buf, midi);
                for (int i = 0; i < 512; ++i)
                {
                    const float y = buf.getSample (0, i);
                    if (! std::isfinite (y)) bad = true;
                    if (block > 20) sumOut += y * y;
                }
                // crude harmonic energy: first difference emphasises upper partials
                if (block > 20) for (int i = 1; i < 512; ++i) { const float d = buf.getSample (0, i) - buf.getSample (0, i - 1); sumHarm += d * d; }
            }
            const double inDb  = 10.0 * std::log10 (sumIn + 1e-12);
            const double outDb = 10.0 * std::log10 (sumOut + 1e-12);
            const double brightness = 10.0 * std::log10 (sumHarm / (sumOut + 1e-12) + 1e-12);
            std::cout << (fb ? "SLAM IT!    " : "            ") << styles[s]
                      << "  gain " << String (outDb - inDb, 1) << " dB"
                      << "  upper-harmonic index " << String (brightness, 1)
                      << (bad ? "  NaN/Inf!" : "") << "\n";
            if (bad || sumOut < 1e-6) ++failures;
        }
    plugin->releaseResources();
    std::cout << (failures == 0 ? "ALL OK\n" : "FAILURES\n");
    return failures == 0 ? 0 : 1;
}
