# Circle / Raspberry Pi 4 port

The Circle platform target is now scaffolded under this directory. The portable C++17 engine remains independent of Circle and continues to build with CMake on a normal host.

## Current implementation

- Circle stdlib is pinned as the root submodule in `circle-stdlib` at commit `3d081d2888f48f1d416917363b13baaacf35062e`; Circle and Circle-Newlib nested gitlinks are pinned by that revision.
- `platform/circle/` contains a Circle application entry point, kernel and Makefile.
- The current bare-metal milestone initializes a 48 kHz PWM stereo audio queue and renders the portable 16-voice synth in the main loop, outside interrupt context.
- DIN UART MIDI at 31.25 kbaud feeds the portable MIDI parser; note on/off, all-notes-off and panic are routed to the synth.
- Complete CZ tone SysEx frames are validated and retained in RAM; they are not yet applied to the sound engine or saved to SD.
- `scripts/init-circle-submodules.sh` initializes the pinned dependencies.
- `scripts/build-circle-pi4.sh` configures Circle for Raspberry Pi 4 and cross-builds the image.
- `.github/workflows/circle-pi4.yml` performs the Pi 4 cross-build and uploads generated firmware artifacts.

This is an early hardware runtime, not yet a usable standalone instrument: MIDI input, patch storage, display/editor, CZ-1 performance modes and hardware validation are not implemented. Since the current host synth API has no MIDI driver attached, the first firmware image is an audio-runtime integration milestone rather than a complete playable product.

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
