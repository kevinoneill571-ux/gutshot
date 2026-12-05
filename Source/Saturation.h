#pragma once

#include <cmath>
#include <algorithm>

// Shared saturation maths: used by the audio processor and by the editor's
// transfer-curve display, so what you see is exactly what you hear.
namespace sat
{
    enum Style { tape = 0, tube, iron, fet, diode, numStyles };

    struct StyleInfo
    {
        const char* name;
        const char* desc;
        float eqFreq, eqGainDb, eqQ; // pre-shaper colour EQ
        float postLowpass;           // post-shaper top-end roll-off
    };

    inline const StyleInfo styles[numStyles] = {
        { "TAPE",  "Soft glue, rounded top",      100.0f,  2.0f, 0.8f, 11000.0f },
        { "TUBE",  "Even harmonics, warm bloom",  800.0f,  1.5f, 0.7f, 15000.0f },
        { "IRON",  "Transformer weight down low",  70.0f,  5.0f, 0.7f, 13000.0f },
        { "FET",   "Bright bite, fast edge",     3000.0f,  3.0f, 0.9f, 19000.0f },
        { "DIODE", "Gritty hard clip",           1200.0f,  2.0f, 0.8f, 20000.0f },
    };

    // Every curve has unity slope at zero, so low drive is nearly transparent.
    inline float base (int style, float x) noexcept
    {
        switch (style)
        {
            case tape:  return std::tanh (x);
            case tube:
            {
                static const float t3 = std::tanh (0.3f), s3 = 1.0f - t3 * t3;
                return (std::tanh (x + 0.3f) - t3) / s3; // asymmetric -> even harmonics
            }
            case iron:  return x / std::pow (1.0f + std::pow (std::abs (x), 2.5f), 0.4f);
            case fet:   return x >= 0.0f ? 1.0f - std::exp (-x)
                                         : -(1.0f - std::exp (1.4f * x)) / 1.4f;
            case diode: return x / std::pow (1.0f + std::pow (std::abs (x), 6.0f), 1.0f / 6.0f);
            default:    return x;
        }
    }

    // FINGERBLAST biases the curve for nastier, asymmetric clipping.
    inline float shape (int style, bool fingerblast, float x) noexcept
    {
        float y;
        if (! fingerblast)
            y = base (style, x);
        else
        {
            constexpr float bias = 0.2f;
            y = base (style, x + bias) - base (style, bias);
        }
        return std::clamp (y, -1.5f, 1.5f);
    }

    // Drive 0..10 maps to 0..30 dB into the curve; FINGERBLAST adds 18 dB on top.
    inline float driveGain (float drive, bool fingerblast) noexcept
    {
        const float db = drive * 3.0f + (fingerblast ? 18.0f : 0.0f);
        return std::pow (10.0f, db / 20.0f);
    }

    inline float autoGainComp (float gain) noexcept { return 1.0f / std::min (gain, 3.2f); }
}
