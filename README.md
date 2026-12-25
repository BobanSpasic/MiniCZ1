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

- Lossless 144-byte native CZ tone container, low-nibble-first Casio codec and hidden waveform/window/modulation control-word decoder.
- Direct 0x30 tone-dump parser and encoder for legacy 128-byte and native 144-byte payloads, with framing, length, nibble and native-field validation.
- Standalone uPD933-derived phase-transfer/window oscillator and native DCO/DCW/DCA envelope decoder/state machine.
- Six native envelope states integrated into the voice renderer, with provisional/calibration-pending mappings for pitch, phase distortion and amplitude.
- Native uPD933 paired-line modulation controls: ring multiplication, alternate-line pitch modulation, noise pitch modulation and subtract-previous output mode. Noise pitch is latched every eight 40 kHz chip samples. Normal, Tone Mix and Key Split performance routing now use separate sound-engine voice pools, native 1–15 tone levels and the CZ-1 1–60 split-key scale. Tone Mix is limited to four simultaneous notes. An optional configurable stereo chorus is available in the audio output path; it is a digital approximation, not a verified recreation of the CZ-1 analog circuit. Tone Mix coarse/fine pitch offset and independent Key Split octave shifts are now applied from operation-memory records; per-engine chorus enable flags now route independently in Tone Mix and Key Split; full Operation Memory editing/transfer and DSP calibration remain incomplete. A 64-slot operation-memory store now preserves the CZ-1's 20-byte Normal/Tone Mix/Key Split records in a CRC-protected MiniCZ1 file and can recall a selected slot at startup.
- Fixed-capacity 16-voice synth and MIDI byte-stream parser with note on/off, all-notes-off, panic, configurable CZ-1 pitch bend (0–12 semitones, default ±3), CC1 modulation-wheel scaling of programmed native vibrato depth, channel/poly aftertouch with configurable modulation and amplitude depths, CC7 volume, CC11 expression and CC64 sustain pedal.
- Circle Raspberry Pi 4 runtime with INI-configurable PWM/I2S output, sample rate, chunk size, DAC I2C address, master volume, DIN UART selection/baud, MIDI channel filtering, SysEx, optional HD44780 I2C display and rotary-encoder program navigation; direct tone-dump reception loads the tone into the selected program slot; the 64-slot bank and selected program are persisted to the SD card in a versioned, CRC-protected binary file with a backup copy.
- Host CMake regression tests and a Circle Pi 4 cross-build workflow.

## Important limitations

The project is **not yet a finished instrument**. In particular:

- The 0x10/0x11 and 0x20/0x21 transfer request/acknowledgement state machine and voice-dump sequencing are not implemented. The current tone parser intentionally accepts only direct 0x30 payloads.
- DIN MIDI transmit, USB MIDI host, broader CZ controller mapping and physical CZ-1 round-trip testing are outstanding.
- The 64-slot user tone bank, selected-program persistence and SD-card backup/recovery are implemented; native SEND/RECEIVE REQUEST 3 sequencing and bulk 64-slot operation-memory transfer, full front-panel editing/recall, bank/program SysEx transfer, external import/export tools and physical storage power-loss testing remain outstanding.
- Native DSP is not yet proven equivalent to the CZ-1 hardware. Modulation pitch scaling, global chip-noise sequencing, Fine-pitch centering and pitch encoding still need comparison against a physical CZ-1; chorus parity with the analog CZ-1 circuit, output conditioning and audio comparison remain outstanding.
- The initial HD44780 I2C status/program display and rotary-encoder program navigation are implemented; full tone-editing menus, physical panel validation, HDMI audio and Pi 4 timing tests remain outstanding.

See [the roadmap](docs/ROADMAP.md), [validation plan](docs/VALIDATION.md), [architecture](docs/ARCHITECTURE.md), and [reference-engine analysis](docs/REFERENCE_ENGINE_ANALYSIS.md) for implementation details and remaining work. Build success is not evidence of hardware compatibility or sound parity.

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

## Licensing

The project is initially licensed under GPL-3.0-only. Any third-party code or assets added later must have its exact upstream license and attribution reviewed before inclusion. No proprietary Casio firmware, ROM, samples or factory data are included. The Melodee reference analysis documents the separate BSD-3-Clause provenance of its uPD933-derived CZ renderer and the non-redistributable status of its bundled Casio factory tones.

