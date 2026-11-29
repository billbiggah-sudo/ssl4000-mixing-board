#include "PluginEditor.h"

using namespace juce;

static void styleKnob(Slider& s, const String& suffix = "") {
    s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(Slider::TextBoxBelow, false, 68, 14);
    s.setNumDecimalPlacesToDisplay(2);
    s.setTextValueSuffix(suffix);
}
static void styleFader(Slider& s) {
    s.setSliderStyle(Slider::LinearVertical);
    s.setTextBoxStyle(Slider::TextBoxBelow, false, 68, 14);
    s.setNumDecimalPlacesToDisplay(2);
}

// Small caption above a knob/fader: its name (LF, THR, ...). Stored in the
// caller's label vector so it lives as long as the control.
static juce::Label* makeLabel(juce::Component& parent,
                              std::vector<std::unique_ptr<juce::Label>>& store,
                              const juce::String& text) {
    auto label = std::make_unique<juce::Label>();
    label->setText(text, juce::dontSendNotification);
    label->setJustificationType(juce::Justification::centred);
    label->setFont(juce::Font(11.0f, juce::Font::bold));
    label->setColour(juce::Label::textColourId, juce::Colour(0xff9a9a9a));
    parent.addAndMakeVisible(label.get());
    auto* raw = label.get();
    store.push_back(std::move(label));
    return raw;
}

Ssl4000ConsoleEditor::ChannelColumn::ChannelColumn(Ssl4000ConsoleProcessor& proc, int ch) {
    const String p = "ch" + String(ch + 1) + "_";
    auto& apvts = proc.apvts;
    title.setText("CH " + String(ch + 1), dontSendNotification);
    title.setJustificationType(Justification::centred);
    title.setFont(Font(14.0f, Font::bold));
    addAndMakeVisible(title);

    // Each knob gets a name label above it (LF, LM, HM, HF, COMP, PAN).
    // Values show 2 decimals via the parameter's text function (see
    // PluginProcessor.cpp); the slider's own decimal setting is
    // overridden by the attachment, so it is not set here.
    auto knob = [&](Slider& s, const String& id, const String& suffix, const String& labelText) {
        styleKnob(s, suffix);
        auto* label = makeLabel(*this, labels, labelText);
        addAndMakeVisible(s);
        sliders.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(apvts, p + id, s));
        knobLabels.push_back(label);
    };
    knob(lfGain, "lfGain", " dB", "LF");
    knob(lmfGain, "lmfGain", " dB", "LM");
    knob(hmfGain, "hmfGain", " dB", "HM");
    knob(hfGain, "hfGain", " dB", "HF");
    knob(compThr, "compThr", " dB", "COMP");
    knob(pan, "pan", "", "PAN");
    styleFader(fader);
    faderLabel = makeLabel(*this, labels, "FADER");
    addAndMakeVisible(fader);
    sliders.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(apvts, p + "chFader", fader));

    mute.setButtonText("MUTE");
    solo.setButtonText("SOLO");
    addAndMakeVisible(mute);
    addAndMakeVisible(solo);
    buttons.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(apvts, p + "mute", mute));
    buttons.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(apvts, p + "solo", solo));
}

void Ssl4000ConsoleEditor::ChannelColumn::resized() {
    auto area = getLocalBounds().reduced(4);
    title.setBounds(area.removeFromTop(18));
    auto row = [&](Slider& s, juce::Label* label) {
        label->setBounds(area.removeFromTop(12));
        s.setBounds(area.removeFromTop(56));
    };
    row(lfGain, knobLabels[0]); row(lmfGain, knobLabels[1]); row(hmfGain, knobLabels[2]);
    row(hfGain, knobLabels[3]); row(compThr, knobLabels[4]);
    faderLabel->setBounds(area.removeFromTop(12));
    fader.setBounds(area.removeFromTop(100));
    row(pan, knobLabels[5]);
    mute.setBounds(area.removeFromTop(24));
    solo.setBounds(area.removeFromTop(24));
}

