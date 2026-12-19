#include "PluginEditor.h"

using namespace rd::ui;

namespace
{
constexpr int kWidth = 1000;
constexpr int kHeight = 680;
}

//==============================================================================
ReverbRDEditor::ReverbRDEditor (ReverbRDProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lnf);
    setSize (kWidth, kHeight);

    addAndMakeVisible (waveform);

    // --- Perillas principales (como en el diseno de referencia) ---
    setupKnob (mainKnobs[0], ids::lowCut,  "LOW CUT",     22);
    setupKnob (mainKnobs[1], ids::width,   "WIDTH",       22);
    setupKnob (mainKnobs[2], ids::tail,    "TAIL LENGTH", 22);
    setupKnob (mainKnobs[3], ids::decay,   "DECAY",       22);
    setupKnob (mainKnobs[4], ids::room,    "ROOM SIZE",   22);
    setupKnob (mainKnobs[5], ids::mix,     "DRY / WET",   22);

    // --- Perillas de ajuste fino ---
    setupKnob (smallKnobs[0], ids::preDelay,  "PRE-DELAY (ms)", 18);
    setupKnob (smallKnobs[1], ids::diffusion, "DIFFUSION",      18);
    setupKnob (smallKnobs[2], ids::damping,   "DAMPING",        18);
    setupKnob (smallKnobs[3], ids::density,   "DENSITY",        18);

    // --- Botones ---
    for (auto* b : { &loadBtn, &captureBtn, &playBtn, &reverseBtn, &tremoloBtn, &mirrorBtn })
        addAndMakeVisible (*b);

    for (auto* b : { &reverseBtn, &tremoloBtn, &mirrorBtn })
        b->setClickingTogglesState (true);

    reverseAtt = std::make_unique<ButtonAttachment> (audioProcessor.apvts, ids::reverseOnly, reverseBtn);
    tremoloAtt = std::make_unique<ButtonAttachment> (audioProcessor.apvts, ids::tremolo, tremoloBtn);
    mirrorAtt  = std::make_unique<ButtonAttachment> (audioProcessor.apvts, ids::mirror, mirrorBtn);

    captureBtn.onClick = [this] { audioProcessor.requestCapture(); };
    playBtn.onClick    = [this] { audioProcessor.requestPlay(); };

    loadBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Cargar audio", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        auto* proc = &audioProcessor;
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [proc] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile())
                                      proc->loadFile (f);
                              });
    };

    startTimerHz (30);
}

ReverbRDEditor::~ReverbRDEditor()
{
    stopTimer();
    for (auto& k : mainKnobs)  k.slider.setLookAndFeel (nullptr);
    for (auto& k : smallKnobs) k.slider.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void ReverbRDEditor::setupKnob (Knob& k, const char* paramId, const juce::String& name, int textBoxHeight)
{
    k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 100, textBoxHeight);
    k.slider.setLookAndFeel (&lnf);
    addAndMakeVisible (k.slider);

    k.attachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, paramId, k.slider);

    if (auto* param = audioProcessor.apvts.getParameter (paramId))
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (makeFont (textBoxHeight > 20 ? 19.0f : 15.0f, true));
    k.label.setColour (juce::Label::textColourId, neon);
    k.label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k.label);
}

//==============================================================================
void ReverbRDEditor::timerCallback()
{
    const int v = audioProcessor.getSwellVersion();
    if (v != lastSwellVersion)
    {
        lastSwellVersion = v;
        std::vector<float> mn, mx;
        audioProcessor.copyPeaks (mn, mx);
        waveform.setPeaks (std::move (mn), std::move (mx));
    }

    waveform.setPlayhead (audioProcessor.getPlayProgress());

    const bool cap = audioProcessor.isCapturing();
    waveform.setCapture (cap, audioProcessor.getCaptureProgress());
    captureBtn.setLit (cap);

    repaint (infoBounds.expanded (2));
    repaint (bpmBounds.expanded (2));
}