## Hardware safety

Raspberry Pi GPIO is 3.3 V only. Do not connect 5 V display pull-ups or external signals directly to GPIO. Use suitable level shifting and verify the audio output stage before connecting amplifiers.

## Runtime configuration

The Circle image reads `minidexed.ini` first as a base hardware configuration, then `minicz1.ini` as an optional override, both from the SD-card root. `minicz1.bank` stores 64 tones; `minicz1.ops` stores 64 operation-memory records. An empty selected operation slot is initialized from the current INI performance. Set `OperationMemoryWrite=1` for one startup to capture revised INI settings into that slot, then restore it to `0` so the saved operation is recalled instead of overwritten. Both use MiniDexed's simple `Key=Value` style; the repository includes a `minicz1.ini` template. Current settings are:

| Setting | Default | Meaning |
|---|---:|---|
| `SoundDevice` | `pwm` | PWM and I2S (PCM5102A/PCM5122) are implemented; `hdmi` currently falls back to PWM with a warning |
| `SampleRate` | `48000` | PWM/I2S output rate; supported values are 44100 and 48000 |
| `ChunkSize` | `256` | Interleaved stereo words per Circle audio DMA block (64–4096, even) |
| `DACI2CAddress` | `0` | I2S DAC control address; 0 enables auto-detection / PCM5102A mode |
| `MasterVolume` | `64` | Global output level, independent of MIDI CC7/CC11 |
| `PitchBendRange` | `3` | MIDI pitch bend range in semitones, 0–12 (CZ-1 default ±3) |
| `PortamentoEnabled` | `0` | Enable portamento between successive notes |
| `PortamentoTime` | `30` | CZ-1 portamento time setting, 0–99; current conversion is provisionally 10 ms per step |
| `PortamentoSweep` | `0` | `0` uses a fixed duration; `1` scales duration with semitone distance as on the CZ-1 |
| `GlideEnabled` | `0` | Enable pitch glide from the configured offset to the played note; mutually exclusive with portamento |
| `UpperPortamentoEnabled` / `UpperGlideEnabled` | `0` / `0` | Independent upper-zone effect switches for Key Split mode |
| `GlideNote` | `-2` | Initial glide offset in semitones, −12..+12 |
| `GlideTime` | `30` | CZ-1 glide time setting, 0–99; current conversion is provisionally 10 ms per step |
| `MIDIBaudRate` | `31250` | DIN MIDI UART baud rate |
| `DINUARTDevice` | `0` | Circle UART device 0 or 1 |
| `MIDIChannel` | `0` | 0 accepts all channels; 1–16 filters channel voice and tone SysEx |
| `ChannelsSwapped` | `0` | Swap stereo output channels
| `MIDIInputEnabled` | `1` | Enable/disable DIN MIDI input |
| `SysExEnabled` | `1` | Enable/disable CZ tone SysEx reception |
| `ToneBankEnabled` | `1` | Load/save the 64-slot `minicz1.bank` file on the SD-card root; a `.bak` recovery copy is maintained |
| `ChorusEnabled` | `0` | Enable the software stereo chorus approximation |
| `ChorusRate` | `34` | Chorus LFO rate, 0–127 (approximately 0.1–2.0 Hz) |
| `ChorusDepth` | `64` | Chorus delay modulation depth, 0–127 (up to 6 ms) |
| `ChorusMix` | `45` | Wet mix, 0–127 (up to 50% wet) |
| `PerformanceMode` | `normal` | `normal`, `tonemix` or `keysplit`; two-tone modes require a populated second program |
| `PerformanceTone2` | `2` | 1-based tone-bank slot for the second sound engine (1–64) |
| `SplitPoint` | `24` | CZ-1 keyboard split number (1–60; mapped from the instrument's low C1 key) |
| `Tone1Level` / `Tone2Level` | `15` / `15` | Independent sound-engine levels, CZ-1 scale 1–15 |
| `Tone1Enabled` / `Tone2Enabled` | `1` / `1` | Enable or mute each side of Tone Mix / Key Split |
| `AfterTouchModDepth` | `50` | Channel/poly pressure modulation depth, 0–99 |
| `AfterTouchAmpRange` | `0` | Pressure-controlled amplitude range, 0–15 |
| `LowerSustainEnabled` / `UpperSustainEnabled` | `1` / `1` | Independent sustain pedal enable for Key Split zones |
| `OperationMemoryEnabled` | `1` | Load/save the 64-slot `minicz1.ops` file on the SD-card root |
| `OperationMemorySlot` | `1` | Selected operation-memory slot, 1–64 |
| `OperationMemoryWrite` | `0` | Set to `1` to capture current INI performance settings into the selected slot at startup; return to `0` to recall it |
| `OperationMemoryProgramChange` | `1` | MIDI Program Change 1–64 selects tones; 65–128 recalls operation memories 1–64 |
| `LCDEnabled` | `0` | Enable HD44780 I2C status display and rotary encoder program navigation |
| `I2CDevice` | `1` | Circle I2C controller (Pi 4 supports 0–6; bus 1 uses GPIO2/3) |
| `LCDI2CAddress` | `0x27` | HD44780 I2C backpack address (commonly `0x27` or `0x3F`) |
| `LCDColumns` / `LCDRows` | `16` / `2` | Character display geometry (8–40 columns, 2–4 rows; UI uses first two rows) |
| `EncoderPinA` / `EncoderPinB` | `22` / `23` | Rotary encoder quadrature GPIO inputs, pulled up internally |
| `EncoderButtonPin` | `24` | Encoder push-button GPIO input, pulled up internally |

Unknown keys are ignored, so a MiniDexed-derived hardware INI can retain unrelated display/button options. `LCDEnabled=1` enables a Circle HD44780 I2C display and rotary encoder. Configure `I2CDevice`, `LCDI2CAddress`, `LCDColumns`, `LCDRows`, `EncoderPinA`, `EncoderPinB` and `EncoderButtonPin`. Rotation selects previous/next populated tone slots; the button advances to the next populated slot. The display shows program number and tone name. A long press enters master-volume adjustment (0–128); rotate to change volume and long-press again to return to program selection. A short press advances to the next populated program. Volume adjustments apply immediately but are not written back to the INI; set `MasterVolume` there for a persistent startup default. Full tone-editing menus and HDMI output are not implemented. `ChannelsSwapped` swaps the left/right audio channels. `ChorusEnabled=1` enables a software stereo chorus; adjust `ChorusRate`, `ChorusDepth` and `ChorusMix` (all 0–127). In Tone Mix and Key Split operation memories, the native per-tone chorus flags independently enable the effect for each engine; if no operation memory overrides them, `ChorusEnabled` applies to both engines. This is an optional digital effect approximation and has not been calibrated against the CZ-1's analog stereo chorus. `PerformanceMode=tonemix` layers the selected program with `PerformanceTone2`; it uses the CZ-1's four-note Tone Mix limit. `PerformanceMode=keysplit` routes notes at/below the configured CZ-1 split key to Tone 1 and notes above it to Tone 2. The split key numbering follows the 1–60 keyboard positions, with MIDI C1 mapped to key 1. Tone Mix allocates four notes across two four-voice pools; Key Split routes to separate eight-voice pools. Each engine has independent 1–15 level and enable settings. Missing/empty second program falls back to NORMAL with a warning. Tone Mix coarse pitch and fine adjustment are applied from operation memories; fine-tune centering remains provisional. Key Split lower/upper octave shifts are also applied. Per-engine chorus routing is supported from operation-memory flags; the DSP effect remains a digital approximation rather than a calibrated reproduction of the CZ-1 analog circuit. The 64-slot operation-memory file can save the current INI performance and recall a selected slot at startup. With `OperationMemoryProgramChange=1`, MIDI Program Change values 65–128 recall operation-memory slots 1–64; this is a MiniCZ1 convenience mapping, not the CZ-1's native Program Change behavior. Native SysEx transfer and full panel editing are not yet implemented. Key Split lower/upper sustain enable flags are implemented. Portamento and glide pitch ramps are now applied per voice; the CZ-1 manual confirms fixed-time vs pitch-distance sweep behavior and that glide starts offset from the key pitch before returning to standard pitch. The current 10 ms-per-step time conversion is provisional, and SOLO/legato behavior is not yet implemented. Portamento/glide ON/OFF flags are stored in native operation-memory effect bytes (including independent Key Split lower/upper flags); the INI switches seed a new operation-memory slot and provide defaults when operation memory is disabled. Missing or invalid settings retain safe defaults. The file is read once during startup.
