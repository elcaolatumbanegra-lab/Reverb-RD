#include "ReverbEngine.h"

namespace rd
{
void ReverbEngine::prepare (double sampleRate)
{
    sr = sampleRate;

    const int maxLine = (int) (0.16 * sr) + 64;   // 71.3 ms * escala max (2.0) + modulacion
    for (int k = 0; k < numLines; ++k)
    {
        lines[(size_t) k].prepare (maxLine);
        baseSamples[(size_t) k] = baseMs[k] * 0.001f * (float) sr;
        lfoPhase[(size_t) k] = (float) k / (float) numLines;
        lfoInc[(size_t) k] = (0.11f + 0.037f * (float) k) / (float) sr;
    }

    modDepth = 0.0003f * (float) sr;

    preL.prepare ((int) (0.5 * sr) + 8);
    preR.prepare ((int) (0.5 * sr) + 8);

    static const int apL[maxStages] = { 142, 107, 379, 277, 211, 163 };
    static const int apR[maxStages] = { 151, 113, 397, 283, 223, 173 };
    for (int s = 0; s < maxStages; ++s)
    {
        diffL[(size_t) s].prepare ((int) std::round (apL[s] * sr / 44100.0));
        diffR[(size_t) s].prepare ((int) std::round (apR[s] * sr / 44100.0));
    }

    roomScale.reset (sr, 0.08);
    preDelaySamples.reset (sr, 0.05);

    lastLowCut = -1.0f;
    setParams (Params {});
    snap();
    reset();
}

void ReverbEngine::reset()
{
    for (auto& l : lines) l.clear();
    for (auto& a : diffL) a.clear();
    for (auto& a : diffR) a.clear();
    preL.clear();
    preR.clear();
    hpL.reset();
    hpR.reset();
    lpState.fill (0.0f);
}

void ReverbEngine::setParams (const Params& p)
{
    preDelaySamples.setTargetValue (juce::jlimit (0.0f, 500.0f, p.preDelayMs) * 0.001f * (float) sr);

    const float scale = 0.4f + 1.6f * juce::jlimit (0.0f, 1.0f, p.roomSize);
    roomScale.setTargetValue (scale);

    // Ganancia por linea para obtener el RT60 pedido: g = 10^(-3 * T_linea / RT60)
    const float rt60 = juce::jmax (0.1f, p.decaySeconds);
    for (int k = 0; k < numLines; ++k)
    {
        const float lineSec = baseMs[k] * 0.001f * scale;
        targetGain[(size_t) k] = std::pow (10.0f, -3.0f * lineSec / rt60);
    }

    // Amortiguacion de agudos: lowpass de un polo dentro del lazo (20 kHz -> 1.5 kHz)
    const float fc = 20000.0f * std::pow (0.075f, juce::jlimit (0.0f, 1.0f, p.damping));
    dampCoef = std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (fc, 0.45f * (float) sr) / (float) sr);

    apGain = 0.15f + 0.6f * juce::jlimit (0.0f, 1.0f, p.diffusion);
    activeStages = juce::jlimit (2, maxStages, 2 + (int) std::round (juce::jlimit (0.0f, 1.0f, p.density) * 4.0f));

    if (std::abs (p.lowCutHz - lastLowCut) > 0.01f)
    {
        lastLowCut = p.lowCutHz;
        hpL.set (sr, juce::jlimit (20.0f, 2000.0f, p.lowCutHz));
        hpR.set (sr, juce::jlimit (20.0f, 2000.0f, p.lowCutHz));
    }

    width = juce::jlimit (0.0f, 2.0f, p.width);
}

void ReverbEngine::snap()
{
    roomScale.setCurrentAndTargetValue (roomScale.getTargetValue());
    preDelaySamples.setCurrentAndTargetValue (preDelaySamples.getTargetValue());
    gain = targetGain;
}

void ReverbEngine::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    constexpr float hadamardNorm = 0.35355339f;   // 1/sqrt(8)

    for (int i = 0; i < numSamples; ++i)
    {
        // --- Predelay ---
        preL.push (inL[i]);
        preR.push (inR[i]);
        const float pd = juce::jmax (1.0f, preDelaySamples.getNextValue());
        float xl = preL.read (pd);
        float xr = preR.read (pd);

        // --- Difusion de entrada ---
        for (int s = 0; s < activeStages; ++s)
        {
            xl = diffL[(size_t) s].process (xl, apGain);
            xr = diffR[(size_t) s].process (xr, apGain);
        }

        // --- Lectura de las 8 lineas ---
        const float scale = roomScale.getNextValue();
        float v[numLines];

        for (int k = 0; k < numLines; ++k)
        {
            auto& phase = lfoPhase[(size_t) k];
            phase += lfoInc[(size_t) k];
            if (phase >= 1.0f) phase -= 1.0f;

            const float delay = baseSamples[(size_t) k] * scale + modDepth * std::sin (twoPi * phase);
            const float y = lines[(size_t) k].read (delay);

            auto& lp = lpState[(size_t) k];
            lp = y * (1.0f - dampCoef) + lp * dampCoef;

            auto& g = gain[(size_t) k];
            g += (targetGain[(size_t) k] - g) * 0.001f;

            v[k] = lp * g;
        }

        // --- Salida estereo (taps decorrelados) ---
        float wl = (v[0] - v[2] + v[4] - v[6]) * 0.6f;
        float wr = (v[1] - v[3] - v[5] + v[7]) * 0.6f;

        // --- Matriz de retroalimentacion Hadamard 8x8 (Walsh-Hadamard rapida) ---
        for (int len = 1; len < numLines; len <<= 1)
            for (int a = 0; a < numLines; a += len * 2)
                for (int j = a; j < a + len; ++j)
                {
                    const float p = v[j], q = v[j + len];
                    v[j] = p + q;
                    v[j + len] = p - q;
                }

        // --- Inyeccion de entrada + realimentacion ---
        for (int k = 0; k < numLines; ++k)
        {
            const float in = ((k & 1) == 0 ? xl : xr) * (((k & 2) != 0) ? -0.5f : 0.5f);
            lines[(size_t) k].push (in + v[k] * hadamardNorm);
        }

        // --- Low cut + anchura ---
        wl = hpL.process (wl);
        wr = hpR.process (wr);

        const float mid  = 0.5f * (wl + wr);
        const float side = 0.5f * (wl - wr) * width;
        outL[i] = mid + side;
        outR[i] = mid - side;
    }
}

} // namespace rd
