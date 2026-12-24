# MiniCZ1

Bare-metal Casio CZ-1-inspired Phase Distortion synthesizer for Raspberry Pi 4, using Circle.

**Status: early development.** This repository is a clean, independent project. It does not modify or depend on MiniDexed or MiniRefaceDX.

## Goals

- Recreate the CZ family's Phase Distortion (PD) synthesis architecture.
- Two independently shaped oscillator lines per voice, with DCO/DCW/DCA envelopes.
- CZ-1 performance modes: Normal, Tone Mix and Key Split.
- 16-voice target polyphony, MIDI DIN/USB, and CZ-compatible SysEx.
- Raspberry Pi 4 bare-metal runtime using Circle, PWM stereo audio, SD-card storage.
- Hardware editor with HD44780 I2C as the first display target; SSD1306 and ST7789 planned.

## Current implementation

The first development increment establishes a portable C++17 DSP core:
- phase-distortion oscillator with selectable normalized phase maps;
- eight-stage envelope generator with sustain and release;
- dual-line voice structure, six envelope generators per voice, and deterministic sample rendering;
- fixed-capacity 16-voice allocation with oldest-voice stealing and panic handling;
- host-side unit tests and a CMake build.

This is **not yet a complete CZ-1 emulation**. Waveform maps, envelope timing/curves, modulation behavior, SysEx byte layouts, voice modes, effects and hardware I/O must be validated against reliable CZ-1 documentation and real hardware.

## Build and test (host)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Project layout

- `include/minicz/` — portable public DSP interfaces
- `src/engine/` — Phase Distortion synthesis implementation
- `src/platform/circle/` — future Circle/Raspberry Pi 4 application
- `tests/` — host-side deterministic tests
- `docs/` — architecture, compatibility and hardware validation notes

## Licensing

The project is initially licensed under GPL-3.0-only. Any third-party code or assets added later must have its exact upstream license and attribution reviewed before inclusion. No proprietary Casio firmware, ROM, samples or factory data are included.

## Hardware safety

Raspberry Pi GPIO is 3.3 V only. Do not connect 5 V display pull-ups or external signals directly to GPIO. Use suitable level shifting and verify the audio output stage before connecting amplifiers.

## Roadmap

See [docs/ROADMAP.md](docs/ROADMAP.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), and [docs/VALIDATION.md](docs/VALIDATION.md).
