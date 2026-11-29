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

Ssl4000ConsoleEditor::ChannelColumn::ChannelColumn(Ssl4000ConsoleProcessor& proc, int ch) {
    const String p = "ch" + String(ch + 1) + "_";
    auto& apvts = proc.apvts;
    title.setText("CH " + String(ch + 1), dontSendNotification);
    title.setJustificationType(Justification::centred);
    title.setFont(Font(14.0f, Font::bold));
    addAndMakeVisible(title);

    auto knob = [&](Slider& s, const String& id, const String& suffix) {
        styleKnob(s, suffix);
        addAndMakeVisible(s);
        sliders.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(apvts, p + id, s));
        // The attachment installs the parameter's own text function (6
        // decimals, overflows the box); override it with 2 decimals.
        // The suffix is appended separately by the slider.
    };
    knob(lfGain, "lfGain", " dB");
    knob(lmfGain, "lmfGain", " dB");
    knob(hmfGain, "hmfGain", " dB");
    knob(hfGain, "hfGain", " dB");
    knob(compThr, "compThr", " dB");
    knob(pan, "pan", "");
    styleFader(fader);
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
    auto row = [&](Slider& s) { s.setBounds(area.removeFromTop(58)); };
    row(lfGain); row(lmfGain); row(hmfGain); row(hfGain); row(compThr);
    fader.setBounds(area.removeFromTop(100));
    row(pan);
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

    auto knob = [&](Slider& s, const String& id, const String& suffix) {
        styleKnob(s, suffix);
        addAndMakeVisible(s);
        sliders_.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc_.apvts, id, s));
        // See ChannelColumn::knob: the attachment's 6-decimal text
        // overflows the box; use 2 decimals instead.
    };
    knob(busThr, "busThr", " dB");
    knob(busRatio, "busRatio", ":1");
    knob(busAttack, "busAttack", " ms");
    knob(busRelease, "busRelease", " ms");
    knob(busMakeup, "busMakeup", " dB");
    knob(busDrive, "busDrive", "");
    styleFader(master);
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
    setSize(1180, 560);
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
    auto meter = Rectangle<float>(getWidth() - 118.0f, 500.0f, 100.0f, 12.0f);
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
    auto row = [&](Slider& s) { s.setBounds(masterArea.removeFromTop(56)); };
    row(busThr); row(busRatio); row(busAttack); row(busRelease); row(busMakeup); row(busDrive);
    master.setBounds(masterArea.removeFromTop(100));
    busOn.setBounds(masterArea.removeFromTop(24));
    busAuto.setBounds(masterArea.removeFromTop(24));
    grLabel.setBounds(masterArea.removeFromTop(20));
}
