# Roadmap

## Milestone 0 — repository and portable engine scaffold
- [x] Independent repository and project boundaries.
- [x] C++17 host build and test harness.
- [x] Prototype PD oscillator, eight-stage envelope and dual-line voice scaffold.
- [x] Fixed-capacity 16-voice allocation and deterministic oldest-voice stealing.
- [x] Initial host CI run #20 passed.
- [x] Analyze Melodee/VintageS native CZ engine and document reference architecture.
- [ ] Replace prototype DSP with tested native CZ/uPD933 behavior.

## Milestone 1 — CZ voice model
- [ ] Lossless native CZ tone structure and validation.
- [ ] Separate DCO, DCW and DCA envelope decoding and native rate/target laws.
- [ ] uPD933 phase functions and phase-window behavior.
- [ ] Nonlinear DCA response and velocity/level behavior.
- [ ] Key follow, detune and vibrato.
- [ ] Two-line modes and independent line state.
- [ ] Ring/noise modulation and CZ performance modes.
- [ ] Chorus and output conditioning.
- [ ] Regression tests against documented reference vectors.

## Milestone 2 — MIDI and compatibility
- [ ] MIDI channel voice messages and controller mapping.
- [ ] CZ-1 SysEx parser/encoder based on verified format documentation.
- [ ] Voice dump decode/encode and round-trip tests.
- [ ] Bank/program storage and import/export.
- [ ] Validate against a physical CZ-1 or known-good user-supplied SysEx corpus.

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
