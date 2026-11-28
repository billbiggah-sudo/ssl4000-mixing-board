// Ssl4000ConsoleDsp.h — SSL 4000 E/G-style MIXING CONSOLE DSP core
// Header-only, C++17, no JUCE / no MPC SDK dependency.
// Shared by the MPC VST2 build (1 console channel + master bus, because an
// MPC insert is stereo) and the Desktop VST3 build (full 8-channel board).
//
// What is modelled, from the public behaviour of the 4000 E/G series:
//   Per channel (x8 on Desktop, x1 on the MPC insert):
//     - Mic/line preamp with transformer-style tanh drive
//     - 18 dB/oct high-pass filter, 12 dB/oct low-pass filter
//     - 4-band EQ: LF shelf/peak 30-300 Hz, LMF peak 200-2000 Hz,
//       HMF peak 600-7000 Hz, HF shelf/peak 1.5-16 kHz, +/-15 dB,
//       Black 242 (constant Q) / Brown 02 (Q widens with boost/cut)
//     - Gate / expander, VCA compressor (soft knee, feed-forward)
//     - EQ <-> Dynamics routing flip, as on the hardware
//     - VCA channel fader (-60..+10 dB), constant-power pan (-3 dB centre),
//       mute, solo-in-place
//   Master section:
//     - Mix-bus summing, optional bus drive (summing-amp saturation)
//     - SSL bus compressor — the "glue" comp: feed-forward VCA, ratios
//       2:1 / 4:1 / 10:1, attack 0.1-30 ms, release 100/300/600/1200 ms
//       + Auto (program-dependent), threshold -20..+20 dB, make-up 0-20 dB
//     - Master fader
//   Signal flow: channels -> sum -> bus drive -> bus comp -> master fader
//
// Original implementation, written from public 4000-series behaviour.
// "SSL", "Solid State Logic" and "4000" are trademarks of their owners.
// This is an "in the style of" emulation, not an official SSL product.
// SPDX-License-Identifier: MIT
#pragma once
#include "Ssl4000Dsp.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace ssl4000 {

// ---------------------------------------------------------------- Bus compressor
// The 4000 G master-bus compressor. Different animal from the channel comp:
// feed-forward VCA, fixed soft knee, 2/4/10 ratios, Auto release that
// follows the amount of gain reduction (fast after small GR, slow after
// deep GR — that is what makes it "glue" instead of pump).
struct BusCompParams {
    bool on = true;
    float thresholdDb = -10.0f;   // -20..+20
    float ratio = 2.0f;           // 2, 4, 10
    float attackMs = 3.0f;        // 0.1, 0.3, 1, 3, 10, 30
    float releaseMs = 300.0f;     // 100, 300, 600, 1200
    bool autoRelease = true;      // Auto: release follows GR
    float makeupDb = 0.0f;        // 0..+20
};

class BusCompressor {
public:
    void prepare(double sr) { sampleRate = (float)sr; reset(); }
    void reset() { env = 0; grDb = 0; grSmooth = 0; }
    void setParams(const BusCompParams& p) { params = p; }
    BusCompParams getParams() const { return params; }
    float getGainReductionDb() const { return grDb; }

    void processBlock(float* left, float* right, int n) {
        if (!params.on) { grDb = 0; return; }
        const float atk = 1.0f - std::exp(-1.0f / (params.attackMs * 0.001f * sampleRate));
        for (int i = 0; i < n; ++i) {
            float detDb = linToDb(std::max(std::abs(left[i]), std::abs(right[i])));
            // Detector: attack fast, release slow. Auto release stretches
            // the release as gain reduction gets deeper.
            float relMs = params.releaseMs;
            if (params.autoRelease) {
                float gr = std::max(0.0f, -grDb); // depth of current GR
                relMs = 100.0f + gr * 120.0f;     // ~100 ms at 0 dB GR, ~1.2 s at 9 dB
                relMs = clampf(relMs, 100.0f, 1200.0f);
            }
            const float rel = 1.0f - std::exp(-1.0f / (relMs * 0.001f * sampleRate));
            if (detDb > env) env += (detDb - env) * atk;
            else env += (detDb - env) * rel;
            // Soft knee, 6 dB wide, feed-forward VCA
            const float knee = 6.0f;
            const float over = env - params.thresholdDb;
            float gr = 0;
            if (over > knee / 2) gr = (1.0f - 1.0f / params.ratio) * over;
            else if (over > -knee / 2)
                gr = (1.0f - 1.0f / params.ratio) * (over + knee / 2) * (over + knee / 2) / (2 * knee);
            grSmooth += (gr - grSmooth) * 0.2f;
            grDb = -grSmooth;
            const float g = dbToLin(-grSmooth + params.makeupDb);
            left[i] *= g; right[i] *= g;
        }
    }

private:
    float sampleRate = 48000.0f;
    BusCompParams params;
    float env = 0, grDb = 0, grSmooth = 0;
};

// ---------------------------------------------------------------- Console channel
struct ConsoleChannel {
    Params strip;               // full 4000 channel strip params
    float faderDb = 0.0f;       // -60..+10, VCA fader
    float pan = 0.0f;           // -1 (L) .. +1 (R), 0 = centre
    bool mute = false;
    bool solo = false;
};

// ---------------------------------------------------------------- Console
// N stereo channels summed to one stereo mix bus.
// Desktop: N = 8 (8 stereo input buses in the VST3).
// MPC:     N = 1 (an MPC insert is stereo — the plugin is the console's
//          master section with one full console channel in front of it.
//          Load it on the mix bus.)
class Console {
public:
    static constexpr int kMaxChannels = 8;

