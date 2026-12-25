# CZ-1 compatibility research checklist

The CZ-1 is a Phase Distortion synthesizer; it is not an FM instrument. Compatibility must be based on the CZ-1 itself, not inferred from Yamaha DX-family behavior.

Before implementing a wire format or parameter conversion, collect and cross-check:
- CZ-1 owner's manual and MIDI implementation chart.
- CZ-1 service manual and voice parameter tables.
- Known-good CZ-1 voice dumps captured from hardware.
- Independent decoders/librarians, with their source licenses reviewed.
- Real-hardware tests for dump request, single voice transfer and bank transfer.

Record each verified SysEx message with its source, length, checksum rule, device-ID behavior and a test fixture. Never guess proprietary parameter offsets or checksum rules.

## Implemented tone-dump subset

CZ1SysEx::parseToneDump currently accepts complete, already-framed Casio tone data messages:

- F0 44 00 00 7n 30 <256|288 nibble bytes> F7 (legacy 128-byte or native 144-byte payload).
- F0 44 00 00 7n 20 60 <256 nibble bytes> F7 (legacy 128-byte transfer response).
- F0 44 00 00 7n 21 60 <288 nibble bytes> F7 (native 144-byte transfer response).

The parser validates manufacturer/model prefix, command, exact frame length, framing bytes and every 4-bit payload byte. Casio's low nibble is decoded first. It preserves the decoded bytes; a legacy 128-byte tone receives a space-filled 16-byte name area, but CZ-1-specific defaulting/conversion is intentionally not applied yet.

This is a complete-frame parser only. It does not yet assemble byte streams, strip interleaved MIDI realtime bytes, perform request/acknowledgement handshakes, transmit dumps, or import/export banks. Those are separate implementation tasks. No checksum is used for these documented tone frames.

## MIDI controller subset

The Circle DIN input currently handles note on/off, polyphonic key pressure (0xA0), channel pressure (0xD0), pitch bend (configurable 0–12 semitones, default ±3), CC1, CC7, CC11, CC64, CC120, CC121 and CC123. CC1 scales the patch-programmed native vibrato depth from its base value at wheel zero to twice that depth at wheel maximum; it does not invent a vibrato LFO when the patch has no programmed vibrato rate/depth. Channel and poly pressure update active voices; `AfterTouchModDepth` (0–99, default 50) adds pressure-scaled vibrato depth and `AfterTouchAmpRange` (0–15, default 0) increases amplitude by up to the configured range. The amplitude path is a proportional digital approximation and still needs physical CZ-1 calibration. CC7 and CC11 independently attenuate the output. CC64 defers note-off independently for each active voice while pressed, then releases deferred notes on pedal-up. In Key Split mode, `LowerSustainEnabled` and `UpperSustainEnabled` independently decide whether the pedal holds each zone. `PitchBendRange` sets the bend span from 0 to 12 semitones; the CZ-1's documented default is ±3. CC121 resets sustain, pitch bend, modulation wheel, aftertouch, volume and expression. This mapping is an implementation choice pending confirmation against the CZ-1 MIDI implementation chart and physical-device testing.

## Initial compatibility target

1. MIDI note on/off, pitch bend and channel selection.
2. CZ-1 identity and voice dump exchange.
3. Single-voice editing and transfer.
4. Bank management and bulk transfer.
5. Per-engine chorus routing, remaining performance-mode effect semantics, and physical validation of aftertouch and Tone 2 fine tuning.

The current repository contains no fabricated CZ SysEx implementation. The implemented subset above is grounded in the Melodee CZ-1 format notes and its receive/import code; it still needs independent captures and hardware validation.


## User tone bank storage

MiniCZ1 maintains 64 program slots and persists them on the Circle target as `minicz1.bank` in the SD-card root. The version-2 (`MCZB`) format includes the selected program, a validity flag for each slot, all 144 raw bytes for each occupied slot, and a trailing CRC32. Version-1 banks remain readable and default the selected program to zero. Writes go through `minicz1.bank.tmp`; a valid previous primary is rotated to `minicz1.bank.bak`. Startup checks the primary first, then a CRC-valid temporary image left by an interrupted save, then the backup. The save path preserves a known-good backup when the primary is missing or corrupt. `ToneBankEnabled=0` disables automatic load/save. This is MiniCZ1's own storage format, not a Casio CZ-1 disk/bank image or a claim of CZ operation-memory compatibility.


## Native CZ modulation modes