Ssl4000ConsoleEditor::Ssl4000ConsoleEditor(Ssl4000ConsoleProcessor& p)
    : AudioProcessorEditor(p), proc_(p) {
    for (int c = 0; c < Ssl4000ConsoleProcessor::kNumChannels; ++c) {
        auto col = std::make_unique<ChannelColumn>(p, c);
        addAndMakeVisible(col.get());
        channels_.push_back(std::move(col));
    }
    busTitle.setText("MASTER BUS", dontSendNotification);
    busTitle.setJustificationType(Justification::centred);
    busTitle.setFont(Font(14.0f, Font::bold));
    addAndMakeVisible(busTitle);
    grLabel.setJustificationType(Justification::centred);
    addAndMakeVisible(grLabel);

    auto knob = [&](Slider& s, const String& id, const String& suffix, const String& labelText) {
        styleKnob(s, suffix);
        auto* label = makeLabel(*this, labels_, labelText);
        addAndMakeVisible(s);
        sliders_.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc_.apvts, id, s));
        knobLabels_.push_back(label);
    };
    knob(busThr, "busThr", " dB", "THR");
    knob(busRatio, "busRatio", ":1", "RATIO");
    knob(busAttack, "busAttack", " ms", "ATTACK");
    knob(busRelease, "busRelease", " ms", "RELEASE");
    knob(busMakeup, "busMakeup", " dB", "MAKEUP");
    knob(busDrive, "busDrive", "", "DRIVE");
    styleFader(master);
    masterLabel_ = makeLabel(*this, labels_, "MASTER");
    addAndMakeVisible(master);
    sliders_.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc_.apvts, "master", master));

    busOn.setButtonText("BUS COMP");
    busAuto.setButtonText("AUTO REL");
    addAndMakeVisible(busOn);
    addAndMakeVisible(busAuto);
    buttons_.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc_.apvts, "busOn", busOn));
    buttons_.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc_.apvts, "busAuto", busAuto));
    startTimerHz(15);
    // Size LAST: setSize triggers resized(), which lays out the channels —
    // sizing before the columns exist left them at 0x0 (invisible) in the
    // standalone, where nothing resizes the editor afterwards.
    setSize(1180, 660);
}

void Ssl4000ConsoleEditor::paint(Graphics& g) {
    g.fillAll(Colour(0xff141414));
    g.setColour(Colour(0xffc8c8c8));
    g.setFont(Font(18.0f, Font::bold));
    g.drawText("SSL 4000-STYLE CONSOLE  -  BATTLE. LEARN. SELL.",
               getLocalBounds().removeFromTop(28), Justification::centred);
    const float gr = proc_.getBusGainReductionDb();
    grLabel.setText("BUS GR: " + String(gr, 1) + " dB", dontSendNotification);
    // GR meter bar under the master section
    auto meter = Rectangle<float>(getWidth() - 118.0f, getHeight() - 18.0f, 100.0f, 10.0f);
    g.setColour(Colour(0xff222222));
    g.fillRect(meter);
    g.setColour(Colour(0xffe02020));
    g.fillRect(meter.withWidth(jlimit(0.0f, 100.0f, -gr * 8.0f)));
}

void Ssl4000ConsoleEditor::resized() {
    auto area = getLocalBounds();
    area.removeFromTop(30);
    const int colW = 118;
    for (auto& col : channels_)
        col->setBounds(area.removeFromLeft(colW));
    auto masterArea = area.reduced(6);
    busTitle.setBounds(masterArea.removeFromTop(20));
    auto row = [&](Slider& s, juce::Label* label) {
        label->setBounds(masterArea.removeFromTop(12));
        s.setBounds(masterArea.removeFromTop(56));
    };
    row(busThr, knobLabels_[0]); row(busRatio, knobLabels_[1]); row(busAttack, knobLabels_[2]);
    row(busRelease, knobLabels_[3]); row(busMakeup, knobLabels_[4]); row(busDrive, knobLabels_[5]);
    masterLabel_->setBounds(masterArea.removeFromTop(12));
    master.setBounds(masterArea.removeFromTop(100));
    busOn.setBounds(masterArea.removeFromTop(24));
    busAuto.setBounds(masterArea.removeFromTop(24));
    grLabel.setBounds(masterArea.removeFromTop(20));
}
