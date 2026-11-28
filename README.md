# SSL 4000-Style Mixing Console

An SSL 4000 E/G-style mixing console, written from the public behaviour
of the 4000 series — as a plugin for the **Akai MPC One (MPC OS 3.10.1)**
and as a **Desktop VST3 / AU** with the full 8-channel board.

> **Original DSP "in the style of" the SSL 4000 E/G. Not an official
> SSL product.** "SSL", "Solid State Logic" and "4000" are trademarks
> of their owners. Do not sell this as an official SSL product, and
> don't use SSL logos / trade dress on it. MIT licensed — see `LICENSE`.

## What is modelled

Per channel (8 on Desktop, 1 on the MPC insert — see below):

- Mic/line preamp with transformer-style tanh drive
- 18 dB/oct high-pass filter, 12 dB/oct low-pass filter
- 4-band EQ: LF shelf/peak 30–300 Hz, LMF peak 200–2000 Hz,
  HMF peak 600–7000 Hz, HF shelf/peak 1.5–16 kHz, ±15 dB,
  **Black 242** (constant Q) / **Brown 02** (Q widens with boost/cut)
- Gate / expander, VCA compressor (soft knee, feed-forward)
- EQ ↔ Dynamics routing flip, as on the hardware
- VCA channel fader (−60…+10 dB), constant-power pan (−3 dB centre),
  mute, solo-in-place

Master section:

- Mix-bus summing with optional bus drive (summing-amp saturation)
- **SSL bus compressor** — the "glue" comp: feed-forward VCA,
  ratios 2:1 / 4:1 / 10:1, attack 0.1–30 ms,
  release 100 / 300 / 600 / 1200 ms + **Auto** (program-dependent:
  release follows the amount of gain reduction),
  threshold −20…+20 dB, make-up 0–20 dB
- Master fader

Signal flow: channels → sum → bus drive → bus comp → master fader.

## The honest MPC limit

A real 4000 is 24–48 channels summed to a mix bus. An MPC effect
insert is **stereo (2 in / 2 out, 44.1 kHz, no MIDI)**, so one insert
cannot host 8 channels. On the MPC this plugin is therefore the
console's **master section with one full console channel in front
of it** — load it on your mix bus and you get the whole channel
strip + the bus compressor + master fader. The full 8-channel board
is the Desktop VST3/AU in `Desktop/`, where a DAW can feed it
8 stereo inputs. Both builds share the same DSP core in `DSP/`.

## Layout

```
ssl4000-mixing-board/
├── README.md, LICENSE, .gitignore
├── DSP/
│   ├── Ssl4000Dsp.h          # channel strip DSP (shared with ssl4000-channel-strip)
│   └── Ssl4000ConsoleDsp.h   # 8-channel console + bus compressor
├── tests/
│   └── test_console.cpp      # standalone DSP test (g++, no JUCE/SDK)
├── MPC/
│   └── plugins/Ssl4000Console/
│       ├── plugin.json       # name Ssl4000Console, vendor Fleet Warzone, uid FwC8
│       ├── ui.json           # CHANNEL / EQ / DYNAMICS / BUS COMP pages
│       └── src/plugin.cpp    # MPC SDK wrapper (41 parameters, 5 programs)
└── Desktop/
    ├── CMakeLists.txt        # JUCE 8 VST3 / AU / Standalone
    └── Source/PluginProcessor.{h,cpp}, PluginEditor.{h,cpp}
```

## Build — MPC (3.10.1)

Needs the MPC Plugin SDK: https://github.com/inmusic-software/mpc-plugin-builder-sdk
(Python 3.9+; first build downloads the Zig cross-compiler.)

```sh
# Copy this repo's MPC/plugins/Ssl4000Console into the SDK's plugins/ folder,
# or point the SDK at it, then:
python tools/build.py plugins/Ssl4000Console
# Output: plugins/Ssl4000Console/build/Fleet Warzone - VST - Ssl4000Console/
```

> The SDK build was **not** run here — it downloads a toolchain and
> cross-compiles, and that step needs your go-ahead in plain words.
> The DSP core is tested (see below); the SDK wrapper follows the
> same verified pattern as the `Ssl4000Channel` strip.

Install on the MPC One (Gen 1, MPC OS **3.10.1 or later**):

1. Menu → Preferences → Enhancements (Beta) → **Enable Enhancements = On**,
   **External Plugin Support = On**.
2. Copy the built folder into a folder called exactly **`VST2 Plugins`**
   at the root of a USB stick, SD card, or the internal drive.
3. Restart the MPC. Load it from a track as **External Plugins** (effects
   are inserts — put it on the mix bus).
4. It also runs on the **MPC Sample** as Knob FX (firmware v1.4.0+):
   knobs = Bus Thr / Bus Ratio / Master, SHIFT = Drive / Fader / Comp Thr.

## Build — Desktop (VST3 / AU / Standalone)

Needs CMake 3.22+ and internet on first configure (JUCE 8 is fetched).

```sh
cd Desktop
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Test the DSP (no SDK, no JUCE)

```sh
cd tests
g++ -std=c++17 -O2 -I ../DSP test_console.cpp -o test_console && ./test_console
```

Checks: silence in/out, flat channel at −3 dB pan law, mute, solo
isolation, hard pan, fader −60 dB, bus-comp gain reduction, two-channel
summing, the MPC stereo path, bypass. **All pass.**

## Parameters (MPC, 41)

Param 0 is **Master** (the host nudges param 0 on every load — it is a
harmless volume). Then the channel strip (Drive, Trim, HPF, LPF, EQ,
Gate, Comp, Dyn>EQ, Bypass), channel **Ch Fader / Pan / Mute / Solo**,
then the bus: **Bus Comp, Bus Thr, Bus Ratio, Bus Attack, Bus Release,
Bus Auto, Bus Makeup, Bus Drive**. Programs: Default, Mix Bus Glue,
Drums Punch, Vocal Gentle, Bass Weight.

Do not reorder parameters or change the `uid` once anyone has saved a
project with this plugin — old projects would lose their settings.

## Manufacturer

Vendor is **Fleet Warzone** (same as the `Ssl4000Channel` strip).
That name is still to be confirmed — if you want a different
manufacturer, change it in `plugin.json`, `src/plugin.cpp`
(`PluginInfo` vendor) and the output folder name together, **before**
anyone saves a project with it.

## Push to GitHub

```sh
cd ssl4000-mixing-board
git init
git add .
git commit -m "SSL 4000-style mixing console for MPC One 3.10.1 + Desktop VST3"
gh repo create ssl4000-mixing-board --public --source=. --push
# or: create the repo on github.com, then:
git remote add origin https://github.com/<you>/ssl4000-mixing-board.git
git branch -M main
git push -u origin main
```
