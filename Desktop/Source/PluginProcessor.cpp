#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static void addStripParams(AudioProcessorValueTreeState::ParameterLayout& layout,
                           const String& prefix, bool firstChannel) {
    auto f = [&](const String& id, const String& name, float lo, float hi, float def) {
        layout.add(std::make_unique<AudioParameterFloat>(
            ParameterID{prefix + id, 1}, name, NormalisableRange<float>(lo, hi), def,
            AudioParameterFloatAttributes().withStringFromValueFunction(
                [](float v, int) { return String(v, 2); })));
    };
    auto b = [&](const String& id, const String& name, bool def) {
        layout.add(std::make_unique<AudioParameterBool>(
            ParameterID{prefix + id, 1}, name, def));
    };
    auto ch = [&](const String& id, const String& name, StringArray choices, int def) {
        layout.add(std::make_unique<AudioParameterChoice>(
            ParameterID{prefix + id, 1}, name, choices, def));
    };
    f("drive", "Drive", 0.0f, 1.0f, 0.0f);
    f("trim", "Trim", -12.0f, 12.0f, 0.0f);
    b("hpfOn", "HPF", false);
    f("hpfFreq", "HPF Freq", 30.0f, 300.0f, 80.0f);
    b("lpfOn", "LPF", false);
    f("lpfFreq", "LPF Freq", 3000.0f, 18000.0f, 16000.0f);
    b("eqOn", "EQ", true);
    ch("eqType", "EQ Type", {"Black", "Brown"}, 0);
    f("lfGain", "LF Gain", -15.0f, 15.0f, 0.0f);
    f("lfFreq", "LF Freq", 30.0f, 300.0f, 100.0f);
    ch("lfMode", "LF Mode", {"Shelf", "Peak"}, 0);
    f("lmfGain", "LMF Gain", -15.0f, 15.0f, 0.0f);
    f("lmfFreq", "LMF Freq", 200.0f, 2000.0f, 800.0f);
    f("hmfGain", "HMF Gain", -15.0f, 15.0f, 0.0f);
    f("hmfFreq", "HMF Freq", 600.0f, 7000.0f, 3000.0f);
    f("hfGain", "HF Gain", -15.0f, 15.0f, 0.0f);
    f("hfFreq", "HF Freq", 1500.0f, 16000.0f, 8000.0f);
    b("gateOn", "Gate", false);
    f("gateThr", "Gate Thr", -80.0f, 0.0f, -60.0f);
    f("gateRange", "Gate Range", 0.0f, 60.0f, 40.0f);
    b("compOn", "Comp", true);
    f("compThr", "Comp Thr", -40.0f, 20.0f, -10.0f);
    f("compRatio", "Comp Ratio", 1.0f, 20.0f, 4.0f);
    f("compAttack", "Comp Attack", 0.1f, 30.0f, 3.0f);
    f("compRelease", "Comp Release", 100.0f, 1200.0f, 300.0f);
    f("compMakeup", "Make-up", 0.0f, 24.0f, 0.0f);
    b("dynBeforeEq", "Dyn>EQ", false);
    f("chFader", "Ch Fader", -60.0f, 10.0f, 0.0f);
    f("pan", "Pan", -1.0f, 1.0f, 0.0f);
    b("mute", "Mute", false);
    b("solo", "Solo", false);
    (void)firstChannel;
}

AudioProcessorValueTreeState::ParameterLayout
Ssl4000ConsoleProcessor::createParameterLayout() {
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (int c = 0; c < kNumChannels; ++c)
        addStripParams(layout, "ch" + String(c + 1) + "_", c == 0);
    auto f = [&](const String& id, const String& name, float lo, float hi, float def) {
        layout.add(std::make_unique<AudioParameterFloat>(
            ParameterID{id, 1}, name, NormalisableRange<float>(lo, hi), def,
            AudioParameterFloatAttributes().withStringFromValueFunction(
                [](float v, int) { return String(v, 2); })));
    };
    auto b = [&](const String& id, const String& name, bool def) {
        layout.add(std::make_unique<AudioParameterBool>(ParameterID{id, 1}, name, def));
    };
    b("busOn", "Bus Comp", true);
    f("busThr", "Bus Thr", -20.0f, 20.0f, -10.0f);
    f("busRatio", "Bus Ratio", 2.0f, 10.0f, 2.0f);
    f("busAttack", "Bus Attack", 0.1f, 30.0f, 3.0f);
    f("busRelease", "Bus Release", 100.0f, 1200.0f, 300.0f);
    b("busAuto", "Bus Auto", true);
    f("busMakeup", "Bus Makeup", 0.0f, 20.0f, 0.0f);
    f("busDrive", "Bus Drive", 0.0f, 1.0f, 0.0f);
    f("master", "Master", -12.0f, 12.0f, 0.0f);
    b("bypass", "Bypass", false);
    return layout;
}

Ssl4000ConsoleProcessor::Ssl4000ConsoleProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Channel 1", AudioChannelSet::stereo(), true)
                         .withInput("Channel 2", AudioChannelSet::stereo(), true)
                         .withInput("Channel 3", AudioChannelSet::stereo(), true)
                         .withInput("Channel 4", AudioChannelSet::stereo(), true)
                         .withInput("Channel 5", AudioChannelSet::stereo(), true)
                         .withInput("Channel 6", AudioChannelSet::stereo(), true)
                         .withInput("Channel 7", AudioChannelSet::stereo(), true)
                         .withInput("Channel 8", AudioChannelSet::stereo(), true)
                         .withOutput("Mix Bus", AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Ssl4000Console", createParameterLayout()),
      console_(kNumChannels) {}

bool Ssl4000ConsoleProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::stereo()) return false;
    if (layouts.inputBuses.size() != (size_t)kNumChannels) return false;
    for (auto& in : layouts.inputBuses)
        if (in != AudioChannelSet::stereo()) return false;
    return true;
}

