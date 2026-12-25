# CZ-1 engine reference analysis

This document records the reference implementations to study before replacing MiniCZ1's analytical oscillator prototype. It distinguishes documented behavior, independently implemented behavior, and items that still require physical validation.

## Reference projects and what MiniCZ1 uses them for

The following is the source-selection record for MiniCZ1. “Used” means a behavior or implementation detail was inspected and either ported, cross-checked or explicitly rejected; it does not mean firmware images or factory banks were copied.

| FM-1 firmware / source | Relationship and inspected material | MiniCZ1 use | Independence / status |
| --- | --- | --- | --- |
| [Melodee](https://github.com/keremimo/melodee) | Main native CZ implementation: `firmware/src/cz_native.c`, `cz_panel.h`, `cz_patch.h`, `eng_cz.c`, and `docs/CZ1_SYSEX.md`. | **Primary implementation reference.** Native 144-byte tone layout, six native envelopes, phase-distortion functions, logarithmic DCA response, vibrato value encoding, key-follow coefficients, editor controls, line-copy behavior and CZ SysEx workflow. | GPL-3.0 project; native uPD933 model carries Devin Acker's BSD-3-Clause attribution. Port only compatible code with notices retained. No Casio factory-tone assets copied. |
| [VintageS](https://github.com/jazzfolderPARLA/VintageS/tree/nightly) | Earlier synthesizer-focused Melodee fork. Inspected its `firmware/src/cz_native.c` and repository structure. | **Historical cross-check.** Confirms the native CZ engine's ancestry and helps distinguish synth engine behavior from Melodee's sequencer/editor integration. | Not independent of Melodee; shared engine lineage. Do not count matching behavior as a second independent confirmation. |
| [Patchwerk](https://github.com/MattKuebrich/patchwerk) | Modular FM-1 firmware. README credits its CZ module as a port of Melodee's CZ engine and MAME's uPD933 model; inspected `app/core/pw_engine.c` and CZ bank integration. | **Integration cross-check.** Useful for modular engine boundaries, patch/bank handling and understanding how the same CZ model is integrated into a modular FM-1 synth. | Derived from Melodee/MAME, not an independent synthesis model. Do not copy the generated `pw_czbank.inc` factory bank. |
| [Ravel_FM1](https://github.com/De-Pattern/Ravel_FM1) | Separate GPL-3.0 FM-1 firmware. Inspected `firmware/app/rv_synth.c`, especially its CZ line renderer, envelope/key-follow curves, ring and noise modulation. | **Independent renderer cross-check.** Used to compare DCA/DCW key-follow coefficients, DCO/DCW/DCA domains, 32-semitone noise pitch kicks every eight chip samples, and LINE 2 × LINE 1 ring multiplication. | Separate implementation built around MAME's uPD933 model. Strong cross-check of porting choices, but still shares the MAME chip model. |
| [Crazyphase CZP-1](https://www.crazyphase.com/czp-1/) | User-identified CZP-1 reference. The website/source was not successfully retrieved in this pass. | **Not yet used for code or algorithm claims.** Kept as a required research target; inspect source and license before using it. | Unverified. No claims of source inspection, no code/assets copied. |
| [MAME uPD933](https://github.com/mamedev/mame/blob/master/src/devices/sound/upd933.cpp) | Chip-level register and sample model. | **Underlying chip reference** for waveform phase functions, windows, voice pairing/order, ring, pitch modulation and mute-previous behavior. | Not an FM-1 firmware; BSD-3-Clause. Used to resolve ambiguities in FM-1 ports. |

### Source snapshot identifiers

The source review recorded these upstream revisions so the comparison can be repeated:

- Melodee `main`: `73b54d4946c945a17b28bd99462dbaa07afecca2`.
- VintageS `nightly`: `816cc5b9c956725396758133a297c36b27c086fd`.
- Patchwerk `main`: `3e55960d83cf45ad0c3956d0803e6a715c5e8699`.
- Ravel_FM1 `main`: `62626d9dcf279014827601eaf54f19a744738cf7`.
- MAME uPD933 `master`: source was inspected through the live `src/devices/sound/upd933.cpp` file; pin a commit before any future code import.

### Concrete MiniCZ1 ports from these references

- Melodee `cz_panel.h`: ported the human 0–99 vibrato delay/rate/depth to 16-bit machine-value mapping in `CZ1VibratoValueCodec`; editor now edits the panel byte and paired machine value together.
- Melodee CZ editor tools: ported native 57-byte LINE 1 ↔ LINE 2 copy actions, preserving LINE 1 global modulation/output bits on reverse copy.
- Melodee `cz_native_note_on`: preserved per-line DC-removal state when retriggering an already-active voice.
- Melodee `cz_panel.h` plus Ravel `rv_synth.c`: ported the native DCA exponential and DCW linear key-follow curves into `CZ1KeyFollowCodec`. MiniCZ1 now uses the coefficient bytes (tone offsets +3 and +5 within each 57-byte line block), not the panel selectors, in the DSP path. DCA uses `2^((coefficient/95) * ((note-60)/12))`; DCW uses `clamp(1 - (coefficient/255) * ((note-36)/48), 0, 1)`. Regression vectors check center, octave-up/down and upper DCW cutoff behavior.
- Ravel `rv_synth.c` and MAME `upd933.cpp`: used as a cross-check for the 0/+32-semitone noise pitch behavior, eight-chip-sample latch cadence, and paired-line ring path.
- Patchwerk: used for architecture and integration review only; its CZ renderer is derived from Melodee/MAME.
- VintageS: used for lineage/history review only; its CZ renderer is from the same Melodee-derived source family.
- Crazyphase CZP-1: still outstanding source/license review.

## Findings from Melodee's native CZ implementation and Patchwerk's port

Patchwerk's README explicitly states that its CZ module ports Melodee's CZ engine and MAME's uPD933 model. It therefore provides a useful second integration of the same underlying model, but should not be counted as an independent confirmation of the synthesis equations. VintageS contains the same native CZ source family as Melodee; its `cz_native.c` has the same uPD933-derived structure and BSD-3-Clause provenance. This makes VintageS valuable for historical comparison, not an independent algorithmic implementation.



The inspected Melodee source makes several important architectural distinctions:

1. **Native tone data is retained.** Its CZ patch structure stores 144 bytes: 128 synthesis/control bytes plus the 16-byte LCD name. The code does not convert the tone into generic ADSR or generic synth parameters.
2. **Two lines are independent.** Each line has separate DCO, DCW and DCA envelope state and independent phase/DC state. Line selection and combination are part of the tone's native semantics.
3. **Envelope domains differ.** DCO is pitch-oriented (semitone domain), DCW uses phase-distortion units, and DCA uses a 0–127 amplitude domain. Treating all three as a common normalized envelope is incorrect.
4. **The oscillator is a phase-distortion model, not eight unrelated oscillator shapes.** The source evaluates native phase functions, phase windows and the carrier continuously. This is the key replacement for MiniCZ1's current analytical waveform approximations.
5. **The amplitude path is nonlinear.** Melodee uses a logarithmic amplitude table/law rather than a linear gain mapping.
6. **Rate and target decoding are parameter-specific.** The implementation decodes the native rate and level bytes per envelope type and applies key-follow, velocity response, detune and vibrato separately.
7. **Key-follow selectors and coefficients are separate native fields.** The tone stores the panel selectors and their corresponding coefficients in separate bytes. MiniCZ1 previously used the selector values as if they were DSP coefficients. It now uses the native DCA coefficient with the exponential rate curve and the native DCW coefficient with the linear attenuation curve, as cross-checked against Melodee and Ravel. Regression vectors cover the center key and octave offsets.
8. **Vibrato editor values are not raw machine values.** Melodee's `cz_panel.h` maps the three 0–99 panel values (delay, rate, depth) to distinct 16-bit machine fields; MiniCZ1 now ports this mapping in `CZ1VibratoValueCodec`, displays the stored panel byte, and updates the paired 16-bit field only when edited. Exhaustive 0–99 round-trip tests and the published RATE 50 (`0x09E0`) and DEPTH 99 (`0x0300`) vectors guard the mapping.
9. **SysEx is a first-class compatibility requirement.** The Melodee notes describe native 144-byte tones, 128-byte legacy tone handling, and separate transfer commands. We must implement and test the Casio wire format independently rather than infer it from preset UI behavior.

Ravel_FM1's separate CZ renderer provides a useful cross-check of the two undocumented modulation paths: it applies the ring product to LINE 2 using LINE 1 as the carrier, and its noise mode periodically changes LINE 2's phase increment by approximately 6.3496× (32 semitones), with a chip-rate latch cadence. This agrees with the MAME uPD933 model's 0-or-32-semitone noise pitch modulation and paired-line ring path. MiniCZ1 retains the uPD933 eight-sample latch model rather than copying Ravel's higher-level voice abstraction. The noise sequence remains deterministic per voice for reproducible tests; the original chip's global random stream is not reproduced.

Melodee's `cz_native_note_on` also preserves each line's DC-removal state when a sounding voice is retriggered. MiniCZ1 now follows that behavior while resetting the native envelopes and oscillator phases, reducing retrigger discontinuities without changing the tone data.

These findings are based on the source files and documentation listed below. They are a strong implementation reference, but they do not by themselves prove analog/audio parity with a physical CZ-1. MiniCZ1 has also ported the native panel-value conversion for vibrato delay/rate/depth and the line-copy workflow from Melodee's CZ editor, with tests to ensure that the global modulation/output bits are not overwritten by a LINE 2 → LINE 1 copy.

### Native line and paired-wave routing

MiniCZ1 interprets the low two bits of tone byte 0 as four line configurations: 0 = LINE 1 only, 1 = LINE 2 only, 2 = LINE 1 duplicated as LINE 1+1', and 3 = independent LINE 1 + LINE 2. Each physical line has a 16-bit waveform/window word (tone bytes 14–15 for LINE 1 and 71–72 for LINE 2). Each word contains two waveform selectors, a second-wave enable bit and a window selector. The modulation selector and special-output bit are consumed from the LINE 1 word; the LINE 2 word has no modulation controls. Both waveform selectors and second-wave enables are now applied by the voice renderer. This field interpretation is regression-tested but still requires confirmation against CZ-1 hardware and known-good native tone captures.

## Recommended MiniCZ1 engine design

Replace the prototype in deliberate stages:

- `CZ1Tone`: lossless native tone representation, including the 16-byte name; validated decode/encode functions.
- `CZ1LineParameters`: independent DCO/DCW/DCA settings and their native eight-stage envelope definitions for each line.
- `CZ1Envelope`: rate/target decoding that preserves the distinct DCO, DCW and DCA units, sustain marker and END behavior.
- `CZ1PhaseDistortionOscillator`: carrier phase mapping and waveform/window behavior based on the uPD933 model, with anti-aliasing and interpolation explicitly tested.
- `CZ1Amplitude`: nonlinear DCA conversion and velocity/level handling.
- `CZ1Voice`: two line states, line mode, detune, vibrato, key follow, velocity and note lifecycle.
- `CZ1SysEx`: parser/encoder, message validation, transfer sequencing and round-trip tests.
- `CZ1PerformanceMode`: Normal, Tone Mix and Key Split above the voice engine, not embedded in oscillator code.

Keep the host DSP independent of Circle. Preserve a documented boundary between chip-model behavior, measured hardware corrections and output-stage effects.

## Licensing and asset policy

The inspected Melodee repository identifies its overall code as GPL-3.0-only and identifies `firmware/src/cz_native.c` as an adaptation of Devin Acker's MAME uPD933 model under BSD-3-Clause. MiniCZ1 is GPL-3.0-only, so a properly attributed BSD-3-Clause port can be compatible, but any copied code must retain its original copyright and licence notices and the BSD licence text must be included.

Do not copy Melodee's factory-tone data into MiniCZ1: its own asset documentation explicitly says the 64 CZ-1 tones remain Casio's and that no licence is granted by Melodee. Do not copy assets merely because the surrounding firmware is GPL. Prefer user-supplied tone dumps or legally redistributable test fixtures.

Patchwerk and other projects must be audited file-by-file before code reuse. A firmware's headline licence does not automatically cover bundled third-party code, sound banks, fonts or SDK files.

## Source files inspected

- Melodee `firmware/src/eng_cz.c`: native CZ engine integration, factory preset selection and SysEx receive path.
- Melodee `firmware/src/cz_panel.h`: panel-to-machine conversion tables for vibrato, envelope parameters and key-follow coefficient encoding.
- VintageS `firmware/src/cz_native.c`: historical copy of the Melodee-derived native CZ engine.
- Patchwerk `app/core/pw_engine.c` and README: modular CZ engine integration; README documents the Melodee/MAME derivation.
- Ravel_FM1 `firmware/app/rv_synth.c`: independent FM-1 CZ line renderer and key-follow/noise/ring behavior.
- Melodee `firmware/src/cz_native.c`: phase functions, envelope rate/target law, DCA conversion, key follow, velocity, detune and vibrato.
- Melodee `firmware/src/cz_patch.h`: native patch layout and validation constraints.
- Melodee `docs/CZ1_SYSEX.md`: native tone transfer and compatibility documentation.
- Melodee `assets/cz1-factory/README.md`: provenance and rights status of factory tone data.
- Melodee `LICENSING.md`: GPL-3.0-only project licence and BSD-3-Clause uPD933 attribution.

## Upstream links

- [Melodee source: native CZ renderer](https://github.com/keremimo/melodee/blob/main/firmware/src/cz_native.c)
- [Melodee source: CZ patch format](https://github.com/keremimo/melodee/blob/main/firmware/src/cz_patch.h)
- [Melodee source: CZ engine integration](https://github.com/keremimo/melodee/blob/main/firmware/src/eng_cz.c)
- [Melodee CZ-1 SysEx notes](https://github.com/keremimo/melodee/blob/main/docs/CZ1_SYSEX.md)
- [MAME uPD933 device model](https://github.com/mamedev/mame/blob/master/src/devices/sound/upd933.cpp)
- [Casio CZ-1 SysEx specification](https://cz.brusi.com/CASIO-CZ-1-SYSTEM-EXCLUSIVE-SYSEX.pdf)
- [Casio CZ-1 owner's manual](https://manuals.fdiskc.com/tree/Casio/Casio%20CZ-1%20Owners%20Manual.pdf)
- [Hardware investigation: CZ-1 waveform/window combinations](https://www.kasploosh.com/cz/11800-spelunking/)

## Undocumented CZ-1 capabilities documented by Kasploosh

The Kasploosh CZ-1 investigations are a separate empirical reference alongside the native Melodee/uPD933 implementation. They are important because they distinguish front-panel restrictions from what the CZ-1 accepts through SysEx. These observations come from bit-level editing and audio tests on a CZ-1, not from a complete official Casio specification. Preserve them in the data model, but validate audible behavior against hardware or trusted captures before claiming exact emulation.

### Eight raw waveform codes

The 3-bit waveform field identifies eight raw waveforms:

| Code | Name | Access |
| --- | --- | --- |
| 000 | Saw | Front panel |
| 001 | Square | Front panel |
| 010 | Pulse | Front panel |
| 011 | Null | SysEx only |
| 100 | Sine-Pulse | Front panel |
| 101 | Saw-Pulse | Front panel |
| 110 | Multi-Sine | SysEx only |
| 111 | Pulse2 | SysEx only |

The author reports Null as mostly silent apart from a transient-like attack, Multi-Sine as roughly fifteen small sine oscillations per fundamental period, and Pulse2 as two pulses per fundamental period. These are empirical descriptions; do not implement them as guessed analytic equations. Derive sample shapes from the uPD933 model and corroborate against the published waveform plots/audio or hardware captures.

### Window is a distinct per-cycle amplitude function

A separate 3-bit field selects a window applied to each oscillator cycle:

| Code | Window |
| --- | --- |
| 000 | None |
| 001 | Saw |
| 010 | Triangle |
| 011 | Trapezoid |
| 100 | Pulse |
| 101 | DoubleSaw |
| 110 | DoubleSaw (alias) |
| 111 | DoubleSaw (alias) |

The window applies to all raw waveforms, not only Multi-Sine. This is a separate DSP stage from the waveform phase function and must remain independently selectable. Do not collapse window and waveform into a single enum or hard-coded waveform table.

### All combinations are SysEx-accessible

SysEx permits every first-wave, second-wave and window combination: 8 × 8 × 8 = 512 parameter combinations. Many are redundant or reverse-equivalent; the author identified approximately 216 unique results. This is a count of distinct observed waveform outcomes, not a promise that all 512 parameter tuples produce unique output.

MiniCZ1 must preserve all raw 3-bit codes, allow every combination in the internal tone model, keep front-panel restrictions as optional UI filters, avoid normalizing unknown/redundant codes during load/save, and include exhaustive 512-combination offline render tests.

### Undocumented modulation values

The 3-bit modulation field is reported to encode:

| Code | Observed behavior |
| --- | --- |
| 000 | No modulation |
| 001 | No modulation (alias) |
| 010 | Ring Modulation 2 |
| 011 | Noise Modulation 1 |
| 100 | Ring Modulation 1 |
| 101 | Ring Modulation 1 (alias) |
| 110 | Ring Modulation 3 |
| 111 | Noise Modulation 2 |

A separate mode bit is also identified:
- Normal mode mixes modulated and unmodulated output.
- Special mode mutes LINE 1 and outputs only the modulation product (LINE 1' or LINE 2').

The source reports that LINE 2 does not carry its own modulation field. These behaviors must be represented explicitly, not approximated as generic ring modulation. Exact signal topology and noise source characteristics require validation against the reference implementation and original hardware.

### SysEx packing and observed byte offsets

Casio packing splits each 8-bit data byte into two 4-bit nibbles, zero-pads each nibble into a 7-bit-safe byte, and transmits the low nibble first. For example, logical byte 0xA4 is sent as 0x04 0x0A. A codec must be tested with known vectors and reject malformed/non-7-bit-safe payload bytes.

For the documented CZ-1 TIMBRE DATA message, the article reports a 296-byte message including F0 and F7. The four-byte packed waveform/window/modulation field for LINE 1 is at absolute message offsets 35–38; LINE 2's waveform/window field is at offsets 149–152 and has no modulation bits. The article contrasts this with the 264-byte CZ-101-family message. These offsets must be verified against official format documentation and actual captures before mutating a live tone.

### Envelope representation: human values versus machine values

The envelope investigation distinguishes displayed/programmer-facing values (0–99) from machine values encoded in SysEx. Casio uses translation functions between human and machine values. MiniCZ1 must preserve raw machine data and provide a separately tested conversion layer for UI values. Do not assume a SysEx envelope byte is a direct 0–99 or 0–127 value.

CZ envelopes are eight-stage, independently configurable DCO, DCW and DCA envelopes. Stages can rise or fall in arbitrary order, sustain may be placed at different points, and the envelope may terminate before all eight stages. A generic linear eight-point envelope is insufficient without correct machine-rate/level decoding.

The "above 99" claim is nuanced, not simply true or false. The envelope machine values are 7-bit (0–127), but the human ranges differ by envelope field. In the published conversion tables, four of the six envelope field classes map human 99 to machine 127; two have extended human ranges: DCO pitch level reaches 123, and DCA amp rate reaches 106. Therefore MiniCZ1 must implement the per-field conversions rather than clamp every displayed value to 99 or expose 0–127 indiscriminately.

The accompanying Kasploosh PDF gives integer-only mappings, including:
- DCO pitch rate: machine = (human × 127) / 99.
- DCW wave rate: machine = ((human × 119) / 99) + 8.
- DCA amp rate: machine = (human × 119) / 99.
- DCO pitch level: machine = human for values up to 63, otherwise human + 4 (human range extends to 123).
- DCW wave level: machine = (human × 127) / 99.
- DCA amp level: machine = 0 for human 0, otherwise human + 28.

Inverse mappings have endpoint special cases and integer rounding rules; use the PDF's exact equations/tables, not algebraically reversed approximations. Store the raw 7-bit machine values losslessly and test every supported human value in both directions. These equations are an independently reconstructed/experimentally checked interpretation of the Casio SysEx documentation, so retain provenance and compare against original-device dumps before declaring complete compatibility.

MiniCZ1 now implements these six conversion classes in `CZ1EnvelopeValueCodec`: DCO rate, DCW rate, DCA rate, DCO level, DCW level and DCA level. The editor retains the sustain marker in the high bit while converting the seven-bit level field, and exposes DCA rate up to human 106 and DCO level up to human 123. Host regression tests round-trip every supported human value through machine encoding and decoding. The equations and endpoint rules are transcribed from the [Kasploosh Casio CZ MIDI Specification — Envelope Data](https://media.kasploosh.com/pdf/cz/13466-envelopes/Casio_CZ_MIDI_Specification-Envelope_Data.pdf), pages 2–7; the source explicitly states integer-only arithmetic and provides matching conversion tables.

### CZ-1-specific product features

The CZ-1 reference page lists velocity, aftertouch, pitch/modulation wheels, stereo chorus, 64 user tones and 64 operation memories. These belong in MIDI/performance, storage and effects layers. The CZ-1 has no factory tone bank in the same sense as several earlier CZ models; do not invent a factory preset set.

## Implementation consequences and test plan

1. Replace the current waveform enum with lossless raw 3-bit waveform and window fields plus named decode helpers.
2. Implement a separate window stage after raw phase-distortion waveform generation.
3. Add the full modulation decoder, including aliases, three ring modes, two noise modes and special product-only output.
4. Implement nibble packing/unpacking and exact message-length/offset validation as an independent SysEx layer.
5. Preserve raw envelope machine values alongside converted editor values; test conversion in both directions.
6. Add exhaustive tests over all 512 waveform1/waveform2/window combinations and all eight modulation codes.
7. Add a tone editor mode exposing hidden SysEx-only values while retaining a safe front-panel-compatible mode.
8. Add a CZ-1 performance layer for velocity, aftertouch, pitch/modulation wheels, stereo chorus, user tone memory and operation memory.
9. Tag empirical observations with source and confidence; physical CZ-1 A/B validation remains necessary.

## Additional Kasploosh sources

- [CZ collector index](https://www.kasploosh.com/cz/)
- [CZ-1 Spelunking overview](https://www.kasploosh.com/cz/11800-spelunking/)
- [Which bits? — packed data, raw waveform/window/modulation codes and SysEx offsets](https://www.kasploosh.com/cz/11800-spelunking/1-which_bits/)
- [Basic waveforms](https://www.kasploosh.com/cz/11800-spelunking/2-basic_waves/)
- [Combination waves](https://www.kasploosh.com/cz/11800-spelunking/3-combo_waves/)
- [Window function explained](https://www.kasploosh.com/cz/11800-spelunking/4-window/)
- [Window applied to single waves](https://www.kasploosh.com/cz/11800-spelunking/5-window-single/)
- [Window applied to combination waves](https://www.kasploosh.com/cz/11800-spelunking/6-window-combo/)
- [Unique wave/window combinations](https://www.kasploosh.com/cz/11800-spelunking/7-window-unique/)
- [Undocumented modulation types](https://www.kasploosh.com/cz/11800-spelunking/8-modulation/)
- [CZ envelope overview](https://www.kasploosh.com/cz/13466-envelopes/1-cz_envelopes/)
- [Envelope machine values](https://www.kasploosh.com/cz/13466-envelopes/2-machine_values/)
- [Envelope value myth and conversion analysis](https://www.kasploosh.com/cz/13466-envelopes/3-the_myth/)
- [Detailed envelope machine/human conversion tables and integer equations (PDF)](https://media.kasploosh.com/pdf/cz/13466-envelopes/Casio_CZ_MIDI_Specification-Envelope_Data.pdf)
- [CZ-1 feature overview](https://www.kasploosh.com/cz/cz_basics/)
- [CZ SysEx transfer instructions](https://www.kasploosh.com/cz/13549-how_to_transfer_sysex/)


### Hidden waveform/window/modulation control word: executable model

The raw 16-bit control word is now represented by `CZ1WaveConfig` in
`include/minicz/cz1_tone.h`. It decodes the fields MSB-first without discarding
raw codes or the two reserved low bits:

| Bits | Field | Values |
|---|---|---|
| 15..13 | Line 1 waveform | 0 Saw, 1 Square, 2 Pulse, 3 Null, 4 Sine-Pulse, 5 Saw-Pulse, 6 Multi-Sine, 7 Pulse2 |
| 12..10 | Line 2 waveform | Same eight raw codes |
| 9 | Line 2 enabled | 0 no, 1 yes |
| 8..6 | Window | 0 None, 1 Saw, 2 Triangle, 3 Trapezoid, 4 Pulse, 5..7 DoubleSaw aliases |
| 5..3 | Modulation | 0..1 None aliases, 2 Ring 2, 3 Noise 1, 4..5 Ring 1 aliases, 6 Ring 3, 7 Noise 2 |
| 2 | Output mode | 0 normal mix, 1 special modulation-only output / line 1 mute |
| 1..0 | Reserved | Preserved verbatim |

The published Kasploosh example `0x8B60` is now a regression test: Sine-Pulse,
Pulse, second line enabled, DoubleSaw window, Ring 1, normal output. A companion
test toggles the special output bit. Alias codes remain distinguishable in the
decoded enum, even where their audible result is reported identical.

This is a control-word decoder only. The current prototype oscillator does not
yet implement these hidden waveforms, windows or modulation modes. The next DSP
milestone must make the native renderer consume this structure, including Null,
Multi-Sine, Pulse2, noise variants and modulation-only output, rather than
mapping these codes onto the eight prototype oscillator shapes.


## Native uPD933 phase-transfer stage now implemented

MiniCZ1 now has a standalone host-testable phase-distortion oscillator in
`include/minicz/cz1_pd.h` and `src/engine/cz1_pd.cpp`. It follows the
integer phase-transfer and independent window stages documented in Devin
Acker's MAME uPD933 model, with a precomputed cosine table so the per-sample
path does not call trigonometric functions.

The implementation preserves all eight raw waveform codes, all eight window
codes (including the three DoubleSaw aliases), DCW pivot behavior, and the
alternating two-wave selection. A host regression iterates all 8 × 8 × 8
waveform1/waveform2/window combinations. This is the oscillator transfer
stage only: DCO/DCW/DCA envelope timing, chip modulation topology, nonlinear
amplitude integration, voice lifecycle and physical audio parity remain
separate tasks. Wave code 6 is named Resonance in MAME and Multi-Sine in the
Kasploosh investigation; the raw code is retained so the label discrepancy
does not affect SysEx compatibility.

The source carries BSD-3-Clause attribution for the uPD933-derived behavior
in `LICENSES/BSD-3-Clause-uPD933.txt`; the overall MiniCZ1 project remains
GPL-3.0-only.
