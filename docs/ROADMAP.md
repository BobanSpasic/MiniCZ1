# Roadmap

## Milestone 0 — repository and portable engine scaffold
- [x] Independent repository and project boundaries.
- [x] C++17 host build and test harness.
- [x] SD-card `voices/` directory discovery and alphabetic HD44780/encoder browser for concatenated CZ-1 `.syx` tone banks; selected bank imports into the internal 64-program tone store.
- [x] Host-side `minicz_render` tool: direct CZ tone SysEx/bank to stereo PCM16 WAV for repeatable DSP and recording comparisons; it shares the experimental MiniCZ1 engine and is not an independent hardware reference.
- [x] Host-side `minicz_bank` librarian: inspect 64-slot MCZB files and import/export concatenated direct 0x30 SysEx banks (native or legacy); sparse slots are packed in ascending order on export.
- [x] Prototype PD oscillator, eight-stage envelope and dual-line voice scaffold.
- [x] Fixed-capacity 16-voice allocation and deterministic oldest-voice stealing.
- [x] Initial host CI run #20 passed.
- [x] Analyze Melodee/VintageS native CZ engine and document reference architecture.
- [x] Implement uPD933 paired-line ring multiplication, alternate-line/noise pitch modulation and subtract-previous output routing, with 40 kHz / 8-chip-sample noise pitch latching.
- [x] Implement alternate-line pitch-modulation selector paths from the MAME uPD933 register model (host-domain scaling remains provisional).
- [ ] Complete hardware-calibrated native CZ/uPD933 behavior, special output mode and analog chorus parity.

