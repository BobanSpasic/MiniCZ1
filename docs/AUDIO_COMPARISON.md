# Audio bring-up and CZ-1 comparison

This procedure is intended to get the first useful audio out of a Raspberry Pi 4 and make repeatable comparisons with an original Casio CZ-1. It does not imply that the current renderer is already hardware-accurate.

## 1. Prepare a tone bank from the CZ-1

1. Connect the CZ-1 MIDI OUT to a computer MIDI interface.
2. Use a SysEx librarian to request or capture a CZ-1 tone dump. Save a **direct 0x30 tone bank** as `minicz1.syx` (or save one direct tone dump).
3. Keep an untouched copy of the original SysEx file. MiniCZ1 currently imports direct tone-dump frames; it does not yet implement the complete CZ-1 request/acknowledgement transfer protocol.
4. Copy `minicz1.syx` to the root of the MiniDexed-compatible SD card. On first successful import the firmware renames it to `minicz1.syx.imported` and persists the tone bank as `minicz1.bank`.
5. The bank import accepts up to 64 concatenated direct tone frames. A single tone is placed in program 1.

Use a tone that you have verified plays on the CZ-1. Do not use a patch that relies on undocumented behavior as the first audio test.

## 2. Choose and connect the audio output

### Recommended: I2S DAC

Use a known-compatible I2S DAC such as PCM5102A and a proper line-level output stage. Set these hardware/runtime values in `minicz1.ini`:

```ini
SoundDevice=i2s
SampleRate=48000
ChunkSize=256
DACI2CAddress=0
ChannelsSwapped=0
MasterVolume=128
```

The PCM5102A is generally a line-level output, not a speaker power amplifier. Connect it to a mixer, audio interface line input, or suitable amplifier.

### Alternate: PWM

For a PWM test, set `SoundDevice=pwm`. Raspberry Pi PWM output requires an appropriate low-pass filter and safe line-level interface. It is not a headphone output. Do not connect a raw GPIO signal directly to a line input or speaker.

Start with `MasterVolume=64` if the downstream input is sensitive; use 128 only after confirming the output level is safe. This setting controls overall output gain, not the CZ patch.

## 3. Connect MIDI input

Use a proper 5-pin DIN MIDI input circuit with opto-isolation and a 3.3 V-safe UART output. Do not connect the 5 V MIDI current loop directly to a Pi GPIO pin.

Default configuration is 31,250 baud on UART device 0, accepting all MIDI channels. Send:
- Program Change 0 to select tone slot 1 (MIDI program numbers are zero-based).
- Note On, channel 1, note 60, velocity 100.
- Note Off after about 1–2 seconds.

For a tone bank, program changes 0–63 select tone slots 1–64. If no tone is loaded, the current audio engine has no guaranteed CZ patch to sound; load a valid SysEx tone first.

## 4. Build and run the offline reference renderer

The host renderer reads the same direct CZ SysEx tone format and writes stereo PCM16 WAV. It is useful for checking tone parsing, getting a repeatable baseline, and comparing a host render with a recording of the Pi output. It uses the same MiniCZ1 DSP engine, so it is **not an independent CZ-1 reference**.

Build:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Render program 1, middle C, velocity 100:

```sh
./build/minicz_render minicz1.syx minicz1-note60.wav 1 60 100 1.5 1.0 48000
```

Arguments are: input SysEx, output WAV, program (1–64), MIDI note (0–127), velocity (1–127), gate seconds, release-tail seconds, and sample rate (44100 or 48000). For a single-tone file, use program 1. The tool prints peak, RMS and pre-limiter clipping counts; a high clipping count is a warning that the engine output is exceeding full scale.

## 5. Record a controlled hardware comparison

For a meaningful first comparison:

1. Use the exact same tone SysEx on both instruments. Send the tone to MiniCZ1 and load/retain that tone on the CZ-1.
2. Set both instruments to the same MIDI note, velocity, note-on duration, pitch bend and modulation-wheel state. Start with one note and no controllers.
3. Disable chorus and external effects on both sides for the first comparison. MiniCZ1 chorus is an approximation and should be tested separately.
4. Record the CZ-1 and MiniCZ1 through the same audio interface, at the same sample rate and with conservative input gain. Avoid clipping.
5. Compare pitch/frequency, attack and release timing, harmonic spectrum, steady-state level and stereo behavior. Level-match recordings before comparing timbre.
6. Repeat with several notes across the keyboard, then with velocity changes, each waveform/window family, ring/noise modes and finally performance modes.

For a first diagnostic set, use notes 36, 48, 60, 72 and 84 at velocities 40, 80 and 120. Keep a log of the exact SysEx hash, note, velocity, sample rate, output device and recording gain with each capture.

## 6. What the result means today

The Pi 4 cross-build and host regression suite are automated. They do not prove that the board boots, that the selected DAC is wired correctly, that the audio queue never underruns, or that the sound matches the CZ-1.

Known comparison gaps include native phase/window calibration, envelope clock/rate calibration, key-follow and pitch scaling, chip-global noise behavior, fine tuning, special modulation output, analog chorus parity and output-stage calibration. The current renderer should be treated as an experimental CZ-compatible engine, not a finished or verified CZ-1 clone.

When reporting a test, include:
- Pi model and firmware commit;
- PWM or I2S DAC model and wiring;
- `minicz1.ini` hardware settings;
- tone SysEx file (or its SHA-256);
- MIDI note, velocity and duration;
- whether audio was silent, distorted, intermittent or clean;
- a short unprocessed recording if available.
