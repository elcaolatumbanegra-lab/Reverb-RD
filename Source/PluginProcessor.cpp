#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
class ReverbRDProcessor::RenderThread : public juce::Thread
{
public:
    explicit RenderThread (ReverbRDProcessor& o) : juce::Thread ("ReverbRD render"), owner (o) {}
    void run() override { owner.workerLoop (*this); }

private:
    ReverbRDProcessor& owner;
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout ReverbRDProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto intText = [] (float v, int) { return String ((int) std::round (v)); };
    auto attrs = [&] { return AudioParameterFloatAttributes().withStringFromValueFunction (intText); };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::lowCut, 1 }, "Low Cut",
                    NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.4f), 190.0f, attrs().withLabel ("Hz")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::width, 1 }, "Width",
                    NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, attrs().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::tail, 1 }, "Tail Length",
                    StringArray { "1 BEAT", "2 BEATS", "1 BAR", "2 BARS", "4 BARS" }, 2));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::decay, 1 }, "Decay",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 60.0f, attrs().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::room, 1 }, "Room Size",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 80.0f, attrs().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::mix, 1 }, "Dry/Wet",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 62.0f, attrs().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::preDelay, 1 }, "Pre-Delay",
                    NormalisableRange<float> (0.0f, 500.0f, 1.0f, 0.5f), 20.0f, attrs().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::diffusion, 1 }, "Diffusion",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 70.0f, attrs().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::damping, 1 }, "Damping",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f, attrs().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::density, 1 }, "Density",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, attrs().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::reverseOnly, 1 }, "Reverse Only", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::tremolo, 1 }, "Tremolo", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::mirror, 1 }, "Mirror", false));

    return layout;
}

//==============================================================================
ReverbRDProcessor::ReverbRDProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    worker = std::make_unique<RenderThread> (*this);
    worker->startThread();
}

ReverbRDProcessor::~ReverbRDProcessor()
{
    worker->stopThread (4000);
}

bool ReverbRDProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void ReverbRDProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    engine.prepare (sampleRate);
    dryBuf.setSize (2, juce::jmax (samplesPerBlock, 512));
    wetBuf.setSize (2, juce::jmax (samplesPerBlock, 512));
    dryBuf.clear();
    wetBuf.clear();

    mixSmooth.reset (sampleRate, 0.03);
    mixSmooth.setCurrentAndTargetValue (apvts.getRawParameterValue (ids::mix)->load() * 0.01f);

    capturing = false;
    captureLen = (int) (captureSeconds * sampleRate);
    captureBuf.setSize (2, captureLen);
    captureBuf.clear();
    capturePos = 0;

    // Si cambia la frecuencia de muestreo, el swell antiguo ya no es valido
    {
        juce::SpinLock::ScopedLockType lock (swellLock);
        if (std::abs (swellSampleRate - sampleRate) > 1.0)
        {
            swell.setSize (0, 0);
            peaksMin.clear();
            peaksMax.clear();
            swellLen = 0;
            playing = false;
            swellSeconds = 0.0;
            ++swellVersion;
        }
    }
}

rd::ReverbEngine::Params ReverbRDProcessor::makeEngineParams() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    rd::ReverbEngine::Params p;
    p.preDelayMs   = get (ids::preDelay);
    p.roomSize     = get (ids::room) * 0.01f;
    p.decaySeconds = 0.2f * std::pow (100.0f, get (ids::decay) * 0.01f);   // 0.2 s .. 20 s
    p.damping      = get (ids::damping) * 0.01f;
    p.diffusion    = get (ids::diffusion) * 0.01f;
    p.density      = get (ids::density) * 0.01f;
    p.lowCutHz     = get (ids::lowCut);
    p.width        = get (ids::width) * 0.01f;
    return p;
}

