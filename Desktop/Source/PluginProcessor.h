#pragma once
// JUCE 8 has no JuceHeader.h — include the modules directly.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Ssl4000ConsoleDsp.h"

// Ssl4000Console — Desktop VST3 / AU / Standalone, JUCE 8.
// The full 8-channel board: 8 stereo input buses, each a complete
// 4000 channel strip + fader / pan / mute / solo, summed to the
// SSL bus compressor and master fader. Same DSP core as the MPC build.
class Ssl4000ConsoleProcessor : public juce::AudioProcessor {
public:
    static constexpr int kNumChannels = 8;

    Ssl4000ConsoleProcessor();
    const juce::String getName() const override { return "Ssl4000Console"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void prepareToPlay(double sr, int maxBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    float getBusGainReductionDb() const { return console_.getBusGainReductionDb(); }
    float getChannelGainReductionDb(int ch) const { return console_.getChannelGainReductionDb(ch); }
    static juce::String channelParamId(int ch, const juce::String& name) {
        return "ch" + juce::String(ch + 1) + "_" + name;
    }

private:
    ssl4000::Console console_;
    void syncParamsFromApvts();
    // Temp buffers: one stereo pair per console channel, sized in prepare.
    std::vector<float> tempL_, tempR_;
    int tempSize_ = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ssl4000ConsoleProcessor)
};
