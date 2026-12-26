# MiniCZ1

Bare-metal Casio CZ-1 Phase Distortion synthesizer for Raspberry Pi 4, using Circle.

**Status: active prototype / not release-ready.** This is a clean, independent project. It does not modify or depend on MiniDexed or MiniRefaceDX.

## Goals

- Recreate the CZ-1's Phase Distortion synthesis architecture.
- Two independently shaped oscillator lines per voice, with native DCO/DCW/DCA envelope behavior.
- CZ-1 performance modes: Normal, Tone Mix and Key Split.
- 16-voice target polyphony, MIDI DIN/USB, and CZ-compatible SysEx.
- Raspberry Pi 4 bare-metal runtime using Circle and MiniDexed-style SD-card deployment, INI configuration, PWM/I2S audio and DIN MIDI.
- Hardware editor with HD44780 I2C as the first display target; SSD1306 and ST7789 planned.

## Current implementation

The current codebase is an expanding prototype, not a complete CZ-1 implementation:

- Host-side `minicz_ops` utility to list the 64-slot MCZO operation bank and import/export validated decoded 20-byte NORMAL/TONE MIX/KEY SPLIT records. It preserves other slots when importing, writes updates through a same-directory temporary file, and refuses to overwrite a malformed existing bank; raw record files are not SysEx and do not imply request-frame support.
- Lossless 144-byte native CZ tone container, low-nibble-first Casio codec and hidden waveform/window/modulation control-word decoder.
- Direct 0x30 tone-dump and slot-addressed 0x20/0x21 receive-frame parser/encoder for legacy 128-byte and native 144-byte payloads, with framing, slot, length, nibble and native-field validation; concatenated 0x30 `.syx` tone banks can be imported/exported.
- Standalone uPD933-derived phase-transfer/window oscillator and native DCO/DCW/DCA envelope decoder/state machine.
- Six native envelope states integrated into the voice renderer, with provisional/calibration-pending mappings for pitch, phase distortion and amplitude.
- Native uPD933 paired-line modulation controls: ring multiplication, alternate-line pitch modulation, noise pitch modulation and subtract-previous output mode. Noise pitch is latched every eight 40 kHz chip samples. Normal, Tone Mix and Key Split performance routing now use separate sound-engine voice pools, native 1–15 tone levels and the CZ-1 1–60 split-key scale. Tone Mix is limited to four simultaneous notes. An optional configurable stereo chorus is available in the audio output path; it is a digital approximation, not a verified recreation of the CZ-1 analog circuit. Tone Mix coarse/fine pitch offset and independent Key Split octave shifts are now applied from operation-memory records; per-engine chorus enable flags now route independently in Tone Mix and Key Split. The 62-page HD44780/encoder editor covers operation-memory slot selection, Normal/Tone Mix/Key Split mode selection, secondary-tone assignment, Tone Mix/Key Split tone levels, Key Split point, Tone Mix fine/coarse pitch offsets, Key Split octave shifts, bend range, aftertouch depths, portamento/glide values and enables, independent lower/upper Key Split portamento/glide controls, modulation enable and chorus. Mode changes preserve the pitch-effect settings and translate their flag positions between operation-memory layouts. The initial tone editor can edit line mode/octave, detune, vibrato (human-scale delay/rate/depth with native 16-bit conversion), all six eight-stage envelopes with human-scale rate/level conversion, both waveform selections and independent second-wave enables/windows on both physical lines, modulation selector, special modulation output and 16-character tone names, and per-line velocity sensitivity, attenuation and key-follow controls using the native nonlinear key-follow coefficient curves, plus native LINE 1 ↔ LINE 2 copy actions that preserve the global modulation bits. Human-value conversion for remaining native tone fields and remaining native tone controls still needs implementation. Complete SysEx transfer and DSP calibration also remain incomplete. A 64-slot operation-memory store now preserves the CZ-1's 20-byte Normal/Tone Mix/Key Split records in a CRC-protected MiniCZ1 file and can recall a selected slot at startup. Its portable native payload codec converts the 20-byte operation record to/from Casio's 40 low-nibble-first MIDI data bytes; the request/response frame and transfer sequencing are still unfinished. Synthesis/performance values are runtime state sourced from operation-memory data (or future SysEx/editor input), never from INI; when no operation record exists, a neutral NORMAL record is created.
- Fixed-capacity 16-voice synth and MIDI byte-stream parser with note on/off, all-notes-off, panic, configurable CZ-1 pitch bend (0–12 semitones, default ±3), CC1 modulation-wheel scaling of programmed native vibrato depth, channel/poly aftertouch with configurable modulation and amplitude depths, CC7 volume, CC11 expression and CC64 sustain pedal.
- SD-card `voices/` scanner for concatenated CZ-1 `.syx` banks. The HD44780/encoder editor adds a `LOAD VOICE BANK` page to browse files alphabetically and import the selected bank into programs 1–64; the CRC-protected `minicz1.bank` remains separate.
- Circle Raspberry Pi 4 runtime with hardware-only INI configuration for PWM/I2S output, sample rate, chunk size, DAC I2C address, master volume, DIN UART selection/baud, MIDI channel filtering, SysEx, optional HD44780 I2C display and rotary-encoder program navigation; direct tone-dump reception loads the tone into the selected program slot; the 64-slot bank and selected program are persisted to the SD card in a versioned, CRC-protected binary file with a backup copy. A concatenated Casio tone-bank file named `minicz1.syx` can also be imported at startup (up to 64 legacy/native direct tone frames) and is merged into the user tone slots before the binary bank is saved; after a successful import it is renamed to `minicz1.syx.imported` to prevent overwriting later user edits on every boot.
- Host CMake regression tests and a Circle Pi 4 cross-build workflow.