//==============================================================================
void ReverbRDProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (n == 0 || numCh == 0)
        return;

    for (int c = getTotalNumInputChannels(); c < numCh; ++c)
        buffer.clear (c, 0, n);

    // Tempo del host
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
            {
                hostBpm = *bpm;
                hostHasBpm = true;
            }

    if (n > dryBuf.getNumSamples())   // solo ocurre si el host supera el tamano anunciado
    {
        dryBuf.setSize (2, n, false, false, true);
        wetBuf.setSize (2, n, false, false, true);
    }

    const int rIn = numCh > 1 ? 1 : 0;
    dryBuf.copyFrom (0, 0, buffer, 0, 0, n);
    dryBuf.copyFrom (1, 0, buffer, rIn, 0, n);

    // ---- Captura ----
    if (captureRequest.exchange (false) && ! captureDone.load() && captureLen > 0)
    {
        capturePos = 0;
        captureBuf.clear();
        capturing = true;
    }

    if (capturing.load())
    {
        int pos = capturePos.load();
        const int toCopy = juce::jmin (n, captureLen - pos);
        if (toCopy > 0)
        {
            captureBuf.copyFrom (0, pos, dryBuf, 0, 0, toCopy);
            captureBuf.copyFrom (1, pos, dryBuf, 1, 0, toCopy);
            pos += toCopy;
            capturePos = pos;
        }
        if (pos >= captureLen)
        {
            capturing = false;
            captureDone = true;     // el hilo de render recoge el audio
        }
    }

    // ---- Reverb en vivo ----
    engine.setParams (makeEngineParams());
    engine.process (dryBuf.getReadPointer (0), dryBuf.getReadPointer (1),
                    wetBuf.getWritePointer (0), wetBuf.getWritePointer (1), n);

    const bool reverseOnly = apvts.getRawParameterValue (ids::reverseOnly)->load() > 0.5f;
    const bool tremoloOn   = apvts.getRawParameterValue (ids::tremolo)->load() > 0.5f;
    const bool mirrorOn    = apvts.getRawParameterValue (ids::mirror)->load() > 0.5f;

    float* wl = wetBuf.getWritePointer (0);
    float* wr = wetBuf.getWritePointer (1);

    if (reverseOnly)
    {
        juce::FloatVectorOperations::clear (wl, n);
        juce::FloatVectorOperations::clear (wr, n);
    }

    // ---- Reproduccion del swell invertido ----
    if (playRequest.exchange (false))
    {
        playPos = 0;
        playing = swellLen.load() > 0;
    }

    if (playing.load())
    {
        juce::SpinLock::ScopedTryLockType lock (swellLock);
        if (lock.isLocked() && swell.getNumSamples() > 0)
        {
            int pos = playPos.load();
            const int len = swell.getNumSamples();
            const float* sl = swell.getReadPointer (0);
            const float* sr = swell.getReadPointer (1);
            int i = 0;
            for (; i < n && pos < len; ++i, ++pos)
            {
                wl[i] += sl[pos];
                wr[i] += sr[pos];
            }
            playPos = pos;
            if (pos >= len)
                playing = false;
        }
    }

    // ---- Mirror / Tremolo / Mezcla ----
    mixSmooth.setTargetValue (apvts.getRawParameterValue (ids::mix)->load() * 0.01f);

    const float tremRate = (float) (juce::jlimit (30.0, 300.0, hostBpm.load()) / 60.0 * 2.0)   // corcheas
                           / (float) currentSampleRate.load();

    float* outL = buffer.getWritePointer (0);
    float* outR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    const float* dL = dryBuf.getReadPointer (0);
    const float* dR = dryBuf.getReadPointer (1);

    for (int i = 0; i < n; ++i)
    {
        float l = wl[i], r = wr[i];

        if (mirrorOn)
            std::swap (l, r);

        if (tremoloOn)
        {
            tremPhase += tremRate;
            if (tremPhase >= 1.0f) tremPhase -= 1.0f;
            const float g = 1.0f - 0.7f * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * tremPhase));
            l *= g;
            r *= g;
        }

        const float m = mixSmooth.getNextValue();
        outL[i] = dL[i] * (1.0f - m) + l * m;
        if (outR != nullptr)
            outR[i] = dR[i] * (1.0f - m) + r * m;
    }
}

//==============================================================================
// Hilo de render: genera el "swell" = reverb del audio capturado, invertida en el tiempo
void ReverbRDProcessor::workerLoop (juce::Thread& t)
{
    juce::ScopedNoDenormals noDenormals;

    while (! t.threadShouldExit())
    {
        t.wait (40);
        if (t.threadShouldExit())
            break;

        if (captureDone.exchange (false))
        {
            juce::AudioBuffer<float> copy (captureBuf);
            capturedSeconds = (double) copy.getNumSamples() / currentSampleRate.load();
            renderSwell (copy);
        }

        juce::File f;
        {
            const juce::ScopedLock sl (pendingLock);
            std::swap (f, pendingFile);
        }

        if (f != juce::File())
            loadAndRender (f);
    }
}

void ReverbRDProcessor::loadFile (const juce::File& file)
{
    const juce::ScopedLock sl (pendingLock);
    pendingFile = file;
}

