# Circle / Raspberry Pi 4 port

The Circle platform target is now scaffolded under this directory. The portable C++17 engine remains independent of Circle and continues to build with CMake on a normal host.

## Current implementation

- Circle stdlib is pinned as the root submodule in `circle-stdlib` at commit `3d081d2888f48f1d416917363b13baaacf35062e`; Circle and Circle-Newlib nested gitlinks are pinned by that revision.
- `platform/circle/` contains a Circle application entry point, kernel and Makefile.
- The Circle kernel reads `minidexed.ini` as the base and `minicz1.ini` as an optional override from the SD-card root in MiniDexed-style `Key=Value` format before initializing audio/MIDI.
- PWM and I2S output support 44.1 or 48 kHz. I2S uses Circle's native driver, supports PCM5102A directly and probes PCM512x/WM8960 DAC controllers over I2C bus 1 when available. `ChunkSize` and `DACI2CAddress` are applied. Master volume is configurable independently of MIDI CC7/CC11. HDMI currently falls back to PWM with a warning.
- DIN UART selection (0/1), standard 31.25 kbaud, MIDI channel filter, MIDI input enable and SysEx enable are configurable.
- DIN UART MIDI feeds the portable MIDI parser; note on/off, controllers, pitch bend, all-notes-off and panic are routed to the synth subject to the configured MIDI channel.
- Complete direct CZ tone SysEx frames are validated and loaded into the synth; tone banks and SD persistence are not implemented.
- `scripts/init-circle-submodules.sh` initializes the pinned dependencies.
- `scripts/build-circle-pi4.sh` configures Circle for Raspberry Pi 4 and cross-builds the image.
- `.github/workflows/circle-pi4.yml` performs the Pi 4 cross-build and uploads generated firmware artifacts.

This remains an early hardware runtime, not a release-ready standalone instrument. PWM/I2S audio and DIN MIDI are the implemented hardware paths. HDMI audio, USB MIDI host, MIDI transmit, tone-bank storage, display/editor, CZ-1 performance modes and physical hardware validation remain outstanding.

## Build

Install the Arm GNU bare-metal AArch64 toolchain (commands `aarch64-none-elf-gcc`, `g++` and `ar`) and run:

```sh
bash scripts/init-circle-submodules.sh
bash scripts/build-circle-pi4.sh
```

The script uses the pinned Circle stdlib revision and the Pi 4 build options tested in the MiniRefaceDX Circle integration. Do not float the Circle dependency to an unpinned branch.

## Target design

- Raspberry Pi 4, AArch64, Circle runtime.
- PWM stereo audio output, with rendering performed outside interrupt context.
- DIN MIDI through a UART and USB MIDI host support.
- SD-card voice storage and runtime configuration.
- HD44780 I2C character display as the first control surface.
- Optional SSD1306 I2C and ST7789 SPI display backends.

## Integration rules

1. Keep audio rendering bounded and allocation-free after initialization.
2. Do not call Circle filesystem, USB enumeration, display or logging APIs from the audio interrupt.
3. Transfer MIDI/control changes to the audio loop through bounded queues.
4. Track render deadlines, queue overflows and audio underruns.
5. Use 3.3 V-safe GPIO wiring and verify the audio output stage before connecting amplifiers.

## MiniDexed-style INI configuration

The runtime loads `minidexed.ini` first when present, then applies `minicz1.ini` as a project-specific override. Copy the repository-root `minicz1.ini` to the root of the FAT SD card; an existing MiniDexed INI can be reused as the base hardware file. Supported keys are `SoundDevice`, `SampleRate`, `ChunkSize`, `DACI2CAddress`, `ChannelsSwapped`, `MasterVolume`, `MIDIBaudRate`, `DINUARTDevice`, `MIDIInputEnabled`, `MIDIChannel` and `SysExEnabled`. Unknown MiniDexed keys are ignored. PWM and I2S are implemented; HDMI currently logs a warning and safely falls back to PWM. LCD/encoder and hardware override settings are not yet connected. `ChannelsSwapped` is parsed, but has no audible effect while the renderer is mono.


## Persistent tone bank

With `ToneBankEnabled=1` (the default), a valid incoming CZ tone dump is stored in the currently selected one of 64 program slots and saved to `minicz1.bank` in the SD-card root. The file is MiniCZ1's own versioned `MCZB` format with 144 raw bytes per occupied slot, a validity map and CRC32. A temporary file is promoted to the primary file while the previous primary is kept as `minicz1.bank.bak`; startup validates the primary and falls back to the backup. Set `ToneBankEnabled=0` in `minicz1.ini` to disable automatic persistence. This storage format is not a Casio disk image and has not yet been power-loss tested on physical SD hardware.