## Milestone 1 — CZ voice model
- [x] Lossless 144-byte native CZ tone container retaining all raw bytes.
- [x] Casio low-nibble-first nibble encoder/decoder with known-vector and malformed-input tests.
- [x] Preserve/decode the undocumented waveform, window, modulation and reserved-bit control word, including aliases.
- [x] Validate native CZ-1 tone machine-value ranges before accepting 144-byte SysEx dumps; raw bytes remain lossless after validation.
- [ ] Complete editor-value conversion for remaining native tone controls, retaining raw machine values separately from panel values.
- [x] Decode DCO, DCW and DCA envelopes with native rate/target domains and sample-rate scaling.
- [x] Integrate six native DCO/DCW/DCA envelope states into the voice path; native control domains currently drive the prototype oscillator and need renderer calibration.
- [x] uPD933 phase transfer functions and independent phase-window behavior integrated into native voice lines, including pitch-dependent DCW limiting; continuous fp32 phase, modulation timing and hardware calibration remain unfinished.
- [x] Implement all eight raw waveform transfer codes, including Null, Resonance/Multi-Sine and Pulse2.
- [x] Implement all eight window codes, including DoubleSaw aliases, independently of waveform selection.
- [x] Preserve and render all 512 waveform1/waveform2/window combinations in host regression tests.
- [ ] Classify redundant/reverse-equivalent results across the 512 combinations.
- [x] Implement paired-line uPD933 ring enable, alternate-line/noise pitch modulation and output-bit-2 subtract-previous behavior; host-domain pitch scaling and chip-global noise sequencing remain approximate.
- [x] Integrate the uPD933 logarithmic DCA transfer table, attenuation/velocity sensitivity and key-follow rate scaling in the voice output path (hardware calibration remains).
- [x] Implement native vibrato waveform selection, rate, delay and depth in the voice pitch path (control-clock interpolation and hardware calibration remain).
- [x] Implement documented DCO detune and DCW key-follow; DCA key-follow scales envelope rate (hardware calibration remains).
- [x] Integrate single-line, dual-line and duplicated-line voice modes with separate phase and envelope state; validate all native mode semantics against CZ-1.
- [x] Implement all uPD933 modulation control combinations (ring, alternate-line pitch, noise pitch and subtract-previous output) in the paired-line voice path.
- [x] CZ-1 Normal, Tone Mix and Key Split routing with separate engine pools, tone levels, split-key numbering and four-note Tone Mix limit; hardware polyphony validation remains.
- [x] Optional configurable stereo chorus in the output path (digital approximation; analog CZ-1 circuit parity remains unverified).
- [ ] Match the CZ-1 analog stereo chorus response and complete output conditioning.
- [x] MIDI channel/poly aftertouch routed to native vibrato depth and amplitude range using CZ-1 global depth settings (amplitude mapping still needs hardware calibration).
- [x] 64-slot CZ-1 operation-memory record model and CRC-protected MiniCZ1 SD file; selected-slot startup recall and optional neutral-slot initialization through the storage/configuration setting are implemented.
- [x] Decode and apply Tone Mix Tone 2 signed octave/note pitch and Key Split lower/upper octave shifts; fine-tune centering awaits CZ-1 verification.
- [x] Independent Tone Mix / Key Split chorus enable flags and separate per-engine stereo delay/LFO state; analog chorus parity remains unverified.
- [x] Apply operation-memory portamento time/sweep and glide note/time as sample-accurate per-voice pitch ramps; decode native NORMAL/TONE MIX/KEY SPLIT effect flags, including independent Key Split lower/upper enables.
- [x] Add a 24-page HD44780/encoder performance-editor section (pages 0–23) for operation-memory slot, Normal/Tone Mix/Key Split mode, secondary-tone assignment, Tone Mix/Key Split levels, split point, Tone Mix fine/coarse pitch offsets, Key Split octave shifts, bend range, aftertouch, independent lower/upper Key Split portamento/glide, modulation enable and chorus; edits apply live and persist to the selected operation slot. Combined with tone-editor pages 24–60 and direct tone SysEx send on page 61, the panel has 63 pages (0–61).
- [x] Add initial front-panel native tone editing for line mode/octave, detune, vibrato and all six eight-stage DCO/DCW/DCA envelope sets, preserving raw machine values and sustain/end markers (tone-editor pages 24–60).
- [x] Add both waveform selectors, second-wave enable and independent window selectors for each physical line, plus line-1 modulation/special-output controls; preserve unrelated control-word bits.
- [x] Add a 16-character printable-ASCII tone-name editor backed by the native tone name bytes.
- [x] Add native 57-byte LINE 1 → LINE 2 and LINE 2 → LINE 1 copy actions; preserve the LINE 1 global modulation/output bits when copying the second line into it.
- [x] Expose per-line DCO/DCW/DCA velocity sensitivity, DCW/DCA key follow and DCA attenuation controls without disturbing adjacent envelope/end bits.
- [x] Implement and exhaustively test the published DCO/DCW/DCA envelope rate/level human-to-machine and machine-to-human integer conversions, including extended DCA rate and DCO level ranges; expose human values in the panel editor.
- [x] Port the native CZ vibrato delay/rate/depth panel-to-machine conversion from the Melodee CZ editor; expose 0–99 values in the MiniCZ1 panel and test all 300 values plus published known vectors.
- [x] Port the native DCA exponential key-follow and DCW linear key-follow coefficient curves from the Melodee/Ravel CZ renderers; use the coefficient bytes in the 144-byte tone instead of treating the 0–9 panel selectors as DSP coefficients.
- [ ] Add verified conversion for remaining native tone fields; validate panel navigation on physical hardware.
- [ ] Calibrate the CZ-1 portamento/glide time-unit-to-milliseconds curve and SOLO/legato behavior against hardware; native SysEx request/response transfer and physical round-trip validation remain.
- [ ] Regression tests against documented reference vectors.

