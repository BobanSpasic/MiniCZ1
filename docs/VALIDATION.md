# Validation status

## Automated host validation

The GitHub Actions host workflow is configured in `.github/workflows/host-ci.yml`. The first recorded successful run is workflow run #20:

- [Host CI run #20](https://github.com/BobanSpasic/MiniCZ1/actions/runs/51674937228) — completed successfully.
- CMake configure, C++ build and CTest passed.

Build locally with:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The current tests cover finite prototype oscillator output, envelope sustain/release behavior, dual-line rendering, normalized phase progression, 16-voice allocation/stealing, and the CZ low-nibble-first codec's documented known vectors, round-trip behavior, odd-length rejection and invalid-nibble rejection. They are not proof of CZ-1 audio accuracy or complete SysEx interoperability. The framed parser accepts direct 0x30 tone dumps and slot-addressed 0x20/0x21 receive-tone frames. The 0x10/0x11 and 0x20/0x21 request/control messages are not interchangeable with tone payloads; the complete request/acknowledgement transfer state machine remains unimplemented.

## Reference-engine analysis

The native CZ-1 implementation in Melodee and its documented uPD933 model have now been inspected. See [REFERENCE_ENGINE_ANALYSIS.md](REFERENCE_ENGINE_ANALYSIS.md). This research identifies the prototype's principal shortcomings and defines the next engine replacement work.

## Not yet validated

- Native CZ-1 DCO/DCW/DCA rate, target, key-follow and modulation behavior in MiniCZ1.
- Phase-function and window parity against the uPD933 model.
- DCA logarithmic amplitude response and output-stage calibration.
- Hardware interoperability of direct native/legacy tone SysEx receive/transmit, including round-trip behavior with a physical CZ-1.
- All CZ-1 factory voice parameters (factory sound data is not included).
- Polyphony, paired-line ring/noise modulation pitch scaling, chip-global noise sequencing and parity with the CZ-1 analog stereo chorus.
- Physical Circle Pi 4 boot and hardware timing; automated cross-builds are run in CI.
- PWM audio quality, worst-case timing and underrun behavior.
- DIN/USB MIDI interoperability.
- Physical HD44780/backpack/encoder operation; SSD1306 and ST7789 support is not implemented.
- Audio/SysEx comparison with an original Casio CZ-1.

Do not describe these items as working until tests and evidence are committed.


## Native tone and Kasploosh findings

A lossless 144-byte `CZ1Tone` container and low-nibble-first codec are now present in `include/minicz/cz1_tone.h` and `src/engine/cz1_tone.cpp`. The codec is tested against the published 0xA4 -> 0x04 0x0A vector and additional examples.

Kasploosh's bit-level CZ-1 investigation is recorded in [REFERENCE_ENGINE_ANALYSIS.md](REFERENCE_ENGINE_ANALYSIS.md). It documents SysEx-only raw waveform codes, independent window selection, hidden modulation codes, and the special modulation output bit. These are empirical observations; complete rendering and hardware verification remain outstanding.


## SysEx voice-bank directory

The Circle runtime scans `voices/` on the SD card at startup and indexes up to 32 `.syx` files (case-insensitive extension), sorted alphabetically. In the HD44780/encoder editor, the `LOAD VOICE BANK` page browses the list; rotate to choose a file and press to import it. Each file must be a concatenated direct CZ tone-dump bank accepted by `CZ1SysEx::parseToneBank`, containing 1–64 tones. Tones are loaded in file order into programs 1..N; existing higher-numbered programs are retained. When `ToneBankEnabled=1`, the import is persisted through the CRC-protected `minicz1.bank` save path. Physical SD-card directory enumeration and LCD browsing still require Pi 4 validation.

## HD44780 I2C panel and rotary encoder

The Circle target can optionally initialize a HD44780 character LCD through Circle's `CHD44780Device` I2C driver and poll a quadrature rotary encoder plus active-low push button. Enable with `LCDEnabled=1`; configure `I2CDevice`, `LCDI2CAddress`, `LCDColumns` (8–40), `LCDRows` (2–4), `EncoderPinA`, `EncoderPinB` and `EncoderButtonPin` in `minicz1.ini`. Rotation moves between populated tone slots; the button advances to the next populated slot. The first two LCD rows show program number and tone name. Keep encoder pins distinct and do not use GPIO2/3 for encoder wiring when I2C bus 1 is selected. Physical display/backpack pinout, voltage and encoder direction/debounce still require validation on the actual build.


## Repeatable audio comparison tooling

The host build now produces `minicz_render`. It accepts one direct CZ 0x30 tone dump or a concatenated direct tone bank and renders a selected tone/note/velocity to stereo PCM16 WAV. This validates the same SysEx import path used by the project and provides repeatable recordings for DSP regression work. It is not an independent reference implementation: it uses MiniCZ1's own engine. See [AUDIO_COMPARISON.md](AUDIO_COMPARISON.md) for Pi 4 audio bring-up, MIDI playback, render commands and a controlled CZ-1 recording procedure.


## PCM output conversion and runtime diagnostics

The Circle audio path and host renderer share the portable `convertStereoToPcm16` converter. It provides deterministic signed PCM16 interleaving, optional L/R swap, hard full-scale limiting and replacement of NaN/Inf samples with silence. The Circle target records frame count, peak, clipped samples and non-finite samples, and reports the first clipping/non-finite fault in the system log. Host regression coverage is in `tests/test_audio_output.cpp`. These tests validate conversion behavior, not the electrical output level or DAC performance; those still require physical Pi 4 testing.


## USB MIDI host input

The Circle Pi 4 target initializes Circle's xHCI host controller when `USBMIDIEnabled=1` (default). `MIDIInputEnabled=0` disables incoming MIDI from both DIN and USB without disabling MIDI output. It discovers up to four USB Audio Class MIDI 1.0 devices (`umidi1` through `umidi4`), registers packet handlers, polls plug-and-play changes in the main task loop, and maintains an independent MIDI byte parser for each device. MIDI cable 0 is routed through the same event handler as DIN input. Connect USB MIDI devices before boot or hot-plug them after startup. This is a build-level implementation; actual adapter/controller interoperability still requires Pi 4 testing.


## MIDI output and manual tone export

`MIDIOutputEnabled=1` enables the DIN UART transmitter at 31,250 baud. `USBMIDIEnabled=1` enables Circle USB MIDI host input/output. In the front-panel performance/tone editor, cycle to page 61 (`SEND TONE SYSEX`) and press the encoder button to transmit the currently selected/edited tone as a native 144-byte direct 0x30 dump. The action sends to the configured DIN output and every discovered USB MIDI device on cable 0. This is a direct tone dump, not the CZ request/acknowledgement protocol; connect the correct MIDI output wiring and verify the target device's receive behavior before relying on it.


## Audio queue and render timing diagnostics

The Pi 4 render loop uses Circle's actual queue size rather than a duplicated capacity constant. It monitors the queued-frame watermark, measures each DSP chunk against its real-time duration budget using Circle's 1 MHz clock, detects partial queue writes, and reports the first low-water/deadline/write fault. These are runtime diagnostics; only physical Pi 4 testing can establish whether a specific DAC, sample rate and `ChunkSize` setting remain underrun-free under sustained MIDI and panel activity.



## MIDI 1.0 parser edge cases

The host regression suite also exercises malformed and over-capacity SysEx recovery, realtime bytes interleaved with SysEx, running-status cancellation by System Common messages, and reserved status handling. Undefined System Common bytes F4/F5 cancel running status without being emitted as events; reserved realtime bytes F9/FD are ignored. An oversized SysEx is discarded through its terminating F7 and the parser resumes at the next valid status. These tests validate parser behavior only; they do not replace testing with physical DIN and USB MIDI interfaces.


## Operation-memory librarian and atomic-write regression tests

The host build includes `minicz_ops`, which lists the 64-slot MiniCZ1 operation-memory container and imports/exports validated decoded 20-byte NORMAL, TONE MIX or KEY SPLIT records. These record files are not SysEx messages. The tool preserves unrelated slots, creates a new bank when needed, rejects malformed existing banks and truncated records, and refuses to export empty slots.

Bank updates are written to a same-directory temporary file and promoted only after the complete write succeeds. The CLI integration test also simulates an occupied temporary path and verifies that the existing bank and the blocking file remain unchanged. Run the full host suite with the CMake/CTest commands above.

- [Host CI run #731](https://github.com/BobanSpasic/MiniCZ1/actions/runs/51922480724) — passed after the atomic-write implementation and CLI regression tests (commit `e8994acd`).
- This host result does not validate SD-card power-loss behavior on the Raspberry Pi 4, nor does it implement Casio REQUEST 3 framing, acknowledgements or bulk operation-memory transfer.
