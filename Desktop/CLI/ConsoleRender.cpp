// ConsoleRender.cpp — SSL 4000-style console, desktop command-line version.
// Renders up to 8 WAV files (one per console channel) through the full
// 8-channel board — channel strips, faders, pan, mix-bus drive, SSL bus
// compressor, master fader — and writes a stereo WAV mix.
//
// Built with what is already on the machine: plain g++, no JUCE, no X11.
//   g++ -O2 -std=c++17 -I../../DSP ConsoleRender.cpp -o ssl4000-console-render
//
// Usage:
//   ssl4000-console-render [--bus-thr dB] [--bus-ratio 2|4|10]
//                          [--drive 0..1] [--master dB]
//                          [--out mix.wav] ch1.wav [ch2.wav ... ch8.wav]
//   With no input files it runs a self-test: synthesises an 8-channel
//   demo beat, renders it to demo-mix.wav and prints the measurements.
//
// The full GUI VST3/AU (Desktop/ JUCE project) is the same DSP with knobs;
// this tool is the board's sound on desktop without needing any GUI libs.
// SPDX-License-Identifier: MIT
#include "Ssl4000ConsoleDsp.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace ssl4000;

// ------------------------------------------------------------------ WAV I/O
struct Wav {
    int channels = 0;
    int sampleRate = 0;
    std::vector<float> L, R; // de-interleaved, mono files fill both
};

static uint32_t rd32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t rd16(const uint8_t* p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }

static bool loadWav(const std::string& path, Wav& w) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path.c_str()); return false; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> b((size_t)size);
    if (fread(b.data(), 1, b.size(), f) != b.size()) { fclose(f); return false; }
    fclose(f);
    if (size < 44 || memcmp(b.data(), "RIFF", 4) != 0 || memcmp(b.data() + 8, "WAVE", 4) != 0) {
        fprintf(stderr, "%s: not a WAV file\n", path.c_str());
        return false;
    }
    int format = 0, channels = 0, rate = 0, bits = 0;
    size_t dataOff = 0, dataLen = 0;
    size_t p = 12;
    while (p + 8 <= b.size()) {
        uint32_t id = rd32(b.data() + p), len = rd32(b.data() + p + 4);
        if (memcmp(b.data() + p, "fmt ", 4) == 0 && len >= 16) {
            format = rd16(b.data() + p + 8);
            channels = rd16(b.data() + p + 10);
            rate = (int)rd32(b.data() + p + 12);
            bits = rd16(b.data() + p + 22);
        } else if (memcmp(b.data() + p, "data", 4) == 0) {
            dataOff = p + 8;
            dataLen = len;
            break;
        }
        p += 8 + len + (len & 1);
    }
    if (dataOff == 0 || (format != 1 && format != 3) || (channels != 1 && channels != 2) ||
        (bits != 16 && bits != 32)) {
        fprintf(stderr, "%s: unsupported WAV (need 16-bit PCM or 32-bit float, mono/stereo)\n",
                path.c_str());
        return false;
    }
    const size_t frameBytes = (size_t)channels * (bits / 8);
    const size_t n = dataLen / frameBytes;
    w.channels = channels;
    w.sampleRate = rate;
    w.L.resize(n);
    w.R.resize(n);
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* s = b.data() + dataOff + i * frameBytes;
        float l, r;
        if (format == 1) { // PCM16
            l = (float)(int16_t)rd16(s) / 32768.0f;
            r = channels == 2 ? (float)(int16_t)rd16(s + 2) / 32768.0f : l;
        } else { // FLOAT32
            float fl, fr;
            memcpy(&fl, s, 4);
            memcpy(&fr, s + (channels == 2 ? 4 : 0), 4);
            l = fl;
            r = channels == 2 ? fr : fl;
        }
        w.L[i] = l;
        w.R[i] = r;
    }
    return true;
}

static bool saveWav(const std::string& path, const std::vector<float>& L,
                    const std::vector<float>& R, int rate) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path.c_str()); return false; }
    const uint32_t n = (uint32_t)L.size();
    const uint32_t dataBytes = n * 4;
    auto w32 = [&](uint32_t v) { uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; fwrite(b, 1, 4, f); };
    auto w16 = [&](uint16_t v) { uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)}; fwrite(b, 1, 2, f); };
    fwrite("RIFF", 1, 4, f); w32(36 + dataBytes); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); w32(16); w16(1); w16(2); w32((uint32_t)rate);
    w32((uint32_t)rate * 4); w16(4); w16(16);
    fwrite("data", 1, 4, f); w32(dataBytes);
    for (uint32_t i = 0; i < n; ++i) {
        auto q = [](float v) {
            v = v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
            return (int16_t)(v * 32767.0f);
        };
        w16((uint16_t)q(L[i]));
        w16((uint16_t)q(R[i]));
    }
    fclose(f);
    return true;
}

