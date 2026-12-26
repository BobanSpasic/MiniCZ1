# Architecture and implementation guide

## Project boundary

MiniCZ1 is an independent Casio CZ-1 emulator for Raspberry Pi 4 using Circle.
The portable synthesis and data-model code must remain buildable on a desktop
host. Circle is an adapter, not a dependency of the DSP or file-format logic.

The project has three deliberately separate kinds of state:

1. **Tone state** — native 144-byte CZ-1 tone data, including its raw synthesis
   bytes and 16-byte name. Preserve unknown and undocumented bit patterns.
2. **Performance state** — native 20-byte operation-memory records (NORMAL,
   TONE MIX and KEY SPLIT), held in MiniCZ1's CRC-protected 64-slot container.
3. **Platform state** — hardware and transport configuration in
   `minidexed.ini` plus optional `minicz1.ini`.

Do not add synthesis, tone, performance or patch values to INI files. Those
values are loaded from native tone/operation-memory files or changed through
the instrument UI and future SysEx workflows.

## Data flow

```
DIN / USB MIDI
      |
      v
MIDI byte parser ---- SysEx validation ----> native tone / operation memory
      |                                           |
      v                                           v
note/controller events                       SD-card stores
      |                                           |
      +----------------> voice allocator <--------+
                              |
                       two-line CZ voice
                    DCO / DCW / DCA x 2
                              |
                    phase distortion + windows
                              |
                  modulation / line combination
                              |
                      stereo audio output
                              |
                    Circle PWM / I2S adapter
```

The HD44780/encoder editor is another client of the same tone and performance
models. It should not maintain a second, divergent copy of patch state.

## Important source areas

| Area | Location | Responsibility |
|---|---|---|
| Public data/DSP interfaces | `include/minicz/` | Portable types, codecs and engine contracts |
| DSP implementation | `src/engine/` | Oscillators, envelopes, voices, modulation and PCM conversion |
| Circle platform | `platform/circle/` | Pi startup, audio, MIDI, SD storage, display and GPIO |
| Host tools | `tools/` | Offline tone/operation bank inspection and rendering |
| Regression tests | `tests/` | Host-side deterministic tests |
| Build/CI | `CMakeLists.txt`, `.github/workflows/` | Host tests and Circle cross-build |
| Engineering notes | `docs/` | Protocol research, decisions, bring-up and validation |

## Native tone and voice model

A native tone has 128 synthesis/control bytes followed by a 16-byte name.
Keep the original bytes as the authoritative representation. Decoded runtime
fields are views of that representation; editing one field must not normalize
unrelated bytes.

Each voice has two independently configured lines. Each line has three
independent envelope domains:

- **DCO** — pitch trajectory.
- **DCW** — phase-distortion amount / timbre trajectory.
- **DCA** — amplitude trajectory, including the CZ's nonlinear level law.

Do not collapse these into one generic ADSR abstraction. Sustain and end
markers, rate/level encodings, velocity response and key follow are native
format details and must remain lossless.

## Phase-distortion renderer

The oscillator is host-testable and separated from Circle. It uses a phase
accumulator, carrier phase-transfer functions and an independent window stage.
The current renderer is still experimental: implementing the documented
transfer functions does not prove exact uPD933 timing, modulation, DAC or
analog-output behavior.

Keep raw waveform, window and modulation codes, including aliases and reserved
bits. A UI label is not permission to rewrite an unknown native code.

## MIDI and SysEx

Keep MIDI byte parsing independent from patch storage and audio rendering.
Validate a complete SysEx frame before publishing its payload to the model.
Do not perform SD-card writes, dynamic allocation or verbose logging inside
MIDI callbacks or the audio callback.

Direct 0x30 tone dumps and slot-addressed 0x20/0x21 tone frames are not the
same thing as the CZ-1 REQUEST 3 handshake. Do not infer missing request,
acknowledgement or checksum bytes: implement the state machine only from a
verified specification or captured hardware exchange.

## Realtime rules

- No heap allocation, blocking locks, file I/O or logging in the audio callback.
- Use bounded queues and fixed-capacity voice/event storage on the target.
- Keep expensive setup (tables, device probing and file parsing) out of the
  sample loop.
- Count clipping, non-finite samples, queue underruns and deadline overruns;
  report them from a non-realtime context.
- Measure worst-case render time on the Pi 4 before changing polyphony or
  increasing DSP complexity.

## Circle and configuration

Circle owns hardware startup and device drivers. The portable engine must not
include Circle headers. Preserve the MiniDexed-derived INI loading model:
read `minidexed.ini` as the base, then `minicz1.ini` as an optional override.

INI keys are for audio hardware, sample rate, chunk size, MIDI transport,
storage, display and controls. Tone and performance parameters are native
instrument state and must never become INI settings.

## Safe change workflow

1. Read the relevant interface, implementation, tests and design note before
   changing a behavior.
2. Preserve native raw bytes and add a regression vector for every new codec
   or mapping.
3. Add host tests first; keep tests independent of Circle and physical devices.
4. Build and run CTest with warnings enabled where possible.
5. For Circle changes, run the Pi 4 cross-build separately from host tests.
6. Record any unverified assumption in the relevant design/validation document.
7. Do not call a feature hardware-compatible until tested against a real CZ-1
   and the target Pi audio/MIDI/display hardware.

See [CONTRIBUTING.md](CONTRIBUTING.md), [REFERENCE_SOURCES.md](REFERENCE_SOURCES.md),
[VALIDATION.md](VALIDATION.md) and [ROADMAP.md](ROADMAP.md).

## External voice-bank directory

Place concatenated Casio CZ-1 direct tone-dump SysEx banks (`.syx`) in the SD-card `voices/` directory. The Circle startup scan indexes up to 32 files with names up to 63 characters, sorts them alphabetically, and exposes them through the editor's `LOAD VOICE BANK` page. Selecting a file imports its 1–64 tones in file order into programs 1..N. The persistent `minicz1.bank` container remains the internal working bank; `voices/` is the source library and is not an INI setting.
