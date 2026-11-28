// Ssl4000Dsp.h — SSL 4000 E/G-style channel strip DSP core
// Header-only, C++17, no JUCE / no MPC SDK dependency.
// Original implementation from public 4000-series behaviour.
// Use it from the MPC VST2 wrapper and from the JUCE VST3 wrapper.
// Sample rate: call prepare(sampleRate) before processing.
// Stereo: processBlock(float* L, float* R, int numSamples)
#pragma once
#include <cmath>
#include <algorithm>
#include <vector>

namespace ssl4000 {

inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
// Fast tanh (Pade approximation, as in the SDK framework dsp/math.h, MIT).
// Avoids std::tanh per-sample on slow ARM — see SDK AGENTS.md CPU rule.
inline float fastTanh(float x) {
    if (x > 4.97f) return 1.0f;
    if (x < -4.97f) return -1.0f;
    const float x2 = x * x;
    const float a = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float b = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return a / b;
}
inline float dbToLin(float db) { return std::pow(10.0f, db / 20.0f); }
inline float linToDb(float lin) {
    return 20.0f * std::log10(std::max(lin, 1e-9f));
}

// ---------------------------------------------------------------- Biquad (RBJ cookbook)
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void reset() { x1 = x2 = y1 = y2 = 0; }
    float process(float x) {
        float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
    void setPeaking(float sr, float freq, float q, float gainDb) {
        float A = std::pow(10.0f, gainDb / 40.0f);
        float w = 2.0f * float(M_PI) * freq / sr;
        float cw = std::cos(w), sw = std::sin(w);
        float alpha = sw / (2.0f * q);
        float a0 = 1.0f + alpha / A;
        b0 = (1.0f + alpha * A) / a0; b1 = -2.0f * cw / a0; b2 = (1.0f - alpha * A) / a0;
        a1 = -2.0f * cw / a0; a2 = (1.0f - alpha / A) / a0;
    }
    void setLowShelf(float sr, float freq, float q, float gainDb) {
        float A = std::pow(10.0f, gainDb / 40.0f);
        float w = 2.0f * float(M_PI) * freq / sr;
        float cw = std::cos(w), sw = std::sin(w);
        float alpha = sw / (2.0f * q);
        float sqA = std::sqrt(A);
        float a0 = (A + 1.0f) + (A - 1.0f) * cw + 2.0f * sqA * alpha;
        b0 = A * ((A + 1.0f) - (A - 1.0f) * cw + 2.0f * sqA * alpha) / a0;
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cw) / a0;
        b2 = A * ((A + 1.0f) - (A - 1.0f) * cw - 2.0f * sqA * alpha) / a0;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cw) / a0;
        a2 = ((A + 1.0f) + (A - 1.0f) * cw - 2.0f * sqA * alpha) / a0;
    }
    void setHighShelf(float sr, float freq, float q, float gainDb) {
        float A = std::pow(10.0f, gainDb / 40.0f);
        float w = 2.0f * float(M_PI) * freq / sr;
        float cw = std::cos(w), sw = std::sin(w);
        float alpha = sw / (2.0f * q);
        float sqA = std::sqrt(A);
        float a0 = (A + 1.0f) - (A - 1.0f) * cw + 2.0f * sqA * alpha;
        b0 = A * ((A + 1.0f) + (A - 1.0f) * cw + 2.0f * sqA * alpha) / a0;
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw) / a0;
        b2 = A * ((A + 1.0f) + (A - 1.0f) * cw - 2.0f * sqA * alpha) / a0;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cw) / a0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cw - 2.0f * sqA * alpha) / a0;
    }
    void setHighPass(float sr, float freq, float q = 0.7071f) {
        float w = 2.0f * float(M_PI) * freq / sr;
        float cw = std::cos(w), sw = std::sin(w);
        float alpha = sw / (2.0f * q);
        float a0 = 1.0f + alpha;
        b0 = (1.0f + cw) / 2.0f / a0; b1 = -(1.0f + cw) / a0; b2 = (1.0f + cw) / 2.0f / a0;
        a1 = -2.0f * cw / a0; a2 = (1.0f - alpha) / a0;
    }
    void setLowPass(float sr, float freq, float q = 0.7071f) {
        float w = 2.0f * float(M_PI) * freq / sr;
        float cw = std::cos(w), sw = std::sin(w);
        float alpha = sw / (2.0f * q);
        float a0 = 1.0f + alpha;
        b0 = (1.0f - cw) / 2.0f / a0; b1 = (1.0f - cw) / a0; b2 = (1.0f - cw) / 2.0f / a0;
        a1 = -2.0f * cw / a0; a2 = (1.0f - alpha) / a0;
    }
};