## Milestone 2 — MIDI and compatibility
- [x] DIN UART MIDI input, running status, realtime-safe SysEx framing, note on/off, all-notes-off and panic.
- [x] Pitch bend (14-bit MIDI input, configurable 0–12 semitones; CZ-1 default ±3) and Reset All Controllers.
- [x] MIDI CC7 channel volume and CC11 expression, including live output attenuation and Reset All Controllers defaults.
- [x] MIDI CC1 modulation wheel scales the programmed native vibrato depth; physical controller validation remains.
- [x] MIDI CC64 sustain pedal with deferred per-voice note-off, plus independent Key Split lower/upper sustain enable flags; host regression test included.
- [x] 64-slot volatile tone bank; incoming tone dumps populate the selected slot and MIDI Program Change selects populated slots.
- [x] Channel/poly aftertouch input and configurable modulation/amplitude response (hardware calibration remains).
- [x] Circle USB MIDI host input with up to four hot-plugged class-compliant devices, independent MIDI parser state per device and cable-0 routing; physical device interoperability remains to be tested.
- [x] DIN UART MIDI output and USB MIDI class-device output for native tone SysEx, initiated from the front-panel editor.
- [ ] Broader CZ controller mapping and hardware loopback validation.
- [x] Implement direct 0x30 legacy/native tone SysEx encoding with strict format checks and round-trip tests.
- [x] Separate direct tone payload parsing from 0x10/0x11 and 0x20/0x21 request/control messages; request/acknowledgement sequencing remains unimplemented.
- [x] Parse/encode slot-addressed legacy/native CZ receive-tone frames and store received tones in the requested internal program slot.
- [ ] Complete request/acknowledgement state machine, SEND/RECEIVE REQUEST 3 operation-memory transfer, voice-dump sequencing and physical-device round-trip tests.
- [x] Parse direct CZ-1 0x30 tone dumps and slot-addressed 0x20/0x21 receive frames (legacy 128-byte and native 144-byte payloads), with strict framing/slot/length/nibble validation.
- [x] Load received CZ tone data into the polyphonic voice engine (first native-envelope playback integration; phase renderer and full parameter map remain pending).
- [x] Preserve raw hidden waveform/window/modulation fields in the tone container; apply all native tone fields to the renderer remains unfinished.
- [ ] Voice dump encode, transfer sequencing and physical-device round-trip tests.
- [x] 64-slot user tone bank binary serialization with version, validity map, selected-program metadata and CRC32; host round-trip/corruption and v1-compatibility tests, plus native-tone validation on store and restore.
- [x] Portable 64-slot operation-memory bank with the native 20-byte NORMAL/TONE MIX/KEY SPLIT record layouts and CRC-protected SD persistence; selected slot can be captured from INI and recalled at startup.
- [x] Implement the native 20-byte operation-memory payload codec as 40 low-nibble-first MIDI-safe data bytes, with round-trip and malformed-input tests.
- [x] Add host-side `minicz_ops` tooling to list MCZO banks and import/export validated decoded 20-byte operation records while preserving unrelated slots; writes use a same-directory temporary file and atomic promotion. CLI integration tests cover slot preservation, round trips, new-bank creation, malformed/truncated inputs, empty-slot export and failed-write safety; this is not a SysEx transfer implementation.
- [ ] Identify and implement the complete operation-memory SysEx request/response frames and SEND/RECEIVE REQUEST 3 sequencing, bulk 64-slot transfer, interactive panel editing and full 128-slot cartridge/internal mapping.
- [ ] Validate against a physical CZ-1 or known-good user-supplied SysEx corpus.

## Milestone 3 — Circle / Raspberry Pi 4
- [x] Pin Circle stdlib submodule and its nested Circle/Newlib revisions.
- [x] Reproducible Circle Pi 4 cross-build and artifact upload in CI.
- [x] Circle PWM stereo audio render loop and first Pi 4 cross-build/artifact.
- [x] Shared, host-tested float-stereo to PCM16 conversion with channel swap, clipping detection and non-finite sample muting; Circle reports audio faults, queue low-water events and render-deadline overruns without flooding the log.
- [ ] Measure render deadlines and underruns on physical Pi 4 hardware.
- [x] DIN MIDI UART note input and CZ tone-dump receive path (tones stored in selected SD-backed program slot).
- [x] USB MIDI host input through Circle's class driver, hot-plug polling and MIDI parser routing.
- [x] DIN UART and USB MIDI output transports; direct native 0x30 tone SysEx transmit is available from combined-editor page 61 (the 62nd page).
- [ ] CZ request/acknowledgement state machine and operation-memory transfer.
- [x] MiniDexed-style root `minidexed.ini` base + optional `minicz1.ini` hardware configuration (audio backend/rate/chunk, DAC, master output level, DIN UART/baud, MIDI channel, SysEx, storage and panel settings); synthesis/performance values are deliberately excluded.
- [x] SD tone-bank persistence with temporary-file promotion, backup recovery, CRC validation, selected-program persistence and `ToneBankEnabled` INI option.
- [ ] Physical SD-card write/power-loss validation and hardware-specific display/audio override integration.
- [x] I2S audio output through Circle with optional I2C DAC detection; PCM5102A operation without I2C control.
- [ ] HDMI audio backend.
- [x] Initial HD44780 I2C status display and rotary encoder program navigation, configurable through the MiniDexed-style INI.
- [x] Front-panel master-volume adjustment (0–128) through rotary encoder long-press mode.
- [ ] Full tone editing menus, persistent front-panel settings, SSD1306/ST7789 support and physical panel validation.
- [ ] Physical boot, audio timing, MIDI and storage validation.

## Milestone 4 — release quality
- [ ] Regression suite for voice data, DSP and SysEx.
- [ ] Audio comparison against original CZ-1.
- [ ] Hardware test report and build artifacts.
- [ ] Licensing/attribution audit for all dependencies and assets.
