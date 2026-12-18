# Hapax Companion

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

Firmware for the **M-VAVE FM-1** that turns it into a six-voice sound module for a Squarp Hapax sequencer. It has no
sequencer of its own: the Hapax sequences, the FM-1 makes the sound.

- Six voices on MIDI channels 1-6 (USB-MIDI, TRS MIDI IN, BLE).
- Any voice can run any sound engine: analogue, FM, drums, and the other Felucca engines (PHASE, LOFI, SAMPLE, VOICE, TRIO,
  WHEEL, GRAIN, PHYS, NOISE, ADPCM). Twelve notes can sound at once, shared between the six channels.
- Three effects (delay, reverb, chorus) with a send per voice and shared settings on an effects screen.
- Hapax instrument definition files in `hapax/` that name every sound and parameter.
- The six voices and the effects are saved and restored at power-on.

See [HAPAX.md](HAPAX.md) for the controls, the MIDI implementation and the definition files, and [BUILDING.md](BUILDING.md)
to build (`./build-hapax.sh`).

## Status

Tested on an FM-1 with a Hapax: the screens, the definition files, and channel setup. Not yet verified on hardware: CPU
load with six busy voices, the delay's tempo sync to the Hapax clock, and each engine through the new bank selection.
The settings menu, the web editor and the project and user-preset storage of Felucca are removed. The update path (hold
OCT- and OCT+ for five seconds, or the SysEx and OTA handshake) is kept.

## Origin and licence

A fork of [Felucca](https://github.com/hugelton/Felucca) 1.8.5 by Leo Kuroshita (Hügelton Instruments); see
[UPSTREAM.md](UPSTREAM.md). Felucca is not maintained and this project is independent of it. The firmware is free software
under [GPL-3.0-only](LICENSE), and the engines and hardware layer keep their own licences ([CREDITS.md](CREDITS.md),
[LICENSING.md](LICENSING.md)). The Hügelton Sample Pack is CC0 1.0.

M-VAVE, FM-1 and Squarp Hapax are trademarks of their respective owners. This project is not affiliated with or endorsed by
them.