## Important limitations

The project is **not yet a finished instrument**. In particular:

- The CZ request/acknowledgement state machine, SEND/RECEIVE REQUEST 3 operation-memory transfers and voice-dump sequencing are not implemented. Slot-addressed 0x20/0x21 tone frames and direct 0x30 tone dumps are supported, but they are not a substitute for the complete CZ handshake.
- DIN MIDI transmit and USB MIDI host input/output are implemented (up to four devices, MIDI cable 0); broader CZ controller mapping and physical CZ-1 round-trip testing are outstanding.
- The 64-slot user tone bank, selected-program persistence and SD-card backup/recovery are implemented; native SEND/RECEIVE REQUEST 3 sequencing and bulk 64-slot operation-memory transfer, complete front-panel editing/recall, device-side bank/program SysEx transfer and physical storage power-loss testing remain outstanding. Host-side tone and operation-memory librarian tools are available.
- Native DSP is not yet proven equivalent to the CZ-1 hardware. Modulation pitch scaling, global chip-noise sequencing, Fine-pitch centering and pitch encoding still need comparison against a physical CZ-1; chorus parity with the analog CZ-1 circuit, output conditioning and audio comparison remain outstanding.
- The HD44780 I2C display and rotary encoder provide program navigation plus a partial 62-page performance/tone editor; remaining tone-field conversions, physical panel validation, HDMI audio and Pi 4 timing tests remain outstanding.

See [the contributor hand-off guide](docs/CONTRIBUTING.md), [architecture](docs/ARCHITECTURE.md), and [external source register](docs/REFERENCE_SOURCES.md) for code orientation and provenance. See the [audio bring-up and CZ-1 comparison guide](docs/AUDIO_COMPARISON.md) for Pi audio testing, tone loading, MIDI playback and controlled recordings. The host build also provides `minicz_render`, an offline SysEx-to-WAV renderer for repeatable tests (it uses the same experimental DSP engine, not an independent CZ-1 reference). See [the roadmap](docs/ROADMAP.md), [validation plan](docs/VALIDATION.md), [architecture](docs/ARCHITECTURE.md), and [reference-engine analysis](docs/REFERENCE_ENGINE_ANALYSIS.md) for implementation details and remaining work. Build success is not evidence of hardware compatibility or sound parity.

