#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>
#include <vector>
#include "DSP/ReverbEngine.h"

namespace ids
{
    inline constexpr const char* lowCut     = "lowcut";
    inline constexpr const char* width      = "width";
    inline constexpr const char* tail       = "tail";
    inline constexpr const char* decay      = "decay";
    inline constexpr const char* room       = "room";
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* preDelay   = "predelay";
    inline constexpr const char* diffusion  = "diffusion";
    inline constexpr const char* damping    = "damping";
    inline constexpr const char* density    = "density";
    inline constexpr const char* reverseOnly = "reverseonly";
    inline constexpr const char* tremolo    = "tremolo";
    inline constexpr const char* mirror     = "mirror";
}

//==============================================================================
class ReverbRDProcessor : public juce::AudioProcessor
{
public:
    ReverbRDProcessor();
    ~ReverbRDProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Reverb RD"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // --- Acciones del usuario (hilo de interfaz) ---
    void requestCapture()           { captureRequest = true; }
    void requestPlay()              { playRequest = true; }
    void loadFile (const juce::File& file);

    // --- Estado para la interfaz ---
    bool   isCapturing() const      { return capturing.load(); }
    float  getCaptureProgress() const;
    float  getPlayProgress() const;
    int    getSwellVersion() const  { return swellVersion.load(); }
    void   copyPeaks (std::vector<float>& mins, std::vector<float>& maxs) const;
    double getCapturedSeconds() const { return capturedSeconds.load(); }
    double getSwellSeconds() const    { return swellSeconds.load(); }
    double getCurrentSampleRate() const { return currentSampleRate.load(); }
    double getHostBpm() const         { return hostBpm.load(); }
    bool   hasHostBpm() const         { return hostHasBpm.load(); }

private:
    class RenderThread;

    rd::ReverbEngine::Params makeEngineParams() const;
    void renderSwell (const juce::AudioBuffer<float>& source);
    void loadAndRender (const juce::File& file);
    void workerLoop (juce::Thread&);

    static constexpr double captureSeconds = 0.8;

    // Motor en vivo
    rd::ReverbEngine engine;
    juce::AudioBuffer<float> dryBuf, wetBuf;
    juce::SmoothedValue<float> mixSmooth;
    float tremPhase = 0.0f;

    // Captura
    juce::AudioBuffer<float> captureBuf;
    int captureLen = 0;
    std::atomic<int>  capturePos { 0 };
    std::atomic<bool> capturing { false }, captureRequest { false }, captureDone { false };

    // Swell (reverb invertida)
    mutable juce::SpinLock swellLock;
    juce::AudioBuffer<float> swell;
    std::vector<float> peaksMin, peaksMax;
    std::atomic<int>  swellLen { 0 }, playPos { 0 }, swellVersion { 0 };
    std::atomic<bool> playing { false }, playRequest { false };
    double swellSampleRate = 0.0;

    std::atomic<double> currentSampleRate { 44100.0 }, hostBpm { 120.0 }, capturedSeconds { 0.0 }, swellSeconds { 0.0 };
    std::atomic<bool>   hostHasBpm { false };

    juce::CriticalSection pendingLock;
    juce::File pendingFile;

    std::unique_ptr<RenderThread> worker;   // debe ser el ultimo miembro

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbRDProcessor)
};
