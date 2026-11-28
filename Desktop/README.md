# Ssl4000Console — Desktop build

The full 8-channel SSL 4000-style board as a JUCE 8 VST3 / AU /
Standalone plugin. 8 stereo input buses, each a complete channel
strip + fader / pan / mute / solo, summed into the SSL bus
compressor and master fader. Same DSP core as the MPC build
(`../DSP/Ssl4000ConsoleDsp.h`).

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE 8 is fetched at configure time (needs internet the first time).

## Editor

8 channel columns (LF / LMF / HMF / HF gain, channel comp threshold,
fader, pan, mute, solo) + master section (bus comp, bus drive,
master fader, GR meter). Full per-channel strip parameters
(frequencies, gate, EQ type, routing) are exposed to the host as
automatable parameters.
