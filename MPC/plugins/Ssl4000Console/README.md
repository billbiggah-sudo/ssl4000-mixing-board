# Ssl4000Console — MPC build

SSL 4000-style mixing console for MPC standalone (MPC OS 3.10.1+).

## What it is on the MPC

An MPC effect insert is stereo, so this plugin is the console's
**master section with one full console channel in front of it**.
Load it on the mix bus. See the repo root `README.md` for the full
story and the 8-channel Desktop VST3.

## Build

```sh
# in the MPC Plugin SDK folder:
python tools/build.py plugins/Ssl4000Console
```

Then copy `plugins/Ssl4000Console/build/Fleet Warzone - VST - Ssl4000Console/`
into `VST2 Plugins` on a drive, restart the MPC (3.10.1+, Enhancements
→ Enable Enhancements and External Plugin Support on), and load it
from External Plugins.

## Pages (ui.json)

- **CHANNEL** — Drive, Trim, HPF, LPF, Ch Fader, Pan, Mute, Solo, Master, Bypass
- **EQ** — 4-band, Black / Brown, shelf/peak on LF + HF
- **DYNAMICS** — Comp, Gate, Make-up, Dyn>EQ
- **BUS COMP** — the SSL bus compressor: Thr, Ratio, Attack, Release, Auto, Makeup, Drive

## Knob FX (MPC Sample)

Knobs: Bus Thr / Bus Ratio / Master — SHIFT: Drive / Fader / Comp Thr.

## Programs

Default, Mix Bus Glue, Drums Punch, Vocal Gentle, Bass Weight.
