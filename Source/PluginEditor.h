#pragma once
#include <array>
#include "PluginProcessor.h"
#include "UI/RDLookAndFeel.h"
#include "UI/NeonButton.h"
#include "UI/WaveformView.h"

class ReverbRDEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ReverbRDEditor (ReverbRDProcessor&);
    ~ReverbRDEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    void timerCallback() override;
    void setupKnob (Knob&, const char* paramId, const juce::String& name, int textBoxHeight);

    ReverbRDProcessor& audioProcessor;
    rd::ui::RDLookAndFeel lnf;

    rd::ui::WaveformView waveform;

    rd::ui::NeonButton loadBtn     { "LOAD",         rd::ui::NeonButton::Kind::Folder };
    rd::ui::NeonButton captureBtn  { "CAPTURE",      rd::ui::NeonButton::Kind::Camera };
    rd::ui::NeonButton playBtn     { "PLAY",         rd::ui::NeonButton::Kind::Play };
    rd::ui::NeonButton reverseBtn  { "REVERSE ONLY", rd::ui::NeonButton::Kind::Led };
    rd::ui::NeonButton tremoloBtn  { "TREMOLO",      rd::ui::NeonButton::Kind::Plain };
    rd::ui::NeonButton mirrorBtn   { "MIRROR",       rd::ui::NeonButton::Kind::Plain };

    std::array<Knob, 6> mainKnobs;    // Low Cut, Width, Tail Length, Decay, Room Size, Dry/Wet
    std::array<Knob, 4> smallKnobs;   // Pre-Delay, Diffusion, Damping, Density

    std::unique_ptr<ButtonAttachment> reverseAtt, tremoloAtt, mirrorAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> infoBounds, bpmBounds;
    int lastSwellVersion = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbRDEditor)
};
