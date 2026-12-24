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

Current implementation is still an early but expanding prototype:
- lossless 144-byte CZ-1 tone container, low-nibble-first Casio codec and hidden waveform/window/modulation control-word decoder;
- complete-frame CZ-1 tone-dump parser for direct 0x30 and 0x20/0x21 transfer-response formats, including legacy 128-byte and native 144-byte payloads;
- standalone uPD933 phase-transfer/window oscillator and native DCO/DCW/DCA envelope decoder/state machine;
- fixed-capacity 16-voice prototype synth and a bounded MIDI byte-stream parser;
- Circle Raspberry Pi 4 bare-metal target with PWM stereo audio queue, DIN UART MIDI note input and in-memory CZ SysEx reception;
- host CMake tests plus Circle Pi 4 cross-build CI.

The host regression suite has passed for the current engine increments. A Circle Pi 4 image has also been cross-built successfully; the newest MIDI/envelope integration is being rechecked in the Pi 4 workflow. This is **not yet a complete CZ-1 emulation or finished instrument**: native envelopes and oscillator stages are not fully integrated into the voice renderer, tone dumps are not yet applied or saved, USB MIDI, SysEx transmission/handshakes, display/editor, chorus, performance modes and physical hardware validation remain outstanding. See [the reference-engine analysis](docs/REFERENCE_ENGINE_ANALYSIS.md) and [the roadmap](docs/ROADMAP.md).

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
