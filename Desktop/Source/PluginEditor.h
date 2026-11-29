#pragma once
// JUCE 8 has no JuceHeader.h — include the modules directly.
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Desktop editor: the board as it sits on the desk — 8 channel columns
// (EQ gains, channel comp threshold, fader, pan, mute, solo) plus a
// master section with the bus compressor, bus drive, master fader and
// a gain-reduction meter. Full per-channel strip editing (frequencies,
// gate, EQ type, routing) is exposed to the host as automatable
// parameters; the knobs shown here are the ones you reach for while mixing.
class Ssl4000ConsoleEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Ssl4000ConsoleEditor(Ssl4000ConsoleProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }

    struct ChannelColumn : public juce::Component {
        ChannelColumn(Ssl4000ConsoleProcessor& proc, int ch);
        void resized() override;
        juce::Slider lfGain, lmfGain, hmfGain, hfGain, compThr, fader, pan;
        juce::ToggleButton mute, solo;
        juce::Label title;
        std::vector<std::unique_ptr<juce::Label>> labels;
        std::vector<juce::Label*> knobLabels;
        juce::Label* faderLabel = nullptr;
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliders;
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttons;
    };

    Ssl4000ConsoleProcessor& proc_;
    std::vector<std::unique_ptr<ChannelColumn>> channels_;
    juce::Slider busThr, busRatio, busAttack, busRelease, busMakeup, busDrive, master;
    juce::ToggleButton busOn, busAuto;
    juce::Label busTitle, grLabel;
    std::vector<std::unique_ptr<juce::Label>> labels_;
    std::vector<juce::Label*> knobLabels_;
    juce::Label* masterLabel_ = nullptr;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliders_;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttons_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ssl4000ConsoleEditor)
};
