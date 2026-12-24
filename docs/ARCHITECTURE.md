# Architecture

## Design boundary

MiniCZ1 is a standalone project. The portable synthesis engine must not depend on Circle, GPIO, USB, or filesystem APIs. Circle is an adapter layer around the engine.

```
DIN / USB MIDI -> MIDI parser -> fixed 16-voice allocator -> CZ voice model
                                             |
SD voice store <-> patch model <-> editor     |
                                             v
                                      PD DSP engine
                                             |
                                  stereo mix / limiter
                                             |
                                   Circle audio backend
```

## Voice model

A CZ-style voice has two independently parameterized lines. Each line contains a DCO, DCW and DCA control path, each with an eight-stage envelope. This first increment models those six envelopes and two oscillator lines, but its envelope-to-pitch and exact DCW transfer functions are placeholders pending verified CZ-1 parameter semantics.

## Phase Distortion

The current oscillator uses a sine carrier with a monotonic phase remapping function. This is a useful experimental DSP scaffold, not a claim of exact Casio waveform reproduction. The eight named waveforms currently map to analytical approximations. Exact phase maps, key follow, modulation ranges, interpolation and anti-aliasing require reference measurements and documentation.

## Realtime constraints

- No allocation, locks, file I/O or logging in the audio callback.
- Keep MIDI parsing and patch loading outside the audio render path.
- Bound all queues and expose overflow/underrun counters.
- Use fixed-size voice and event storage on the bare-metal target.
- Verify worst-case render time at target sample rate before increasing polyphony.

## Circle integration

The Circle application is intentionally not represented as complete yet. The platform port will pin Circle as a submodule, provide the Pi 4 startup/audio/MIDI/storage adapters, and retain a host build for fast DSP tests.
