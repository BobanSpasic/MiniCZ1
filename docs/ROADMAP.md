# Roadmap

## Milestone 0 — repository and portable engine scaffold
- [x] Independent repository and project boundaries.
- [x] C++17 host build and test harness.
- [x] PD oscillator scaffold with eight selectable phase-map families.
- [x] Eight-stage envelope primitive.
- [x] Dual-line voice scaffold with six envelope instances.
- [x] Apply DCO envelope depth to oscillator pitch and DCW envelope to phase-warp amount.
- [ ] Verify/fix DSP algorithms against CZ-1 service documentation and measurements.

## Milestone 1 — CZ voice model
- [ ] Complete DCO pitch envelope, DCW waveform/phase distortion envelope, and DCA amplitude envelope semantics.
- [ ] Add key follow, velocity response, detune and line balance.
- [ ] Add ring/noise modulation and CZ performance modes.
- [x] Implement fixed-capacity 16-voice allocation and deterministic oldest-voice stealing.
- [ ] Add chorus and output conditioning.

## Milestone 2 — MIDI and compatibility
- [ ] MIDI channel voice messages and controller mapping.
- [ ] Identify request and CZ-compatible SysEx framing.
- [ ] Voice dump decode/encode, checksum and round-trip tests.
- [ ] Bank/program storage and import/export.
- [ ] Validate against a physical CZ-1 or known-good SysEx corpus.

## Milestone 3 — Circle / Raspberry Pi 4
- [ ] Pin Circle submodule and reproducible cross-build.
- [ ] PWM stereo audio output with bounded render loop.
- [ ] DIN MIDI and USB MIDI host support.
- [ ] SD card persistence and runtime INI configuration.
- [ ] HD44780 I2C panel first; SSD1306 and ST7789 follow.
- [ ] Physical boot, audio timing, MIDI and storage validation.

## Milestone 4 — release quality
- [ ] Regression suite for voice data, DSP and SysEx.
- [ ] Audio comparison against original CZ-1.
- [ ] Hardware test report and build artifacts.
- [ ] Licensing/attribution audit for all dependencies and assets.