void ReverbRDProcessor::loadAndRender (const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return;

    const double sr = currentSampleRate.load();
    const int maxSrc = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (10.0 * reader->sampleRate));

    juce::AudioBuffer<float> raw (2, maxSrc);
    raw.clear();
    reader->read (&raw, 0, maxSrc, 0, true, true);
    if (reader->numChannels == 1)
        raw.copyFrom (1, 0, raw, 0, 0, maxSrc);

    juce::AudioBuffer<float> src;
    if (std::abs (reader->sampleRate - sr) > 1.0)
    {
        const double ratio = reader->sampleRate / sr;
        const int outLen = juce::jmax (1, (int) ((double) maxSrc / ratio));
        src.setSize (2, outLen);
        for (int c = 0; c < 2; ++c)
        {
            juce::LagrangeInterpolator li;
            li.process (ratio, raw.getReadPointer (c), src.getWritePointer (c), outLen);
        }
    }
    else
    {
        src = std::move (raw);
    }

    capturedSeconds = (double) src.getNumSamples() / sr;
    renderSwell (src);
}

void ReverbRDProcessor::renderSwell (const juce::AudioBuffer<float>& src)
{
    const double sr = currentSampleRate.load();
    const double bpm = juce::jlimit (30.0, 300.0, hostBpm.load());

    static constexpr double beatsTable[] = { 1.0, 2.0, 4.0, 8.0, 16.0 };
    const int tailIdx = juce::jlimit (0, 4, (int) std::round (apvts.getRawParameterValue (ids::tail)->load()));
    const double tailSec = juce::jmin (beatsTable[tailIdx] * 60.0 / bpm, 12.0);

    const int srcLen = src.getNumSamples();
    const int total = srcLen + (int) (tailSec * sr);
    if (total <= 0)
        return;

    juce::AudioBuffer<float> out (2, total);
    out.clear();

    rd::ReverbEngine eng;
    eng.prepare (sr);
    eng.setParams (makeEngineParams());
    eng.snap();

    constexpr int block = 512;
    std::vector<float> inL ((size_t) block), inR ((size_t) block);

    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        for (int i = 0; i < n; ++i)
        {
            const int idx = pos + i;
            inL[(size_t) i] = idx < srcLen ? src.getSample (0, idx) : 0.0f;
            inR[(size_t) i] = idx < srcLen ? src.getSample (src.getNumChannels() > 1 ? 1 : 0, idx) : 0.0f;
        }
        eng.process (inL.data(), inR.data(), out.getWritePointer (0) + pos, out.getWritePointer (1) + pos, n);
    }

    // Invertir en el tiempo
    for (int c = 0; c < 2; ++c)
        std::reverse (out.getWritePointer (c), out.getWritePointer (c) + total);

    // Normalizar y suavizar el final (corte del "golpe")
    const float peak = out.getMagnitude (0, total);
    if (peak > 1.0e-6f)
        out.applyGain (0.8f / peak);

    const int fade = juce::jmin (total, (int) (0.003 * sr));
    for (int c = 0; c < 2; ++c)
    {
        float* d = out.getWritePointer (c);
        for (int i = 0; i < fade; ++i)
            d[total - 1 - i] *= (float) i / (float) fade;
    }

    // Picos para el visualizador
    constexpr int numPeaks = 1000;
    std::vector<float> mn ((size_t) numPeaks, 0.0f), mx ((size_t) numPeaks, 0.0f);
    const float* L = out.getReadPointer (0);
    const float* R = out.getReadPointer (1);
    for (int p = 0; p < numPeaks; ++p)
    {
        const int s0 = (int) ((juce::int64) p * total / numPeaks);
        const int s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (p + 1) * total / numPeaks));
        float lo = 0.0f, hi = 0.0f;
        for (int s = s0; s < juce::jmin (s1, total); ++s)
        {
            const float v = 0.5f * (L[s] + R[s]);
            lo = juce::jmin (lo, v);
            hi = juce::jmax (hi, v);
        }
        mn[(size_t) p] = lo;
        mx[(size_t) p] = hi;
    }

    {
        juce::SpinLock::ScopedLockType lock (swellLock);
        swell = std::move (out);
        peaksMin = std::move (mn);
        peaksMax = std::move (mx);
        swellSampleRate = sr;
        swellLen = total;
        playPos = 0;
        playing = false;
    }

    swellSeconds = (double) total / sr;
    ++swellVersion;
}

//==============================================================================
float ReverbRDProcessor::getCaptureProgress() const
{
    return captureLen > 0 ? (float) capturePos.load() / (float) captureLen : 0.0f;
}

float ReverbRDProcessor::getPlayProgress() const
{
    const int len = swellLen.load();
    return (playing.load() && len > 0) ? (float) playPos.load() / (float) len : 0.0f;
}

void ReverbRDProcessor::copyPeaks (std::vector<float>& mins, std::vector<float>& maxs) const
{
    juce::SpinLock::ScopedLockType lock (swellLock);
    mins = peaksMin;
    maxs = peaksMax;
}

//==============================================================================
juce::AudioProcessorEditor* ReverbRDProcessor::createEditor()
{
    return new ReverbRDEditor (*this);
}

void ReverbRDProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ReverbRDProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReverbRDProcessor();
}