## Build and test (host)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Raspberry Pi 4 firmware build

The Circle stdlib dependency is pinned in `circle-stdlib`. With the Arm GNU bare-metal AArch64 toolchain installed, initialize the nested dependencies and build the Pi 4 image:

```sh
bash scripts/init-circle-submodules.sh
bash scripts/build-circle-pi4.sh
```

The firmware target is an early runtime milestone. Physical boot, MIDI I/O, audio timing and storage testing are still required.

## Project layout

- `include/minicz/` — portable public DSP interfaces
- `src/engine/` — Phase Distortion synthesis implementation
- `platform/circle/` — Circle/Raspberry Pi 4 bare-metal runtime
- `tests/` — host-side deterministic tests
- `docs/` — architecture, reference analysis, compatibility and hardware validation notes

## Host operation-memory librarian

The host build also provides `minicz_ops` for inspecting the 64-slot operation-memory container and exchanging decoded native 20-byte records:

```sh
# List populated operation-memory slots and their mode
./build/minicz_ops list minicz1.ops

# Import a decoded 20-byte NORMAL / TONE MIX / KEY SPLIT record into slot 5
./build/minicz_ops import-record minicz1.ops 5 operation-record.bin

# Export slot 5 as a decoded 20-byte record
./build/minicz_ops export-record minicz1.ops 5 operation-record.bin
```

The utility preserves other slots on import and writes updates through a same-directory temporary file before promoting the completed file. It refuses to overwrite an unreadable or malformed existing bank, and a failed/blocked temporary-file write leaves the original bank untouched. The record files are decoded operation bytes, not MIDI SysEx. REQUEST 3 framing, acknowledgements and transfer sequencing remain separate unfinished work. CTest exercises slot preservation, import/export round trips, new-bank creation, malformed/truncated input rejection, empty-slot export rejection and atomic-write failure safety.

## Licensing

The project is initially licensed under GPL-3.0-only. Any third-party code or assets added later must have its exact upstream license and attribution reviewed before inclusion. No proprietary Casio firmware, ROM, samples or factory data are included. The Melodee reference analysis documents the separate BSD-3-Clause provenance of its uPD933-derived CZ renderer and the non-redistributable status of its bundled Casio factory tones.

## Hardware safety

Raspberry Pi GPIO is 3.3 V only. Do not connect 5 V display pull-ups or external signals directly to GPIO. Use suitable level shifting and verify the audio output stage before connecting amplifiers.

## Runtime configuration

The Circle image reads `minidexed.ini` first as a base hardware configuration, then `minicz1.ini` as an optional override, both from the SD-card root. `minicz1.bank` stores 64 tones; `minicz1.ops` stores 64 operation-memory records. An empty selected operation slot is initialized with neutral operation-memory defaults. Synth and performance parameters are not read from INI; they are recalled from operation-memory data or changed through the performance UI. Both use MiniDexed's simple `Key=Value` style; the repository includes a `minicz1.ini` template. Current settings are:

| Setting | Default | Meaning |
|---|---:|---|
| `SoundDevice` | `pwm` | PWM and I2S (PCM5102A/PCM5122) are implemented; `hdmi` currently falls back to PWM with a warning |
| `SampleRate` | `48000` | PWM/I2S output rate; supported values are 44100 and 48000 |
| `ChunkSize` | `256` | Interleaved stereo words per Circle audio DMA block (64–4096, even) |
| `DACI2CAddress` | `0` | I2S DAC control address; 0 enables auto-detection / PCM5102A mode |
| `MasterVolume` | `64` | Global output level, independent of MIDI CC7/CC11 |
| `MIDIBaudRate` | `31250` | DIN MIDI UART baud rate |
| `DINUARTDevice` | `0` | Circle UART device 0 or 1 |
| `MIDIChannel` | `0` | 0 accepts all channels; 1–16 filters channel voice and tone SysEx |
| `ChannelsSwapped` | `0` | Swap stereo output channels
| `MIDIInputEnabled` | `1` | Enable/disable DIN MIDI input |
| `SysExEnabled` | `1` | Enable/disable CZ tone SysEx reception |
| `ToneBankEnabled` | `1` | Load/save the 64-slot `minicz1.bank` file on the SD-card root; a `.bak` recovery copy is maintained |
| `OperationMemoryEnabled` | `1` | Load/save the 64-slot `minicz1.ops` file on the SD-card root |
| `OperationMemorySlot` | `1` | Selected operation-memory slot, 1–64 |
| `OperationMemoryWrite` | `0` | Set to `1` to initialize/overwrite the selected slot with neutral operation-memory defaults at startup; return to `0` to recall saved data |
| `OperationMemoryProgramChange` | `1` | MIDI Program Change 1–64 selects tones; 65–128 recalls operation memories 1–64 |
| `LCDEnabled` | `0` | Enable HD44780 I2C status display and rotary encoder program navigation |
| `I2CDevice` | `1` | Circle I2C controller (Pi 4 supports 0–6; bus 1 uses GPIO2/3) |
| `LCDI2CAddress` | `0x27` | HD44780 I2C backpack address (commonly `0x27` or `0x3F`) |
| `LCDColumns` / `LCDRows` | `16` / `2` | Character display geometry (8–40 columns, 2–4 rows; UI uses first two rows) |
| `EncoderPinA` / `EncoderPinB` | `22` / `23` | Rotary encoder quadrature GPIO inputs, pulled up internally |
| `EncoderButtonPin` | `24` | Encoder push-button GPIO input, pulled up internally |

Unknown keys are ignored, so a MiniDexed-derived hardware INI can retain unrelated display/button options. The INI is intentionally limited to platform, hardware, MIDI transport, storage and control-surface configuration. CZ-1 tone, performance and synthesis parameters—including chorus, Tone Mix/Key Split, levels, aftertouch, pitch bend, sustain, portamento and glide—are not INI settings. They belong to native tone/operation-memory data loaded from files or to the performance editor UI. The current operation-memory container stores native 20-byte records; native CZ-1 SysEx request/response transfer and human-scaled editing for the remaining tone fields are still unfinished. The HD44780/encoder now provides a 62-page combined performance/tone editor in addition to program navigation and master-volume adjustment; complete tone editing remains outstanding. The software chorus is a digital approximation and has not been calibrated against the CZ-1 analog circuit. Portamento/glide ramps use operation-memory values, but the 10 ms-per-step timing conversion remains provisional and SOLO/legato behavior is not implemented. Tone Mix/Key Split voice allocation and per-engine settings are read from operation-memory records; the tone editor exposes human-scaled envelope parameters and selected raw native tone fields; human-facing conversion for remaining fields is still outstanding.


## Host tone-bank librarian

The host build also provides `minicz_bank` for managing the MiniCZ1 64-slot bank file without changing the instrument's synthesis state:

```sh
# Inspect populated slots and tone names
./build/minicz_bank list minicz1.bank

# Import a concatenated Casio direct 0x30 SysEx tone bank
./build/minicz_bank import-syx voices.syx minicz1.bank

# Export populated slots in ascending order as native 144-byte tone dumps
./build/minicz_bank export-syx minicz1.bank voices-export.syx 1 native

# Export legacy 128-byte tone dumps instead
./build/minicz_bank export-syx minicz1.bank voices-legacy.syx 1 legacy
```

The utility validates the complete input bank before writing. It currently handles direct 0x30 tone-bank dumps only; slot-addressed request/response transfers and operation-memory SysEx are intentionally not treated as tone-bank files. Sparse internal slots are packed in ascending order on SysEx export, because direct 0x30 frames do not carry a slot address.