The 16-bit native wave-control word stores independent modulation controls in bits 5..2. MiniCZ1 follows the uPD933 register-write and render ordering in MAME `src/devices/sound/upd933.cpp`, cross-checked against the CZ renderer in Ravel_FM1 (`firmware/app/rv_synth.c`). Crucially, the modulation bits in the line-A waveform word configure the paired line-B voice; they are not effects applied to line A itself:

| Raw selector | uPD933 behavior | MiniCZ1 status |
|---:|---|---|
| 0–1 | No pitch modulation; aliases | Implemented as normal two-line output |
| 2 | Pitch modulation from preceding line sample | Applied to paired line B, latched every 8 chip samples; pitch scale is an approximation |
| 3 | Noise pitch modulation: 0 or +32 semitones, latched every 8 chip samples | Applied to paired line B using 40 kHz chip-clock accumulator |
| 4–5 | Ring enable; selector 5 is an alias | Multiplies paired line B by preceding line A; A remains in the pair sum unless output bit 2 is set |
| 6 | Ring plus preceding-line pitch modulation | Both effects applied to paired line B; pitch scale is approximate |
| 7 | Ring plus noise pitch modulation | Both effects applied to paired line B |

The noise latch is advanced against the uPD933's 40 kHz internal sample clock (4.48 MHz / 112 clocks), not the host audio sample rate, and updates every eight chip samples. The pseudo-random source is deterministic per note for repeatable host tests; the original chip's random sequence is not reproduced. Ring multiplies line B by line A and then contributes to the normal pair sum. Output bit 2 subtracts the preceding line from that sum, leaving line B alone, or only the ring product when ring is enabled. The line-B pitch modulation conversion is still an approximation of MAME's signed 7.9-semitone accumulator. Global chip-wide random sequencing, exact gain staging, and physical CZ-1 comparison remain outstanding.


## Pitch-dependent DCW limit

The phase-distortion renderer now applies the uPD933 pitch-dependent DCW ceiling from MAME's `update_pitch_step()`: `dcw_limit = 0x400 - min(0x400, pitch_step >> (PITCH_SHIFT - 2))`. Using the 40 kHz chip phase clock, this is approximately `1024 - frequency_hz * 0.2048`. Regression tests verify the clamp at 442 Hz and the zero-DCW boundary at 5 kHz. This is the digital phase-window limit; analog output filtering and high-note alias behavior still require hardware comparison.


## CZ-1 operation-memory record layout

The CZ-1 MIDI specification defines a 20-byte logical operation-memory record, transmitted as 4-bit MIDI data, with NORMAL, TONE MIX and KEY SPLIT layouts. The portable `CZ1OperationMemory` preserves those 20 bytes and validates the documented mode, bend range, aftertouch ranges, program-number fields, levels and split-point range. `CZ1OperationMemoryBank` wraps 64 records in MiniCZ1's own `MCZO` version-1 CRC-protected SD format; this wrapper is not a Casio wire format. Circle startup can capture the current INI configuration into an empty/selected slot or recall a selected stored slot. The 20-byte operation-memory record model and local CRC-protected bank are implemented, but native operation-memory SysEx data framing is not yet implemented. The 0x31 marker appears in request/handshake traffic and must not be treated as a verified 20-byte payload command. The SEND/RECEIVE REQUEST 3 state machine, bulk 64-slot transfer, full effect-bit interpretation, cartridge-bank mapping and front-panel operation editor are still pending.


MiniCZ1 can optionally map MIDI Program Change values 65–128 to operation-memory slots 1–64 (`OperationMemoryProgramChange=1`). Values 1–64 continue to select tone slots. This is a convenience extension for the Pi runtime, not a claim about the CZ-1's native Program Change semantics; the selected operation slot is configured persistently with `OperationMemorySlot`.


The operation-memory reader now interprets the documented Tone Mix Tone 2 octave/note field (signed semitone offsets over the 0..47 range) and the Key Split LOWER/UPPER octave-shift codes (0, 0x81, 0x82 = 0, -12, -24 semitones). The Tone Mix fine field's 0..60 value is decoded from its 7-bit MIDI representation; MiniCZ1 currently treats 30 as the neutral center and each step as one cent. That centering/scaling remains provisional pending a known CZ-1 operation dump or hardware comparison. The operation-record validator checks the mode-flag bytes, program ranges, levels, split point, fine encoding, coarse pitch range and octave-shift codes against the published format.


The stereo renderer now has independent chorus delay/LFO state for the two performance engines. Tone Mix uses the two chorus-enable bits in its effect byte; Key Split uses the LOWER and UPPER effect bytes independently. If no operation-memory flags are loaded, the INI `ChorusEnabled` setting applies to both engines. The algorithm is still a software stereo approximation and is not claimed to reproduce the CZ-1's analog chorus circuit.
