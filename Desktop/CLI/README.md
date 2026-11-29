# ConsoleRender — desktop CLI version of the SSL 4000-style console

The board's sound on desktop with no GUI libraries needed: plain g++,
no JUCE, no X11. It renders up to 8 WAV files (one per console channel)
through the full 8-channel board — channel strips, faders, pan, mix-bus
drive, SSL bus compressor, master fader — and writes a stereo WAV mix.

## Build (Linux x86_64; same command on any machine with g++)

```
g++ -O2 -std=c++17 -I../../DSP ConsoleRender.cpp -o ssl4000-console-render
```

Or with CMake: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`.

## Use

```
# self-test: synthesises an 8-channel demo beat, renders it, prints measurements
./ssl4000-console-render

# your own mix: one WAV per channel (mono or stereo, 16-bit PCM or 32-bit float,
# all the same sample rate; shorter files are padded with silence)
./ssl4000-console-render --bus-thr -10 --bus-ratio 2 --drive 0.15 --master 0 \
    --out mix.wav kick.wav snare.wav hats.wav bass.wav pad.wav lead.wav clap.wav shaker.wav
```

Flags: `--bus-thr` dB (default −10), `--bus-ratio` 2/4/10 (default 2),
`--drive` 0–1 (default 0.15), `--master` dB (default 0), `--out` file
(default `mix.wav`, or `demo-mix.wav` for the self-test).

## What this is — and isn't

This is the same DSP core as the MPC plugin and the JUCE desktop plugin
(`DSP/Ssl4000ConsoleDsp.h`), so what you hear here is what the board
sounds like. It has no knobs and no DAW hosting: the full GUI VST3/AU
lives in `Desktop/` (JUCE project) and needs the normal desktop GUI
libraries to build — on Linux that means the X11 dev packages
(`libxrandr-dev`, `libxinerama-dev`, `libxcursor-dev`, …); on macOS it
builds with Xcode. "In the style of" the SSL 4000 E/G — not an official
SSL product.