// ------------------------------------------------------------------ synth demo
static uint32_t rngState = 0x12345678;
static float noise() {
    rngState = rngState * 1664525u + 1013904223u;
    return (float)((rngState >> 9) & 0xFFFFFF) / 8388608.0f - 1.0f;
}

// 2-second, 8-channel demo beat at 44.1 kHz. Returns per-channel wavs.
static std::vector<Wav> synthDemo(int rate) {
    const int n = rate * 2;
    std::vector<Wav> chs(8);
    for (auto& c : chs) {
        c.channels = 1;
        c.sampleRate = rate;
        c.L.assign(n, 0.0f);
        c.R.assign(n, 0.0f);
    }
    auto env = [](float t, float decay) { return std::exp(-t * decay); };
    for (int i = 0; i < n; ++i) {
        const float t = (float)i / rate;
        const float beat = std::fmod(t * 2.0f, 1.0f); // 120 BPM, 2 beats/s
        // ch0 kick: 55 Hz sine, fast decay, on the beat
        chs[0].L[i] = 0.9f * std::sin(2.0f * 3.14159265f * 55.0f * beat) * env(beat, 18.0f);
        // ch1 snare: noise + 180 Hz, off-beat
        const float off = std::fmod(t * 2.0f + 0.5f, 1.0f);
        chs[1].L[i] = (0.5f * noise() + 0.4f * std::sin(2.0f * 3.14159265f * 180.0f * off)) * env(off, 25.0f);
        // ch2 hats: bright noise, 8ths
        const float h = std::fmod(t * 4.0f, 1.0f);
        chs[2].L[i] = 0.25f * noise() * env(h, 60.0f);
        // ch3 bass: 110 Hz + 220 Hz, whole bar
        chs[3].L[i] = 0.5f * std::sin(2.0f * 3.14159265f * 110.0f * t) +
                      0.2f * std::sin(2.0f * 3.14159265f * 220.0f * t);
        // ch4 pad: 220/277/330 Hz chord, slow swell
        chs[4].L[i] = 0.12f * (std::sin(2.0f * 3.14159265f * 220.0f * t) +
                               std::sin(2.0f * 3.14159265f * 277.18f * t) +
                               std::sin(2.0f * 3.14159265f * 329.63f * t));
        // ch5 lead: 440 Hz arp, quarter notes
        const float a = std::fmod(t * 4.0f, 1.0f);
        const float f = (std::fmod(t * 4.0f, 4.0f) < 1.0f) ? 440.0f : (std::fmod(t * 4.0f, 4.0f) < 2.0f) ? 554.37f : 659.25f;
        chs[5].L[i] = 0.2f * std::sin(2.0f * 3.14159265f * f * a) * env(a, 8.0f);
        // ch6 clap: band of noise on 2 & 4
        chs[6].L[i] = 0.3f * noise() * env(off, 40.0f);
        // ch7 shaker: soft noise 16ths
        const float s = std::fmod(t * 8.0f, 1.0f);
        chs[7].L[i] = 0.12f * noise() * env(s, 50.0f);
        for (int c = 0; c < 8; ++c) chs[c].R[i] = chs[c].L[i];
    }
    return chs;
}