// 1-pole HP for the 3rd stage of the 18 dB/oct HPF (12 dB biquad + 6 dB 1-pole)
struct OnePoleHP {
    float z = 0, a = 0;
    void set(float sr, float freq) {
        float rc = 1.0f / (2.0f * float(M_PI) * freq);
        float dt = 1.0f / sr;
        a = rc / (rc + dt);
    }
    float process(float x) { z = a * (z + x - z); return x - z; }
    // simpler stable form: y = a*(y_prev + x - x_prev)
    float xPrev = 0, yPrev = 0;
    float process2(float x) {
        float y = a * (yPrev + x - xPrev);
        xPrev = x; yPrev = y; return y;
    }
    void reset() { z = xPrev = yPrev = 0; }
};

// ---------------------------------------------------------------- Params
struct Params {
    // Preamp / input
    float drive = 0.0f;        // 0..1, transformer-style saturation
    float inputTrimDb = 0.0f;  // -12..+12
    // Filters
    bool hpfOn = false; float hpfFreq = 80.0f;   // 30..300 Hz
    bool lpfOn = false; float lpfFreq = 16000.0f; // 3k..18k Hz
    // EQ — Black 242 = constant Q, Brown 02 = Q widens with boost/cut
    bool eqOn = true; int eqType = 0; // 0 Black, 1 Brown
    float lfGainDb = 0.0f; float lfFreq = 100.0f; int lfMode = 0; // 0 shelf, 1 peak
    float lmfGainDb = 0.0f; float lmfFreq = 800.0f; float lmfQ = 1.0f;
    float hmfGainDb = 0.0f; float hmfFreq = 3000.0f; float hmfQ = 1.0f;
    float hfGainDb = 0.0f; float hfFreq = 8000.0f; int hfMode = 0; // 0 shelf, 1 peak
    // Gate / expander
    bool gateOn = false; int gateMode = 0; // 0 gate, 1 expander
    float gateThresholdDb = -60.0f; float gateRangeDb = 40.0f;
    float gateAttackMs = 1.0f; float gateHoldMs = 20.0f; float gateReleaseMs = 100.0f;
    // Compressor — VCA, soft knee, feed-forward
    bool compOn = true;
    float compThresholdDb = -10.0f; float compRatio = 4.0f; // 2,4,10,20
    float compAttackMs = 3.0f; // 0.1,0.3,1,3,10,30
    float compReleaseMs = 300.0f; bool compAutoRelease = false; // 100,300,600,1200,auto
    float compMakeupDb = 0.0f;
    // Routing / output
    bool dynBeforeEq = false; // false = EQ -> Dyn (SSL default), true = Dyn -> EQ
    float outputDb = 0.0f;    // -12..+12
    bool bypass = false;
};

// ---------------------------------------------------------------- Channel strip
class ChannelStrip {
public:
    void prepare(double sr) {
        sampleRate = (float)sr;
        reset();
        updateCoefficients();
    }
    void reset() {
        for (auto* b : allBiquads()) b->reset();
        hpExtra[0].reset(); hpExtra[1].reset();
        compEnv = gateEnv = 0; gateHoldCounter = 0;
        grDb = gateRedDb = grSmooth = 0;
    }
    void setParams(const Params& p) {
        params = p;
        updateCoefficients();
    }
    Params getParams() const { return params; }
    float getGainReductionDb() const { return grDb; }
    float getGateReductionDb() const { return gateRedDb; }

    void processBlock(float* left, float* right, int n) {
        if (params.bypass) return;
        for (int i = 0; i < n; ++i) {
            float l = left[i], r = right[i];
            // --- preamp: trim + tanh drive (even-order-ish colour, gain-compensated)
            float trim = dbToLin(params.inputTrimDb);
            l *= trim; r *= trim;
            if (params.drive > 0.001f) {
                float d = 1.0f + params.drive * 3.0f;
                l = fastTanh(l * d) / fastTanh(d) * (1.0f + params.drive * 0.2f);
                r = fastTanh(r * d) / fastTanh(d) * (1.0f + params.drive * 0.2f);
            }
            // --- filters
            if (params.hpfOn) { l = hpExtra[0].process2(hpf[0].process(l)); r = hpExtra[1].process2(hpf[1].process(r)); }
            if (params.lpfOn) { l = lpf[0].process(l); r = lpf[1].process(r); }

            if (!params.dynBeforeEq) {
                processEq(l, r);
                processDynamics(l, r);
            } else {
                processDynamics(l, r);
                processEq(l, r);
            }
            float out = dbToLin(params.outputDb);
            left[i] = clampf(l * out, -2.0f, 2.0f);
            right[i] = clampf(r * out, -2.0f, 2.0f);
        }
    }

private:
    float sampleRate = 48000.0f;
    Params params;
    // per-channel biquads: [0]=L, [1]=R
    Biquad hpf[2], lpf[2], lf[2], lmf[2], hmf[2], hf[2];
    OnePoleHP hpExtra[2];
    float compEnv = 0, gateEnv = 0, grDb = 0, gateRedDb = 0, grSmooth = 0;
    int gateHoldCounter = 0;

