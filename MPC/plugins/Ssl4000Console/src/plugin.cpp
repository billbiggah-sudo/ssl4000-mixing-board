// Ssl4000Console.cpp — SSL 4000 E/G-style MIXING CONSOLE for MPC standalone
// SPDX-License-Identifier: MIT
// Verified against the MPC Plugin SDK in ~/workspace/mpc-ssl4000/sdk/
//   framework/mpc_plugin.h, docs/plugin-folder-format.md, docs/host-contract.md
//   docs/knob-fx.md, AGENTS.md (SDK house rules)
//
// What it is — and what it honestly is not:
//   A real 4000 console is 24-48 channels summed to a mix bus. An MPC
//   effect insert is STEREO (2 in / 2 out, 44.1 kHz, no MIDI), so one
//   insert cannot host 8 channels. On the MPC this plugin is the
//   console's MASTER SECTION with one full console channel in front of
//   it: load it on your mix bus (or on a track) and you get the whole
//   4000 channel strip + the famous bus compressor + master fader.
//   The full 8-channel board lives in the Desktop VST3 build in this
//   repo (Desktop/), where a DAW can feed it 8 stereo inputs.
//   Both builds share the same DSP core (Ssl4000ConsoleDsp.h).
//
// Signal flow (stereo, per block):
//   in -> trim -> fastTanh drive -> HPF (18 dB/oct) -> LPF (12 dB/oct)
//      -> EQ (4-band, Black 242 / Brown 02) <-> Dynamics (Gate -> VCA Comp)
//      -> channel fader + constant-power pan (-3 dB centre)
//      -> mix-bus drive -> BUS COMPRESSOR (feed-forward VCA, 2/4/10,
//         attack 0.1-30 ms, release 100/300/600/1200 ms + Auto,
//         threshold -20..+20 dB, make-up 0-20 dB)
//      -> Master fader -> out
// Mute / solo are in the parameter list for the Desktop board; on the
// MPC's single channel, Mute silences the insert and Solo is a no-op
// (one channel is always the soloed one).
//
// DSP lives in Ssl4000Dsp.h + Ssl4000ConsoleDsp.h (copied into src/ —
// AGENTS.md: split DSP into headers under src/).
// No allocation, locks, logging or I/O in process(). Coefficients are
// updated once per block, not per sample. Drive uses fastTanh, not std::tanh.
//
// Identity — permanent once users have projects:
//   name "Ssl4000Console", vendor "Fleet Warzone", uid "FwC8"
//   = MPC_FOURCC('F','w','C','8'). Parameter 0 is Master (master volume),
//   harmless: the host nudges parameter 0 on every load.
//   Do NOT reorder parameters — append new ones at the end.
//   Manufacturer used here is Fleet Warzone (Bill's brand — same as the
//   Ssl4000Channel strip). If you want a different manufacturer, change
//   it in plugin.json, PluginInfo and the output folder name together,
//   before anyone saves a project with it.
//
// Licence note: original DSP "in the style of" the SSL 4000 E/G.
// "SSL" / "Solid State Logic" are trademarks of their owners.
// Do not sell this as an official SSL product.

#include "mpc_plugin.h"
#include "Ssl4000ConsoleDsp.h"

class Ssl4000Console : public mpc::Plugin {
public:
    // Parameter order is permanent. See header note.
    enum Params {
        kMaster,        // 0 — master fader, harmless nudge target
        kDrive,         // 1
        kTrim,          // 2
        kHpfOn,         // 3
        kHpfFreq,       // 4
        kLpfOn,         // 5
        kLpfFreq,       // 6
        kEqOn,          // 7
        kEqType,        // 8  Black / Brown
        kLfGain,        // 9
        kLfFreq,        // 10
        kLfMode,        // 11 Shelf / Peak
        kLmfGain,       // 12
        kLmfFreq,       // 13
        kHmfGain,       // 14
        kHmfFreq,       // 15
        kHfGain,        // 16
        kHfFreq,        // 17
        kGateOn,        // 18
        kGateThr,       // 19
        kGateRange,     // 20
        kCompOn,        // 21
        kCompThr,       // 22
        kCompRatio,     // 23
        kCompAttack,    // 24
        kCompRelease,   // 25
        kCompMakeup,    // 26
        kDynBeforeEq,   // 27
        kBypass,        // 28
        kChFader,       // 29 channel VCA fader
        kPan,           // 30 -1 L .. +1 R
        kMute,          // 31
        kSolo,          // 32 (no-op on the 1-channel MPC insert)
        kBusOn,         // 33 bus compressor
        kBusThr,        // 34
        kBusRatio,      // 35
        kBusAttack,     // 36
        kBusRelease,    // 37
        kBusAuto,       // 38 Auto release
        kBusMakeup,     // 39
        kBusDrive,      // 40 mix-bus drive
        kNumParams
    };

