// test_console.cpp — standalone check for Ssl4000ConsoleDsp.h
// No JUCE / SDK needed. Compile and run:
//   g++ -std=c++17 -O2 -I ../DSP test_console.cpp -o test_console && ./test_console
#include "../DSP/Ssl4000ConsoleDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>

static int failures = 0;
static void check(const char* name, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) ++failures;
}
static double rms(const std::vector<float>& v) {
    double s = 0; for (float x : v) s += (double)x * x;
    return std::sqrt(s / v.size());
}
static bool finite(const std::vector<float>& v) {
    for (float x : v) if (!std::isfinite(x)) return false;
    return true;
}
static std::vector<float> sine(int n, float freq, float amp, double sr = 48000.0) {
    std::vector<float> v(n);
    for (int i = 0; i < n; ++i) v[i] = amp * std::sin(2 * float(M_PI) * freq * (i / (float)sr));
    return v;
}

int main() {
    const int N = 48000;
    ssl4000::Console board(8);
    board.prepare(48000.0);
    // Flat strip on every channel: comp/gate off, EQ flat, filters off.
    // (The strip's defaults have the channel comp ON at -10 dB, which
    // would eat ~3 dB off a -6 dB sine — correct behaviour, wrong test.)
    {
        ssl4000::Params flat;
        flat.compOn = false; flat.gateOn = false; flat.drive = 0.0f;
        flat.hpfOn = false; flat.lpfOn = false; flat.eqOn = true;
        for (int c = 0; c < 8; ++c) board.setChannelStrip(c, flat);
    }

    // Bus comp OFF for the channel-path tests (1-6); test 7 turns it on.
    // (Its defaults are ON at -10 dB / 2:1, which would eat ~2 dB off
    // a -6 dB sine and muddy the pan/fader readings.)
    {
        ssl4000::BusCompParams bp; bp.on = false; board.setBusComp(bp);
    }
    {
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        check("silence in = silence out", rms(oL) < 1e-6 && rms(oR) < 1e-6);
    }
    board.reset();
    // 2. One flat channel at 0 dB fader, centre pan: -3 dB per side
    {
        auto s = sine(N, 440, 0.5f);
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        inL[0] = s.data(); inR[0] = s.data();
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        double r = rms(oL);
        std::printf("  flat ch0 RMS L: %.4f (expect ~0.25, -3 dB pan law)\n", r);
        check("flat channel, centre pan = -3 dB per side", r > 0.22 && r < 0.28 && std::abs(rms(oL) - rms(oR)) < 0.01);
        check("no NaN/Inf", finite(oL) && finite(oR));
    }
    board.reset();
    // 3. Mute silences the channel
    {
        board.setChannelMute(0, true);
        auto s = sine(N, 440, 0.5f);
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        inL[0] = s.data(); inR[0] = s.data();
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        check("mute silences channel", rms(oL) < 1e-6);
        board.setChannelMute(0, false);
    }
    board.reset();
    // 4. Solo isolates: ch1 soloed, ch0 loud, only ch1 heard
    {
        auto s0 = sine(N, 440, 0.5f), s1 = sine(N, 880, 0.5f);
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        inL[0] = s0.data(); inR[0] = s0.data();
        inL[1] = s1.data(); inR[1] = s1.data();
        board.setChannelSolo(1, true);
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        // 880 Hz at -3 dB pan: RMS ~0.25; 440 Hz must be absent.
        // Cheap check: output RMS is in the 880-only range, and the
        // 440 Hz component is gone (correlate against 440 sine).
        double corr440 = 0; for (int i = 0; i < N; ++i) corr440 += oL[i] * s0[i];
        std::printf("  solo RMS: %.4f, 440 Hz correlation: %.2f (expect ~0)\n", rms(oL), corr440 / N);
        check("solo isolates one channel", rms(oL) > 0.20 && rms(oL) < 0.30 && std::abs(corr440 / N) < 0.01);
        board.setChannelSolo(1, false);
    }
    board.reset();
    // 5. Pan hard left: right side silent
    {
        board.setChannelPan(0, -1.0f);
        auto s = sine(N, 440, 0.5f);
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        inL[0] = s.data(); inR[0] = s.data();
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        std::printf("  pan L: %.4f R: %.4f (bus GR %.2f dB)\n", rms(oL), rms(oR), board.getBusGainReductionDb());
        check("pan hard left = right silent", rms(oR) < 1e-6 && rms(oL) > 0.25);
        board.setChannelPan(0, 0.0f);
    }
    board.reset();
    // 6. Fader -60 dB = silence
    {
        board.setChannelFader(0, -60.0f);
        auto s = sine(N, 440, 0.5f);
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        inL[0] = s.data(); inR[0] = s.data();
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        std::printf("  fader-60 L: %.6f (pan now %.1f, mute %d, solo %d)\n", rms(oL),
                    board.getChannel(0).pan, (int)board.getChannel(0).mute, (int)board.getChannel(0).solo);
        check("fader -60 dB = silence", rms(oL) < 1e-6);
        board.setChannelFader(0, 0.0f);
    }
    board.reset();
    // 7. Bus compressor: loud signal gets gain reduction, quiet does not
    {
        ssl4000::BusCompParams bp;
        bp.on = true; bp.thresholdDb = -20.0f; bp.ratio = 4.0f; bp.attackMs = 3.0f;
        bp.autoRelease = false; bp.releaseMs = 300.0f; bp.makeupDb = 0.0f;
        board.setBusComp(bp);
        auto loud = sine(N, 440, 0.9f);
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        inL[0] = loud.data(); inR[0] = loud.data();
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        float gr = board.getBusGainReductionDb();
        std::printf("  bus GR on loud signal: %.2f dB\n", gr);
        check("bus comp reduces loud signal", gr < -1.0f && finite(oL));
        check("bus comp output quieter than input", rms(oL) < rms(loud) * 0.71f);
    }
    board.reset();
    // 8. Two channels sum (8-channel board actually sums)
    {
        ssl4000::BusCompParams bp; bp.on = false; board.setBusComp(bp);
        auto s0 = sine(N, 440, 0.5f), s1 = sine(N, 440, 0.5f);
        std::vector<float> z(N, 0.0f), oL(N), oR(N);
        float* inL[8]; float* inR[8];
        for (int c = 0; c < 8; ++c) { inL[c] = z.data(); inR[c] = z.data(); }
        inL[0] = s0.data(); inR[0] = s0.data();
        inL[1] = s1.data(); inR[1] = s1.data();
        board.processBlock(inL, inR, oL.data(), oR.data(), N);
        std::printf("  two identical channels summed RMS: %.4f (expect ~0.50)\n", rms(oL));
        check("two channels sum", rms(oL) > 0.47 && rms(oL) < 0.53);
    }
    // 9. Stereo helper (MPC path): flat channel, bus off, unity-ish
    {
        ssl4000::Console one(1);
        one.prepare(48000.0);
        ssl4000::BusCompParams bp; bp.on = false; one.setBusComp(bp);
        ssl4000::Params flat;
        flat.compOn = false; flat.gateOn = false; flat.drive = 0.0f;
        flat.hpfOn = false; flat.lpfOn = false; flat.eqOn = true;
        one.setChannelStrip(0, flat);
        auto s = sine(N, 440, 0.5f);
        std::vector<float> L = s, R = s;
        one.processStereo(L.data(), R.data(), N);
        std::printf("  MPC stereo path RMS: %.4f (expect ~0.25)\n", rms(L));
        check("MPC stereo path runs clean", rms(L) > 0.22 && rms(L) < 0.28 && finite(L));
    }
    // 10. Bypass passes channel 0 through unchanged
    {
        ssl4000::Console one(1);
        one.prepare(48000.0);
        one.setBypass(true);
        std::vector<float> L(N, 0.5f), R(N, 0.5f);
        one.processStereo(L.data(), R.data(), N);
        check("bypass passes through", L[0] == 0.5f && R[0] == 0.5f);
    }

    std::printf(failures == 0 ? "ALL PASS — console DSP runs clean\n" : "FAILURES: %d\n", failures);
    return failures == 0 ? 0 : 1;
}