    std::vector<Biquad*> allBiquads() {
        return {&hpf[0], &hpf[1], &lpf[0], &lpf[1], &lf[0], &lf[1],
                &lmf[0], &lmf[1], &hmf[0], &hmf[1], &hf[0], &hf[1]};
    }
    float eqQ(float baseQ, float gainDb) const {
        // Brown 02: Q falls as |gain| rises (wider, grittier). Black 242: constant.
        if (params.eqType == 1) return baseQ / (1.0f + std::abs(gainDb) * 0.06f);
        return baseQ;
    }
    void updateCoefficients() {
        float sr = sampleRate;
        for (int c = 0; c < 2; ++c) {
            hpf[c].setHighPass(sr, params.hpfFreq, 0.7071f);
            hpExtra[c].set(sr, params.hpfFreq);
            lpf[c].setLowPass(sr, params.lpfFreq, 0.7071f);
            float lfQ = eqQ(0.9f, params.lfGainDb);
            if (params.lfMode == 0) lf[c].setLowShelf(sr, params.lfFreq, lfQ, params.lfGainDb);
            else lf[c].setPeaking(sr, params.lfFreq, lfQ, params.lfGainDb);
            lmf[c].setPeaking(sr, params.lmfFreq, eqQ(params.lmfQ, params.lmfGainDb), params.lmfGainDb);
            hmf[c].setPeaking(sr, params.hmfFreq, eqQ(params.hmfQ, params.hmfGainDb), params.hmfGainDb);
            float hfQ = eqQ(0.9f, params.hfGainDb);
            if (params.hfMode == 0) hf[c].setHighShelf(sr, params.hfFreq, hfQ, params.hfGainDb);
            else hf[c].setPeaking(sr, params.hfFreq, hfQ, params.hfGainDb);
        }
    }
    void processEq(float& l, float& r) {
        if (!params.eqOn) return;
        l = hf[0].process(hmf[0].process(lmf[0].process(lf[0].process(l))));
        r = hf[1].process(hmf[1].process(lmf[1].process(lf[1].process(r))));
    }
    void processDynamics(float& l, float& r) {
        // detector: max of L/R, peak-ish
        float det = std::max(std::abs(l), std::abs(r));
        float detDb = linToDb(det);
        // --- gate / expander
        float gateGainDb = 0;
        if (params.gateOn) {
            float atk = 1.0f - std::exp(-1.0f / (params.gateAttackMs * 0.001f * sampleRate));
            float rel = 1.0f - std::exp(-1.0f / (params.gateReleaseMs * 0.001f * sampleRate));
            float target = detDb > params.gateThresholdDb ? 0.0f : -params.gateRangeDb;
            if (params.gateMode == 1) // expander: half the range below threshold
                target = detDb > params.gateThresholdDb ? 0.0f
                    : -params.gateRangeDb * 0.5f * (params.gateThresholdDb - detDb) / 40.0f;
            if (target < gateEnv) gateEnv += (target - gateEnv) * atk;
            else {
                if (gateHoldCounter > 0) gateHoldCounter--;
                else gateEnv += (target - gateEnv) * rel;
            }
            if (detDb > params.gateThresholdDb)
                gateHoldCounter = (int)(params.gateHoldMs * 0.001f * sampleRate);
            gateGainDb = gateEnv;
            gateRedDb = gateGainDb;
        } else { gateEnv = 0; gateRedDb = 0; }
        float gGate = dbToLin(gateGainDb);
        l *= gGate; r *= gGate;
        // --- compressor: soft knee 6 dB, feed-forward VCA
        if (!params.compOn) { grDb = 0; return; }
        float atk = 1.0f - std::exp(-1.0f / (params.compAttackMs * 0.001f * sampleRate));
        float relMs = params.compAutoRelease ? 300.0f : params.compReleaseMs;
        float rel = 1.0f - std::exp(-1.0f / (relMs * 0.001f * sampleRate));
        // smooth detector (attack fast, release slow)
        float envTarget = detDb;
        if (envTarget > compEnv) compEnv += (envTarget - compEnv) * atk;
        else compEnv += (envTarget - compEnv) * rel;
        float knee = 6.0f;
        float over = compEnv - params.compThresholdDb;
        float gr = 0;
        if (over > knee / 2) gr = (1.0f - 1.0f / params.compRatio) * over;
        else if (over > -knee / 2)
            gr = (1.0f - 1.0f / params.compRatio) * (over + knee / 2) * (over + knee / 2) / (2 * knee);
        // smooth GR itself a touch to avoid zipper
        grSmooth += (gr - grSmooth) * 0.2f;
        grDb = -grSmooth;
        float gComp = dbToLin(-grSmooth + params.compMakeupDb);
        l *= gComp; r *= gComp;
    }
};

} // namespace ssl4000
