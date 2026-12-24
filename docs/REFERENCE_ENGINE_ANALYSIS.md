# CZ-1 engine reference analysis

This document records the reference implementations to study before replacing MiniCZ1's analytical oscillator prototype. It distinguishes documented behavior, independently implemented behavior, and items that still require physical validation.

## Reference projects and what they contribute

| Reference | Useful contribution | How MiniCZ1 should use it |
| --- | --- | --- |
| [Melodee](https://github.com/keremimo/melodee) | A native CZ-1 engine, editor, factory-tone handling, 64-tone library, CZ SysEx import/export, and explicit licensing/attribution. | Primary behavioral and data-format reference. Study `firmware/src/cz_native.c`, `cz_patch.h`, `eng_cz.c`, `docs/CZ1_SYSEX.md`, and the CZ tests. |
| [VintageS](https://github.com/jazzfolderPARLA/VintageS) | An earlier/sound-focused Melodee-derived firmware line with the same CZ engine file family. | Cross-check the history and determine which changes are essential to the CZ engine versus sequencer/UI integration. |
| [FM1 custom firmware directory](https://github.com/aroum/fm1-custom-fw) | A directory of FM-1 firmware projects, including Melodee and Patchwerk. | Discover other independently maintained implementations and compare their scope; not itself a CZ synthesis specification. |
| [Patchwerk](https://github.com/MattKuebrich/patchwerk) | Modular FM-1 synthesizer with a CZ module explicitly credited as a port of Melodee's CZ engine and MAME's uPD933 model. | Useful as a second port to compare for integration choices, module boundaries and behavior; it is related to Melodee rather than an independent CZ algorithm. |
| [CZP-1](https://www.crazyphase.com/czp-1/) | User-supplied CZ-related reference. | Investigate its implementation and documentation when the site is accessible; the page could not be retrieved by the current research browser, so no technical claims are made about it yet. |

## Findings from Melodee's native CZ implementation and Patchwerk's port

Patchwerk's README explicitly states that its CZ module ports Melodee's CZ engine and MAME's uPD933 model. It therefore provides a useful second integration of the same underlying model, but should not be counted as an independent confirmation of the synthesis equations. VintageS contains the same native CZ source family as Melodee; its `cz_native.c` has the same uPD933-derived structure and BSD-3-Clause provenance. This makes VintageS valuable for historical comparison, not an independent algorithmic implementation.



The inspected Melodee source makes several important architectural distinctions:

1. **Native tone data is retained.** Its CZ patch structure stores 144 bytes: 128 synthesis/control bytes plus the 16-byte LCD name. The code does not convert the tone into generic ADSR or generic synth parameters.
2. **Two lines are independent.** Each line has separate DCO, DCW and DCA envelope state and independent phase/DC state. Line selection and combination are part of the tone's native semantics.
3. **Envelope domains differ.** DCO is pitch-oriented (semitone domain), DCW uses phase-distortion units, and DCA uses a 0–127 amplitude domain. Treating all three as a common normalized envelope is incorrect.
4. **The oscillator is a phase-distortion model, not eight unrelated oscillator shapes.** The source evaluates native phase functions, phase windows and the carrier continuously. This is the key replacement for MiniCZ1's current analytical waveform approximations.
5. **The amplitude path is nonlinear.** Melodee uses a logarithmic amplitude table/law rather than a linear gain mapping.
6. **Rate and target decoding are parameter-specific.** The implementation decodes the native rate and level bytes per envelope type and applies key-follow, velocity response, detune and vibrato separately.
7. **SysEx is a first-class compatibility requirement.** The Melodee notes describe native 144-byte tones, 128-byte legacy tone handling, and separate transfer commands. We must implement and test the Casio wire format independently rather than infer it from preset UI behavior.

These findings are based on the source files and documentation listed below. They are a strong implementation reference, but they do not by themselves prove analog/audio parity with a physical CZ-1.

## Recommended MiniCZ1 engine design

Replace the prototype in deliberate stages:

- `CZ1Tone`: lossless native tone representation, including the 16-byte name; validated decode/encode functions.
- `CZ1LineParameters`: independent DCO/DCW/DCA settings and their native eight-stage envelope definitions for each line.
- `CZ1Envelope`: rate/target decoding that preserves the distinct DCO, DCW and DCA units, sustain marker and END behavior.
- `CZ1PhaseDistortionOscillator`: carrier phase mapping and waveform/window behavior based on the uPD933 model, with anti-aliasing and interpolation explicitly tested.
- `CZ1Amplitude`: nonlinear DCA conversion and velocity/level handling.
- `CZ1Voice`: two line states, line mode, detune, vibrato, key follow, velocity and note lifecycle.
- `CZ1SysEx`: parser/encoder, message validation, transfer sequencing and round-trip tests.
- `CZ1PerformanceMode`: Normal, Tone Mix and Key Split above the voice engine, not embedded in oscillator code.

Keep the host DSP independent of Circle. Preserve a documented boundary between chip-model behavior, measured hardware corrections and output-stage effects.

## Licensing and asset policy

The inspected Melodee repository identifies its overall code as GPL-3.0-only and identifies `firmware/src/cz_native.c` as an adaptation of Devin Acker's MAME uPD933 model under BSD-3-Clause. MiniCZ1 is GPL-3.0-only, so a properly attributed BSD-3-Clause port can be compatible, but any copied code must retain its original copyright and licence notices and the BSD licence text must be included.

Do not copy Melodee's factory-tone data into MiniCZ1: its own asset documentation explicitly says the 64 CZ-1 tones remain Casio's and that no licence is granted by Melodee. Do not copy assets merely because the surrounding firmware is GPL. Prefer user-supplied tone dumps or legally redistributable test fixtures.

Patchwerk and other projects must be audited file-by-file before code reuse. A firmware's headline licence does not automatically cover bundled third-party code, sound banks, fonts or SDK files.

## Source files inspected

- Melodee `firmware/src/eng_cz.c`: native CZ engine integration, factory preset selection and SysEx receive path.
- Melodee `firmware/src/cz_native.c`: phase functions, envelope rate/target law, DCA conversion, key follow, velocity, detune and vibrato.
- Melodee `firmware/src/cz_patch.h`: native patch layout and validation constraints.
- Melodee `docs/CZ1_SYSEX.md`: native tone transfer and compatibility documentation.
- Melodee `assets/cz1-factory/README.md`: provenance and rights status of factory tone data.
- Melodee `LICENSING.md`: GPL-3.0-only project licence and BSD-3-Clause uPD933 attribution.

## Upstream links

- [Melodee source: native CZ renderer](https://github.com/keremimo/melodee/blob/main/firmware/src/cz_native.c)
- [Melodee source: CZ patch format](https://github.com/keremimo/melodee/blob/main/firmware/src/cz_patch.h)
- [Melodee source: CZ engine integration](https://github.com/keremimo/melodee/blob/main/firmware/src/eng_cz.c)
- [Melodee CZ-1 SysEx notes](https://github.com/keremimo/melodee/blob/main/docs/CZ1_SYSEX.md)
- [MAME uPD933 device model](https://github.com/mamedev/mame/blob/master/src/devices/sound/upd933.cpp)
- [Casio CZ-1 SysEx specification](https://cz.brusi.com/CASIO-CZ-1-SYSTEM-EXCLUSIVE-SYSEX.pdf)
- [Casio CZ-1 owner's manual](https://manuals.fdiskc.com/tree/Casio/Casio%20CZ-1%20Owners%20Manual.pdf)
- [Hardware investigation: CZ-1 waveform/window combinations](https://www.kasploosh.com/cz/11800-spelunking/)