//==============================================================================
void ReverbRDEditor::paint (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    g.fillAll (juce::Colours::black);

    // Cuerpo + marco luminoso exterior
    juce::ColourGradient body (juce::Colour (0xff04160a), 0.0f, 0.0f, juce::Colour (0xff010302), 0.0f, full.getBottom(), false);
    g.setGradientFill (body);
    g.fillRoundedRectangle (full.reduced (6.0f), 24.0f);
    drawGlowRect (g, full.reduced (7.0f), 24.0f, neon, 2.6f);

    // ---------------- Cabecera ----------------
    // Barras de senal
    const float barH[] = { 14.0f, 24.0f, 34.0f, 46.0f, 58.0f };
    for (int i = 0; i < 5; ++i)
    {
        const juce::Rectangle<float> bar (30.0f + (float) i * 12.0f, 82.0f - barH[i], 8.0f, barH[i]);
        g.setColour (neon.withAlpha (0.18f));
        g.fillRoundedRectangle (bar.expanded (3.0f), 3.0f);
        g.setColour (neon);
        g.fillRoundedRectangle (bar, 1.5f);
    }

    // Titulo
    const auto titleFont = makeFont (68.0f, true, true);
    const float w1 = textWidth (titleFont, "Reverb");
    const float w2 = textWidth (titleFont, "RD");
    const float tx = 118.0f;

    const juce::Rectangle<float> titlePanel (tx - 14.0f, 10.0f, w1 + w2 + 62.0f, 76.0f);
    g.setColour (juce::Colour (0xff060b07));
    g.fillRoundedRectangle (titlePanel, 16.0f);
    drawGlowRect (g, titlePanel, 16.0f, neonDim, 1.2f);

    g.setFont (titleFont);
    juce::ColourGradient silver (juce::Colour (0xfff4f6f4), 0.0f, 12.0f, juce::Colour (0xff6c706c), 0.0f, 78.0f, false);
    silver.addColour (0.5, juce::Colour (0xffcfd3cf));
    g.setGradientFill (silver);
    g.drawText ("Reverb", juce::Rectangle<float> (tx, 8.0f, w1 + 10.0f, 80.0f), juce::Justification::centredLeft, false);

    const float rdX = tx + w1 + 20.0f;
    for (auto off : { -2.0f, 2.0f })
    {
        g.setColour (neon.withAlpha (0.12f));
        g.drawText ("RD", juce::Rectangle<float> (rdX + off, 8.0f, w2 + 10.0f, 80.0f), juce::Justification::centredLeft, false);
        g.drawText ("RD", juce::Rectangle<float> (rdX, 8.0f + off, w2 + 10.0f, 80.0f), juce::Justification::centredLeft, false);
    }
    g.setColour (neon);
    g.drawText ("RD", juce::Rectangle<float> (rdX, 8.0f, w2 + 10.0f, 80.0f), juce::Justification::centredLeft, false);

    // Panel derecho: subtitulo + autor
    const juce::Rectangle<float> credits (650.0f, 16.0f, 334.0f, 68.0f);
    g.setColour (juce::Colour (0xff060b07));
    g.fillRoundedRectangle (credits, 14.0f);
    drawGlowRect (g, credits, 14.0f, neonDim, 1.2f);

    const auto f1 = makeFont (22.0f, true, true);
    const auto f2 = makeFont (22.0f, false, true);
    const float right = credits.getRight() - 18.0f;
    const float wB = textWidth (f2, " Reverb Plugin");
    const float wA = textWidth (f1, "Professional");
    g.setFont (f2);
    g.setColour (juce::Colour (0xffd8dcd8));
    g.drawText (" Reverb Plugin", juce::Rectangle<float> (right - wB - 4.0f, 22.0f, wB + 8.0f, 28.0f), juce::Justification::centredRight, false);
    g.setFont (f1);
    g.setColour (juce::Colours::white);
    g.drawText ("Professional", juce::Rectangle<float> (right - wB - wA - 6.0f, 22.0f, wA + 8.0f, 28.0f), juce::Justification::centredRight, false);

    g.setFont (makeFont (25.0f, true, true));
    g.setColour (neon);
    g.drawText ("by Flakito Gil Prod", juce::Rectangle<float> (credits.getX(), 48.0f, credits.getWidth() - 18.0f, 30.0f),
                juce::Justification::centredRight, false);

    // ---------------- Panel principal ----------------
    const juce::Rectangle<float> mainPanel (16.0f, 94.0f, 968.0f, 454.0f);
    g.setColour (juce::Colour (0xff040806));
    g.fillRoundedRectangle (mainPanel, 18.0f);
    drawGlowRect (g, mainPanel, 18.0f, neonDim, 1.4f);

    // Fila de informacion
    g.setColour (juce::Colour (0xff0a100b));
    g.fillRoundedRectangle (infoBounds.toFloat(), 12.0f);

    const auto infoFont = makeFont (21.0f, false);
    g.setFont (infoFont);
    float ix = (float) infoBounds.getX() + 16.0f;
    const float iy = (float) infoBounds.getY();
    const float ih = (float) infoBounds.getHeight();

    auto drawInfo = [&] (const juce::String& text)
    {
        const float tw = textWidth (infoFont, text) + 6.0f;
        g.setColour (juce::Colours::white);
        g.drawText (text, juce::Rectangle<float> (ix, iy, tw, ih), juce::Justification::centredLeft, false);
        ix += tw + 16.0f;
        g.setColour (neon);
        g.fillRect (ix, iy + 8.0f, 3.0f, ih - 16.0f);
        ix += 19.0f;
    };

    const juce::String capText = audioProcessor.isCapturing()
        ? "Capturing: " + juce::String (audioProcessor.getCaptureProgress() * 0.8f, 1) + "s"
        : "Captured: " + juce::String (audioProcessor.getCapturedSeconds(), 1) + "s";

    drawInfo (capText);
    drawInfo (juce::String (audioProcessor.getSwellSeconds(), 2) + "s");
    {
        const juce::String khz = juce::String (audioProcessor.getCurrentSampleRate() / 1000.0, 1) + " kHz";
        g.setColour (juce::Colours::white);
        g.drawText (khz, juce::Rectangle<float> (ix, iy, textWidth (infoFont, khz) + 8.0f, ih), juce::Justification::centredLeft, false);
    }

    // ---------------- Panel inferior ----------------
    const juce::Rectangle<float> bottomPanel (24.0f, 556.0f, 952.0f, 98.0f);
    g.setColour (juce::Colour (0xff050a06));
    g.fillRoundedRectangle (bottomPanel, 16.0f);
    drawGlowRect (g, bottomPanel, 16.0f, neonDim, 1.2f);

    g.setColour (juce::Colour (0xff0a100b));
    g.fillRoundedRectangle (bpmBounds.toFloat(), 12.0f);
    g.setColour (juce::Colours::white);
    g.setFont (makeFont (19.0f, false));
    g.drawText (juce::String (audioProcessor.getHostBpm(), 1) + " BPM  " + (audioProcessor.hasHostBpm() ? "(HOST)" : "(NO HOST)"),
                bpmBounds, juce::Justification::centred, false);

    // ---------------- Pie ----------------
    g.setFont (makeFont (18.0f, true));
    g.setColour (neon);
    g.drawText ("FLAKITO GIL PROD", juce::Rectangle<int> (44, 655, 400, 20), juce::Justification::centredLeft, false);
    g.drawText ("VST3  |  v1.0.0", juce::Rectangle<int> (kWidth - 444, 655, 400, 20), juce::Justification::centredRight, false);
}

//==============================================================================
void ReverbRDEditor::resized()
{
    waveform.setBounds (24, 102, 952, 186);

    infoBounds = { 24, 294, 730, 34 };
    reverseBtn.setBounds (766, 292, 210, 38);

    loadBtn.setBounds (24, 338, 132, 46);
    captureBtn.setBounds (168, 338, 168, 46);
    playBtn.setBounds (348, 338, 628, 46);

    const int cellW = 952 / 6;
    for (size_t i = 0; i < mainKnobs.size(); ++i)
    {
        const int x = 24 + (int) i * cellW;
        mainKnobs[i].slider.setBounds (x + 9, 394, cellW - 18, 134);
        mainKnobs[i].label.setBounds (x, 528, cellW, 22);
    }

    tremoloBtn.setBounds (40, 562, 140, 40);
    mirrorBtn.setBounds (40, 606, 140, 40);

    for (size_t i = 0; i < smallKnobs.size(); ++i)
    {
        const int x = 210 + (int) i * 140;
        smallKnobs[i].slider.setBounds (x + 15, 560, 110, 74);
        smallKnobs[i].label.setBounds (x, 634, 140, 18);
    }

    bpmBounds = { 772, 590, 196, 40 };
}
