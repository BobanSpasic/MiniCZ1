# Architecture

## Design boundary

MiniCZ1 is a standalone project. The portable synthesis engine must not depend on Circle, GPIO, USB, or filesystem APIs. Circle is an adapter layer around the engine.

```
DIN / USB MIDI -> MIDI parser -> fixed 16-voice allocator -> CZ voice model
                                             |
SD voice store <-> native CZ tone model <-> editor
                                             |
                                      dual-line CZ DSP
                                             |
                                  stereo mix / limiter
                                             |
                                   Circle audio backend
```

## Native tone and voice model

The implementation is being revised around the native CZ-1 tone representation, not a generic synthesizer patch. The reference format carries 128 synthesis/control bytes and a 16-byte tone name. Keep the native bytes losslessly and decode them into typed runtime parameters.

A voice contains two independently controlled lines. Each line has DCO, DCW and DCA envelope state. These three envelope types do not share one normalized output domain:

- DCO controls pitch in semitone-oriented units.
- DCW controls phase distortion in phase units.
- DCA controls amplitude through the CZ's nonlinear/logarithmic level law.

Line mode, detune, vibrato, key follow and velocity are explicit voice-level behaviors. Their implementation and tests are tracked in [REFERENCE_ENGINE_ANALYSIS.md](REFERENCE_ENGINE_ANALYSIS.md).

## Phase Distortion

The current oscillator is still an analytical prototype and is not the target implementation. The replacement will model the uPD933 carrier phase functions and phase windows, preserving continuous phase and independently testing each waveform/window combination. Do not treat the eight current prototype selectors as evidence of CZ-1 parity.

## MIDI and SysEx

Keep the MIDI byte parser independent from patch storage. The SysEx layer must validate complete messages before publishing a tone to the patch model. Native tone encoding/decoding must be round-trip tested, including malformed, truncated and unsupported messages. Never write flash from a MIDI receive callback.

## Realtime constraints

- No allocation, locks, file I/O or logging in the audio callback.
- Keep MIDI parsing and patch loading outside the audio render path.
- Bound all queues and expose overflow/underrun counters.
- Use fixed-size voice and event storage on the bare-metal target.
- Verify worst-case render time at target sample rate before increasing polyphony.

## Circle integration

The Circle application is intentionally not represented as complete yet. The platform port will pin Circle as a submodule, provide the Pi 4 startup/audio/MIDI/storage adapters, and retain a host build for fast DSP tests.