    explicit Console(int numChannels = 8)
        : numChannels_(std::max(1, std::min(kMaxChannels, numChannels))),
          strips_(numChannels_), channels_(numChannels_) {}

    int numChannels() const { return numChannels_; }

    void prepare(double sr) {
        sampleRate_ = (float)sr;
        for (auto& s : strips_) s.prepare(sr);
        bus_.prepare(sr);
        reset();
    }
    void reset() {
        for (auto& s : strips_) s.reset();
        bus_.reset();
    }

    // --- per-channel setup (call between blocks, never per sample)
    void setChannelStrip(int ch, const Params& p) {
        if (!valid(ch)) return;
        channels_[ch].strip = p;
        strips_[ch].setParams(p);
    }
    void setChannelFader(int ch, float db) { if (valid(ch)) channels_[ch].faderDb = db; }
    void setChannelPan(int ch, float pan) { if (valid(ch)) channels_[ch].pan = clampf(pan, -1.0f, 1.0f); }
    void setChannelMute(int ch, bool m) { if (valid(ch)) channels_[ch].mute = m; }
    void setChannelSolo(int ch, bool s) { if (valid(ch)) channels_[ch].solo = s; }
    ConsoleChannel getChannel(int ch) const {
        return valid(ch) ? channels_[ch] : ConsoleChannel{};
    }

    // --- master section
    void setBusComp(const BusCompParams& p) { bus_.setParams(p); }
    BusCompParams getBusComp() const { return bus_.getParams(); }
    void setBusDrive(float d) { busDrive_ = clampf(d, 0.0f, 1.0f); }
    void setMasterDb(float db) { masterDb_ = db; }
    void setBypass(bool b) { bypass_ = b; }
    float getBusGainReductionDb() const { return bus_.getGainReductionDb(); }
    float getChannelGainReductionDb(int ch) const {
        return valid(ch) ? strips_[ch].getGainReductionDb() : 0.0f;
    }

    // Full board: inL/inR are arrays of numChannels() stereo buffers.
    // outL/outR are the stereo mix. In-place safe per channel (each
    // channel is processed into its own temp first, then summed).
    void processBlock(float* const* inL, float* const* inR,
                      float* outL, float* outR, int n) {
        if (bypass_) {
            // Bypass: channel 0 passes straight through, board off.
            for (int i = 0; i < n; ++i) { outL[i] = inL[0][i]; outR[i] = inR[0][i]; }
            return;
        }
        // Solo-in-place: if any channel is soloed, only soloed channels
        // are heard (a soloed channel beats its own mute, as on the desk).
        bool anySolo = false;
        for (int c = 0; c < numChannels_; ++c) if (channels_[c].solo) { anySolo = true; break; }

        for (int i = 0; i < n; ++i) { outL[i] = 0.0f; outR[i] = 0.0f; }
        for (int c = 0; c < numChannels_; ++c) {
            const bool audible = anySolo ? channels_[c].solo : !channels_[c].mute;
            if (!audible) continue;
            // Constant-power pan, -3 dB at centre.
            const float angle = (channels_[c].pan + 1.0f) * float(M_PI) / 4.0f;
            const float panL = std::cos(angle), panR = std::sin(angle);
            const float fader = channels_[c].faderDb <= -59.9f ? 0.0f : dbToLin(channels_[c].faderDb);
            for (int i = 0; i < n; ++i) {
                float l = inL[c][i], r = inR[c][i];
                float bufL[1] = { l }, bufR[1] = { r };
                // Run the sample through this channel's strip.
                strips_[c].processBlock(bufL, bufR, 1);
                outL[i] += bufL[0] * fader * panL;
                outR[i] += bufR[0] * fader * panR;
            }
        }
        processMaster(outL, outR, n);
    }

    // Stereo helper (MPC insert + tests): channel 0 + master bus.
    void processStereo(float* left, float* right, int n) {
        // processBlock sums into out, so use temp buffers to stay in place.
        std::vector<float> tmpL(left, left + n), tmpR(right, right + n);
        float* tL[1] = { tmpL.data() };
        float* tR[1] = { tmpR.data() };
        processBlock(tL, tR, left, right, n);
    }

private:
    bool valid(int ch) const { return ch >= 0 && ch < numChannels_; }

    void processMaster(float* outL, float* outR, int n) {
        // Summing-amp drive: gentle tanh saturation on the mix bus.
        if (busDrive_ > 0.001f) {
            const float d = 1.0f + busDrive_ * 3.0f;
            const float norm = fastTanh(d);
            for (int i = 0; i < n; ++i) {
                outL[i] = fastTanh(outL[i] * d) / norm;
                outR[i] = fastTanh(outR[i] * d) / norm;
            }
        }
        bus_.processBlock(outL, outR, n);
        const float master = dbToLin(masterDb_);
        for (int i = 0; i < n; ++i) {
            outL[i] = clampf(outL[i] * master, -2.0f, 2.0f);
            outR[i] = clampf(outR[i] * master, -2.0f, 2.0f);
        }
    }

    int numChannels_ = 8;
    float sampleRate_ = 48000.0f;
    std::vector<ChannelStrip> strips_;
    std::vector<ConsoleChannel> channels_;
    BusCompressor bus_;
    float busDrive_ = 0.0f;
    float masterDb_ = 0.0f;
    bool bypass_ = false;
};

} // namespace ssl4000