// ------------------------------------------------------------------ main
int main(int argc, char** argv) {
    float busThr = -10.0f, busRatio = 2.0f, drive = 0.15f, masterDb = 0.0f;
    std::string outPath = "mix.wav";
    std::vector<std::string> inputs;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        // Accept both --flag value and --flag=value.
        auto flagVal = [&](const char* name, std::string& out) -> bool {
            const std::string n = name;
            if (a == n) {
                if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", name); exit(2); }
                out = argv[++i];
                return true;
            }
            if (a.rfind(n + "=", 0) == 0) { out = a.substr(n.size() + 1); return true; }
            return false;
        };
        std::string v;
        if (flagVal("--bus-thr", v)) busThr = std::stof(v);
        else if (flagVal("--bus-ratio", v)) busRatio = std::stof(v);
        else if (flagVal("--drive", v)) drive = std::stof(v);
        else if (flagVal("--master", v)) masterDb = std::stof(v);
        else if (flagVal("--out", v)) outPath = v;
        else if (a == "--help" || a == "-h") {
            printf("ssl4000-console-render: 8-channel SSL 4000-style console, desktop CLI\n"
                   "usage: ssl4000-console-render [--bus-thr dB] [--bus-ratio 2|4|10]\n"
                   "                              [--drive 0..1] [--master dB]\n"
                   "                              [--out mix.wav] ch1.wav [ch2.wav ... ch8.wav]\n"
                   "no inputs: self-test, synthesises a demo beat and writes demo-mix.wav\n");
            return 0;
        } else inputs.push_back(a);
    }

    std::vector<Wav> chs;
    int rate = 44100;
    if (inputs.empty()) {
        printf("self-test: synthesising 8-channel demo beat...\n");
        chs = synthDemo(rate);
        outPath = "demo-mix.wav";
    } else {
        for (auto& p : inputs) {
            Wav w;
            if (!loadWav(p, w)) return 1;
            if (chs.empty()) rate = w.sampleRate;
            if (w.sampleRate != rate) {
                fprintf(stderr, "all inputs must share one sample rate (%s is %d Hz)\n",
                        p.c_str(), w.sampleRate);
                return 1;
            }
            chs.push_back(std::move(w));
            printf("ch%zu: %s  %d Hz  %.2fs\n", chs.size(), p.c_str(), rate,
                   (float)chs.back().L.size() / rate);
        }
    }
    while (chs.size() < 8) { // silent channels
        Wav s;
        s.channels = 1;
        s.sampleRate = rate;
        chs.push_back(std::move(s));
    }
    size_t n = 0;
    for (auto& c : chs) n = std::max(n, c.L.size());
    for (auto& c : chs) { c.L.resize(n, 0.0f); c.R.resize(n, 0.0f); }

    Console board(8);
    board.prepare(rate);
    BusCompParams bp;
    bp.thresholdDb = busThr;
    bp.ratio = busRatio;
    bp.attackMs = 3.0f;
    bp.releaseMs = 300.0f;
    bp.autoRelease = true;
    board.setBusComp(bp);
    board.setBusDrive(drive);
    board.setMasterDb(masterDb);

    std::vector<float> outL(n, 0.0f), outR(n, 0.0f);
    const int block = 512;
    float maxGr = 0.0f;
    double inSumSq = 0.0;
    for (size_t off = 0; off < n; off += block) {
        const int m = (int)std::min<size_t>(block, n - off);
        float* inL[8];
        float* inR[8];
        for (int c = 0; c < 8; ++c) {
            inL[c] = chs[c].L.data() + off;
            inR[c] = chs[c].R.data() + off;
            for (int i = 0; i < m; ++i) inSumSq += (double)inL[c][i] * inL[c][i];
        }
        board.processBlock(inL, inR, outL.data() + off, outR.data() + off, m);
        maxGr = std::max(maxGr, -board.getBusGainReductionDb());
    }
    double outSumSq = 0.0;
    float peak = 0.0f;
    bool finite = true;
    for (size_t i = 0; i < n; ++i) {
        if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) finite = false;
        outSumSq += (double)outL[i] * outL[i] + (double)outR[i] * outR[i];
        peak = std::max(peak, std::max(std::abs(outL[i]), std::abs(outR[i])));
    }
    const double inRms = std::sqrt(inSumSq / (double)(n * 8));
    const double outRms = std::sqrt(outSumSq / (double)(n * 2));
    printf("rendered %.2fs @ %d Hz  (bus thr %.1f dB, ratio %.0f:1, drive %.2f, master %.1f dB)\n",
           (float)n / rate, rate, busThr, busRatio, drive, masterDb);
    printf("input RMS %.4f  output RMS %.4f  peak %.2f dBFS  max bus GR %.1f dB  finite: %s\n",
           inRms, outRms, 20.0 * std::log10(peak + 1e-12), maxGr, finite ? "yes" : "NO");
    if (!finite) return 1;
    if (!saveWav(outPath, outL, outR, rate)) return 1;
    printf("wrote %s\n", outPath.c_str());
    return 0;
}
