# Circle / Raspberry Pi 4 port

This directory is reserved for the bare-metal platform adapter. The portable DSP library in the repository root is the source of truth and must remain buildable on a normal host.

## Target design

- Raspberry Pi 4, AArch64, Circle runtime.
- PWM stereo audio output, with rendering performed outside interrupt context.
- DIN MIDI through a UART and USB MIDI host support.
- SD-card voice storage and runtime configuration.
- HD44780 I2C character display as the first control surface.
- Optional SSD1306 I2C and ST7789 SPI display backends.

## Current status

No Circle submodule, firmware entry point, hardware driver or Pi 4 image is committed yet. These are deliberate release gates: the Circle dependency revision and its nested dependencies must be pinned and reproducibly built before adding platform code. Do not treat the host engine as a bootable Pi image.

## Integration rules

1. Keep audio callback work bounded and allocation-free.
2. Do not call Circle filesystem, USB enumeration, display or logging APIs from the audio interrupt.
3. Transfer MIDI/control changes to the audio thread through bounded queues.
4. Track render deadlines, queue overflows and audio underruns.
5. Use 3.3 V-safe GPIO wiring.
