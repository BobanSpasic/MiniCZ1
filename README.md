# MiniCZ1

Bare-metal Casio CZ-1 Phase Distortion synthesizer for Raspberry Pi 4, using Circle.

**Status: early development.** This repository is a clean, independent project. It does not modify or depend on MiniDexed or MiniRefaceDX.

## Goals

- Recreate the CZ-1's Phase Distortion synthesis architecture.
- Two independently shaped oscillator lines per voice, with native DCO/DCW/DCA envelope behavior.
- CZ-1 performance modes: Normal, Tone Mix and Key Split.
- 16-voice target polyphony, MIDI DIN/USB, and CZ-compatible SysEx.
- Raspberry Pi 4 bare-metal runtime using Circle, PWM stereo audio, SD-card storage.
- Hardware editor with HD44780 I2C as the first display target; SSD1306 and ST7789 planned.

## Current implementation

The first increment established a portable C++17 DSP scaffold:
- analytical phase-distortion oscillator prototypes;
- generic eight-stage envelope generator;
- dual-line voice structure and fixed-capacity 16-voice allocator;
- host-side unit tests and CMake build.

The initial host CI run #20 passed. This is still **not a complete or accurate CZ-1 emulation**. Research into the native CZ engine in Melodee/VintageS has identified a more accurate direction: preserve native tone bytes, model distinct DCO/DCW/DCA domains, reproduce uPD933 phase functions and nonlinear DCA behavior, then implement CZ SysEx. See [the reference-engine analysis](docs/REFERENCE_ENGINE_ANALYSIS.md).

## Build and test (host)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Raspberry Pi 4 firmware build\n\nThe Circle stdlib dependency is pinned in `circle-stdlib`. With the Arm GNU bare-metal AArch64 toolchain installed, initialize the nested dependencies and build the Pi 4 image:\n\n```sh\nbash scripts/init-circle-submodules.sh\nbash scripts/build-circle-pi4.sh\n```\n\nThe current Circle target is an early PWM audio-runtime milestone. It does not yet include MIDI input, tone storage, display/editor or the complete CZ-1 engine. The Pi 4 workflow is configured to cross-build and upload artifacts; physical boot/audio testing remains outstanding.\n\n## Project layout

- `include/minicz/` — portable public DSP interfaces
- `src/engine/` — Phase Distortion synthesis implementation
- `platform/circle/` — Circle/Raspberry Pi 4 bare-metal PWM audio runtime
- `tests/` — host-side deterministic tests
- `docs/` — architecture, reference analysis, compatibility and hardware validation notes

## Licensing

The project is initially licensed under GPL-3.0-only. Any third-party code or assets added later must have its exact upstream license and attribution reviewed before inclusion. No proprietary Casio firmware, ROM, samples or factory data are included. The Melodee reference analysis documents the separate BSD-3-Clause provenance of its uPD933-derived CZ renderer and the non-redistributable status of its bundled Casio factory tones.

## Hardware safety

Raspberry Pi GPIO is 3.3 V only. Do not connect 5 V display pull-ups or external signals directly to GPIO. Use suitable level shifting and verify the audio output stage before connecting amplifiers.

## Roadmap

See [docs/ROADMAP.md](docs/ROADMAP.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/REFERENCE_ENGINE_ANALYSIS.md](docs/REFERENCE_ENGINE_ANALYSIS.md), and [docs/VALIDATION.md](docs/VALIDATION.md).
