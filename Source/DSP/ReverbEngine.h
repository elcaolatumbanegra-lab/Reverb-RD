#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace rd
{
//==============================================================================
/** Linea de retardo con lectura fraccionaria (interpolacion lineal). */
class FractionalDelay
{
public:
    void prepare (int maxSamples)
    {
        buffer.assign ((size_t) maxSamples + 8, 0.0f);
        writePos = 0;
    }

    void clear()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    inline void push (float x) noexcept
    {
        buffer[(size_t) writePos] = x;
        if (++writePos >= (int) buffer.size())
            writePos = 0;
    }

    /** delay en muestras (>= 1). 1 = ultima muestra escrita. */
    inline float read (float delay) const noexcept
    {
        const int size = (int) buffer.size();
        delay = juce::jlimit (1.0f, (float) (size - 3), delay);

        float pos = (float) writePos - delay;
        if (pos < 0.0f)
            pos += (float) size;

        int i0 = (int) pos;
        const float frac = pos - (float) i0;
        if (i0 >= size) i0 -= size;
        int i1 = i0 + 1;
        if (i1 >= size) i1 = 0;

        return buffer[(size_t) i0] + frac * (buffer[(size_t) i1] - buffer[(size_t) i0]);
    }

private:
    std::vector<float> buffer;
    int writePos = 0;
};

//==============================================================================
/** Allpass de Schroeder (difusion de entrada). */
class Allpass
{
public:
    void prepare (int length)
    {
        buffer.assign ((size_t) std::max (2, length), 0.0f);
        index = 0;
    }

    void clear()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        index = 0;
    }

    inline float process (float x, float g) noexcept
    {
        const float delayed = buffer[(size_t) index];
        const float v = x - g * delayed;
        buffer[(size_t) index] = v;
        if (++index >= (int) buffer.size())
            index = 0;
        return delayed + g * v;
    }

private:
    std::vector<float> buffer;
    int index = 0;
};

//==============================================================================
/** Pasa-altos biquad de 2o orden (Butterworth). */
class HighPass
{
public:
    void set (double sampleRate, double frequency)
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
        const double cosw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * 0.70710678);
        const double a0 = 1.0 + alpha;
        b0 = (float) (((1.0 + cosw) * 0.5) / a0);
        b1 = (float) (-(1.0 + cosw) / a0);
        b2 = b0;
        a1 = (float) ((-2.0 * cosw) / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    void reset() { z1 = z2 = 0.0f; }

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

//==============================================================================
/**
    Reverberacion estereo FDN (Feedback Delay Network) de 8 lineas.

    Cadena de senal:
      entrada -> predelay -> difusores allpass (diffusion/density)
              -> FDN 8x8 (matriz Hadamard, lineas moduladas, damping, decay RT60)
              -> filtro low-cut -> anchura M/S -> salida 100% wet
*/
class ReverbEngine
{
public:
    struct Params
    {
        float preDelayMs   = 20.0f;   // 0..500 ms
        float roomSize     = 0.8f;    // 0..1
        float decaySeconds = 3.0f;    // RT60 en segundos
        float damping      = 0.4f;    // 0..1 (mas = menos agudos en la cola)
        float diffusion    = 0.7f;    // 0..1
        float density      = 0.5f;    // 0..1
        float lowCutHz     = 190.0f;  // filtro de graves de la reverb
        float width        = 1.0f;    // 0..2
    };

    void prepare (double sampleRate);
    void reset();
    void setParams (const Params& p);
    /** Salta inmediatamente a los valores objetivo (sin suavizado). */
    void snap();

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept;

private:
    static constexpr int numLines = 8;
    static constexpr int maxStages = 6;
    static constexpr float baseMs[numLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 71.3f };

    double sr = 44100.0;

    FractionalDelay preL, preR;
    std::array<Allpass, maxStages> diffL, diffR;
    std::array<FractionalDelay, numLines> lines;

    std::array<float, numLines> baseSamples {}, lpState {}, gain {}, targetGain {}, lfoPhase {}, lfoInc {};

    juce::SmoothedValue<float> roomScale, preDelaySamples;
    HighPass hpL, hpR;

    float modDepth = 0.0f, dampCoef = 0.0f, apGain = 0.6f, width = 1.0f, lastLowCut = -1.0f;
    int activeStages = 4;
};

} // namespace rd