    static mpc::PluginInfo makeInfo() {
        mpc::PluginInfo i;
        i.name = "Ssl4000Console";
        i.vendor = "Fleet Warzone";
        i.uniqueId = MPC_FOURCC('F', 'w', 'C', '8'); // == "uid" in plugin.json
        i.version = 1000; // 1.0.0
        i.isInstrument = false; // effect
        i.numInputs = 2;
        i.numOutputs = 2;
        return i;
    }

    Ssl4000Console() : mpc::Plugin(makeInfo()), console_(1) {
        using namespace mpc;
        addParam(floatParam("master", "Master", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("drive", "Drive", 0.0f, 1.0f, 0.0f, "", 2));
        addParam(floatParam("trim", "Trim", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(boolParam("hpfOn", "HPF", false));
        addParam(logParam("hpfFreq", "HPF Freq", 30.0f, 300.0f, 80.0f, "Hz", 0));
        addParam(boolParam("lpfOn", "LPF", false));
        addParam(logParam("lpfFreq", "LPF Freq", 3000.0f, 18000.0f, 16000.0f, "Hz", 0));
        addParam(boolParam("eqOn", "EQ", true));
        addParam(choiceParam("eqType", "EQ Type", {"Black", "Brown"}, 0));
        addParam(floatParam("lfGain", "LF Gain", -15.0f, 15.0f, 0.0f, "dB", 1));
        addParam(logParam("lfFreq", "LF Freq", 30.0f, 300.0f, 100.0f, "Hz", 0));
        addParam(choiceParam("lfMode", "LF Mode", {"Shelf", "Peak"}, 0));
        addParam(floatParam("lmfGain", "LMF Gain", -15.0f, 15.0f, 0.0f, "dB", 1));
        addParam(logParam("lmfFreq", "LMF Freq", 200.0f, 2000.0f, 800.0f, "Hz", 0));
        addParam(floatParam("hmfGain", "HMF Gain", -15.0f, 15.0f, 0.0f, "dB", 1));
        addParam(logParam("hmfFreq", "HMF Freq", 600.0f, 7000.0f, 3000.0f, "Hz", 0));
        addParam(floatParam("hfGain", "HF Gain", -15.0f, 15.0f, 0.0f, "dB", 1));
        addParam(logParam("hfFreq", "HF Freq", 1500.0f, 16000.0f, 8000.0f, "Hz", 0));
        addParam(boolParam("gateOn", "Gate", false));
        addParam(floatParam("gateThr", "Gate Thr", -80.0f, 0.0f, -60.0f, "dB", 0));
        addParam(floatParam("gateRange", "Gate Range", 0.0f, 60.0f, 40.0f, "dB", 0));
        addParam(boolParam("compOn", "Comp", true));
        addParam(floatParam("compThr", "Comp Thr", -40.0f, 20.0f, -10.0f, "dB", 0));
        addParam(floatParam("compRatio", "Comp Ratio", 1.0f, 20.0f, 4.0f, ":1", 1));
        addParam(logParam("compAttack", "Comp Attack", 0.1f, 30.0f, 3.0f, "ms", 1));
        addParam(logParam("compRelease", "Comp Release", 100.0f, 1200.0f, 300.0f, "ms", 0));
        addParam(floatParam("compMakeup", "Make-up", 0.0f, 24.0f, 0.0f, "dB", 1));
        addParam(boolParam("dynBeforeEq", "Dyn>EQ", false));
        addParam(boolParam("bypass", "Bypass", false));
        addParam(floatParam("chFader", "Ch Fader", -60.0f, 10.0f, 0.0f, "dB", 1));
        addParam(floatParam("pan", "Pan", -1.0f, 1.0f, 0.0f, "", 2));
        addParam(boolParam("mute", "Mute", false));
        addParam(boolParam("solo", "Solo", false));
        addParam(boolParam("busOn", "Bus Comp", true));
        addParam(floatParam("busThr", "Bus Thr", -20.0f, 20.0f, -10.0f, "dB", 0));
        addParam(floatParam("busRatio", "Bus Ratio", 2.0f, 10.0f, 2.0f, ":1", 0));
        addParam(logParam("busAttack", "Bus Attack", 0.1f, 30.0f, 3.0f, "ms", 1));
        addParam(logParam("busRelease", "Bus Release", 100.0f, 1200.0f, 300.0f, "ms", 0));
        addParam(boolParam("busAuto", "Bus Auto", true));
        addParam(floatParam("busMakeup", "Bus Makeup", 0.0f, 20.0f, 0.0f, "dB", 1));
        addParam(floatParam("busDrive", "Bus Drive", 0.0f, 1.0f, 0.0f, "", 2));
        if (numParams() != kNumParams) mpc::log("Ssl4000Console: parameter count mismatch");

        // Programs are plain values in parameter order (41 values each).
        // Order: Master, Drive, Trim, HPF, HPF Freq, LPF, LPF Freq,
        //   EQ, EQ Type, LF Gain, LF Freq, LF Mode, LMF Gain, LMF Freq,
        //   HMF Gain, HMF Freq, HF Gain, HF Freq, Gate, Gate Thr, Gate Range,
        //   Comp, Comp Thr, Comp Ratio, Comp Attack, Comp Release, Make-up,
        //   Dyn>EQ, Bypass, Ch Fader, Pan, Mute, Solo,
        //   Bus Comp, Bus Thr, Bus Ratio, Bus Attack, Bus Release, Bus Auto,
        //   Bus Makeup, Bus Drive
        addProgram("Default",      {0, 0, 0, 0, 80, 0, 16000, 1, 0, 0, 100, 0, 0, 800, 0, 3000, 0, 8000, 0, -60, 40, 1, -10, 4, 3, 300, 0, 0, 0, 0, 0, 0, 0, 1, -10, 2, 3, 300, 1, 0, 0});
        addProgram("Mix Bus Glue", {0, 0.1f, 0, 0, 80, 0, 16000, 1, 0, 0, 100, 0, 0, 800, 0, 3000, 0, 8000, 0, -60, 40, 1, -8, 2, 10, 300, 2, 0, 0, 0, 0, 0, 0, 1, -8, 2, 10, 300, 1, 2, 0.1f});
        addProgram("Drums Punch",  {0, 0.25f, 0, 0, 80, 0, 16000, 1, 0, 3, 100, 0, 0, 800, 2, 3000, 0, 8000, 0, -60, 40, 1, -12, 4, 1, 100, 0, 0, 0, 0, 0, 0, 0, 1, -12, 4, 3, 300, 1, 0, 0});
        addProgram("Vocal Gentle", {0, 0, 0, 1, 80, 0, 16000, 1, 0, 0, 100, 0, 0, 800, 2, 3000, 2, 8000, 0, -60, 40, 1, -14, 3, 3, 300, 0, 0, 0, 0, 0, 0, 0, 1, -10, 2, 3, 300, 1, 0, 0});
        addProgram("Bass Weight",  {0, 0, 0, 0, 80, 0, 16000, 1, 0, 4, 80, 0, 0, 800, 0, 3000, 0, 8000, 0, -60, 40, 1, -10, 4, 3, 300, 0, 0, 0, 0, 0, 0, 0, 1, -10, 2, 3, 300, 1, 0, 0});
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override {
        console_.prepare(sampleRate);
    }
    void reset() override { console_.reset(); }

    void process(mpc::ProcessContext& ctx) override {
        // Per-block parameter read — no allocation, no I/O.
        ssl4000::Params p;
        p.outputDb = 0.0f; // strip output is 0 here; Master fader is separate
        p.drive = get(kDrive);
        p.inputTrimDb = get(kTrim);
        p.hpfOn = getBool(kHpfOn); p.hpfFreq = get(kHpfFreq);
        p.lpfOn = getBool(kLpfOn); p.lpfFreq = get(kLpfFreq);
        p.eqOn = getBool(kEqOn); p.eqType = getInt(kEqType);
        p.lfGainDb = get(kLfGain); p.lfFreq = get(kLfFreq); p.lfMode = getInt(kLfMode);
        p.lmfGainDb = get(kLmfGain); p.lmfFreq = get(kLmfFreq);
        p.hmfGainDb = get(kHmfGain); p.hmfFreq = get(kHmfFreq);
        p.hfGainDb = get(kHfGain); p.hfFreq = get(kHfFreq);
        p.gateOn = getBool(kGateOn); p.gateThresholdDb = get(kGateThr); p.gateRangeDb = get(kGateRange);
        p.compOn = getBool(kCompOn); p.compThresholdDb = get(kCompThr); p.compRatio = get(kCompRatio);
        p.compAttackMs = get(kCompAttack); p.compReleaseMs = get(kCompRelease); p.compMakeupDb = get(kCompMakeup);
        p.dynBeforeEq = getBool(kDynBeforeEq);
        p.bypass = getBool(kBypass);
        console_.setChannelStrip(0, p);
        console_.setChannelFader(0, get(kChFader));
        console_.setChannelPan(0, get(kPan));
        console_.setChannelMute(0, getBool(kMute));
        console_.setChannelSolo(0, getBool(kSolo));

        ssl4000::BusCompParams bp;
        bp.on = getBool(kBusOn);
        bp.thresholdDb = get(kBusThr);
        bp.ratio = get(kBusRatio);
        bp.attackMs = get(kBusAttack);
        bp.releaseMs = get(kBusRelease);
        bp.autoRelease = getBool(kBusAuto);
        bp.makeupDb = get(kBusMakeup);
        console_.setBusComp(bp);
        console_.setBusDrive(get(kBusDrive));
        console_.setMasterDb(get(kMaster));
        console_.setBypass(getBool(kBypass));

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        // Processing is in place on the MPC: copy input to output first
        // when the buffers differ, then run the console in place.
        if (outL != inL || outR != inR) {
            for (int i = 0; i < ctx.numFrames; ++i) { outL[i] = inL[i]; outR[i] = inR[i]; }
        }
        console_.processStereo(outL, outR, ctx.numFrames);
    }

private:
    ssl4000::Console console_; // 1 channel on the MPC — see header note
};

MPC_PLUGIN_ENTRY(Ssl4000Console)