void Ssl4000ConsoleProcessor::prepareToPlay(double sr, int maxBlock) {
    console_.prepare(sr);
    tempSize_ = std::max(64, maxBlock);
    tempL_.assign((size_t)kNumChannels * tempSize_, 0.0f);
    tempR_.assign((size_t)kNumChannels * tempSize_, 0.0f);
}

void Ssl4000ConsoleProcessor::syncParamsFromApvts() {
    auto get = [&](const String& id) {
        return apvts.getRawParameterValue(id)->load();
    };
    auto getB = [&](const String& id) {
        return apvts.getRawParameterValue(id)->load() > 0.5f;
    };
    for (int c = 0; c < kNumChannels; ++c) {
        const String p = "ch" + String(c + 1) + "_";
        ssl4000::Params s;
        s.outputDb = 0.0f;
        s.drive = get(p + "drive");
        s.inputTrimDb = get(p + "trim");
        s.hpfOn = getB(p + "hpfOn"); s.hpfFreq = get(p + "hpfFreq");
        s.lpfOn = getB(p + "lpfOn"); s.lpfFreq = get(p + "lpfFreq");
        s.eqOn = getB(p + "eqOn"); s.eqType = (int)get(p + "eqType");
        s.lfGainDb = get(p + "lfGain"); s.lfFreq = get(p + "lfFreq"); s.lfMode = (int)get(p + "lfMode");
        s.lmfGainDb = get(p + "lmfGain"); s.lmfFreq = get(p + "lmfFreq");
        s.hmfGainDb = get(p + "hmfGain"); s.hmfFreq = get(p + "hmfFreq");
        s.hfGainDb = get(p + "hfGain"); s.hfFreq = get(p + "hfFreq");
        s.gateOn = getB(p + "gateOn"); s.gateThresholdDb = get(p + "gateThr"); s.gateRangeDb = get(p + "gateRange");
        s.compOn = getB(p + "compOn"); s.compThresholdDb = get(p + "compThr"); s.compRatio = get(p + "compRatio");
        s.compAttackMs = get(p + "compAttack"); s.compReleaseMs = get(p + "compRelease"); s.compMakeupDb = get(p + "compMakeup");
        s.dynBeforeEq = getB(p + "dynBeforeEq");
        s.bypass = false;
        console_.setChannelStrip(c, s);
        console_.setChannelFader(c, get(p + "chFader"));
        console_.setChannelPan(c, get(p + "pan"));
        console_.setChannelMute(c, getB(p + "mute"));
        console_.setChannelSolo(c, getB(p + "solo"));
    }
    ssl4000::BusCompParams bp;
    bp.on = getB("busOn");
    bp.thresholdDb = get("busThr");
    bp.ratio = get("busRatio");
    bp.attackMs = get("busAttack");
    bp.releaseMs = get("busRelease");
    bp.autoRelease = getB("busAuto");
    bp.makeupDb = get("busMakeup");
    console_.setBusComp(bp);
    console_.setBusDrive(get("busDrive"));
    console_.setMasterDb(get("master"));
    console_.setBypass(getB("bypass"));
}

void Ssl4000ConsoleProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer&) {
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    syncParamsFromApvts();

    // Copy each input bus into preallocated temps (the output bus may
    // alias the first input bus, so never process in place here).
    float* inL[kNumChannels];
    float* inR[kNumChannels];
    for (int c = 0; c < kNumChannels; ++c) {
        const float* srcL = buffer.getReadPointer(c * 2);
        const float* srcR = buffer.getReadPointer(c * 2 + 1);
        float* dstL = tempL_.data() + (size_t)c * tempSize_;
        float* dstR = tempR_.data() + (size_t)c * tempSize_;
        for (int i = 0; i < n; ++i) { dstL[i] = srcL[i]; dstR[i] = srcR[i]; }
        inL[c] = dstL; inR[c] = dstR;
    }
    float* outL = buffer.getWritePointer(0);
    float* outR = buffer.getWritePointer(1);
    // Process in slices if the host hands us more than the temp size.
    int done = 0;
    while (done < n) {
        const int chunk = std::min(tempSize_, n - done);
        float* cL[kNumChannels];
        float* cR[kNumChannels];
        for (int c = 0; c < kNumChannels; ++c) {
            cL[c] = inL[c] + done; cR[c] = inR[c] + done;
        }
        console_.processBlock(cL, cR, outL + done, outR + done, chunk);
        done += chunk;
    }
    // Clear any extra output channels the host gave us.
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, n);
}

void Ssl4000ConsoleProcessor::getStateInformation(MemoryBlock& dest) {
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}

void Ssl4000ConsoleProcessor::setStateInformation(const void* data, int size) {
    std::unique_ptr<XmlElement> xml(getXmlFromBinary(data, size));
    if (xml && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(ValueTree::fromXml(*xml));
}

AudioProcessorEditor* Ssl4000ConsoleProcessor::createEditor() {
    return new Ssl4000ConsoleEditor(*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Ssl4000ConsoleProcessor();
}
