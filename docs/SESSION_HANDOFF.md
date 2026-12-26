# MiniCZ1 session hand-off

**Checkpoint date:** 2026-12-26  
**Repository:** [BobanSpasic/MiniCZ1](https://github.com/BobanSpasic/MiniCZ1)  
**Branch:** `main`  
**Code baseline at checkpoint:** `609fdd8fba6280631db5ad98d662d158100d798d`  
**Project state:** active prototype; not release-ready and not yet validated against a physical CZ-1.

This file records where development should resume. It is a checkpoint, not a claim that the outstanding work below has been completed.

## Project requirements to preserve

- Keep MiniCZ1 as its own project, based on Circle/MiniDexed-style Raspberry Pi 4 bare-metal hardware support.
- Preserve MiniDexed-style SD-card deployment and hardware configuration through INI files.
- INI files are for hardware/platform, audio, MIDI transport, storage and control-surface configuration only. Do **not** put tone, synthesis or performance parameters in INI. Those belong in native tone/operation-memory data loaded from files/SysEx or edited in the UI.
- The user's actual first display target is an HD44780 character LCD with an I2C backpack and rotary encoder. Keep the MiniDexed-style configuration model and do not regress existing display support.
- Use the SD-card `voices/` directory for external CZ tone-bank `.syx` files; the browser/import path is already present.
- Keep MiniCZ1 separate from the CZ-Vault archive/research repository. **CZ-Vault is a separate reference-data repository, not a MiniCZ1 submodule or a place to merge MiniCZ1 source code.**

## CZ-Vault as the SysEx compatibility test corpus

The files stored in the separate **CZ-Vault** repository are intended to be used as the reference test corpus for validating SysEx compatibility across **all three different CZ SysEx formats**.

When resuming SysEx work:

- Inspect and inventory the relevant CZ-Vault files first; preserve their original bytes and provenance.
- Identify and document which files/examples represent each of the three formats. The exact names/definitions of the three formats have not yet been specified in this hand-off; establish them from the archived files and their metadata rather than guessing.
- Build format-specific parser/decoder tests using representative real files from CZ-Vault, including valid examples and malformed/truncated cases where available.
- Add encoder/decoder round-trip tests and byte-for-byte comparisons where the format and source data make that comparison meaningful.
- Test cross-format conversion only where the mapping is understood; record any lossy or unsupported fields explicitly.
- Keep the test corpus in CZ-Vault and link/reference the selected fixtures from MiniCZ1 documentation or tests as appropriate. Do not silently copy copyrighted or otherwise restricted material into MiniCZ1; review permissions/licensing and use a documented fixture strategy (for example, user-provided test data kept external, or small permitted synthetic/derived test vectors).

This requirement applies to tone dumps and operation-memory/transfer data as relevant to each format. Do not assume that support for the existing direct `0x30` and slot-addressed `0x20/0x21` tone frames proves compatibility with all three formats.

## Verified repository state at this checkpoint

The latest `main` commit observed before this hand-off was `609fdd8fba6280631db5ad98d662d158100d798d` (`Document Circle filesystem reference for voice browser`). The repository tree includes the Circle Pi 4 runtime, pinned `circle-stdlib` submodule, host CMake tests/tools, documentation, and `voices/.gitkeep`.

The README and roadmap describe the following implemented prototype areas:

- Portable C++17 host engine and regression-test harness; Circle Raspberry Pi 4 cross-build workflow.
- Lossless 144-byte CZ tone container, Casio low-nibble-first codec, validation, direct `0x30` tone dump and slot-addressed `0x20/0x21` tone frame parsing/encoding.
- Concatenated direct `0x30` tone-bank import/export and host-side tone-bank librarian.
- Prototype uPD933/Phase Distortion paired-line renderer, waveform/window paths, envelope and modulation controls, and a 16-voice target implementation. Several mappings/scales remain provisional and require hardware calibration.
- Normal, Tone Mix and Key Split operation modes and a partial HD44780/encoder performance and tone editor.
- 64-slot tone bank and 64-slot operation-memory storage. The operation-memory model stores native 20-byte records and has a 40-byte low-nibble-first payload codec; its MiniCZ1 on-card bank is a separate CRC-protected container.
- Circle runtime support for audio output paths, DIN/USB MIDI paths, SD storage, and MiniDexed-style `minidexed.ini` base plus optional `minicz1.ini` hardware override.
- SD-card `voices/` scanning and an editor page to browse and load concatenated CZ tone-bank files.

For exact current feature descriptions and build instructions, see `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, and `docs/VALIDATION.md`.

## Immediate protocol gap: operation-memory SysEx

The current public parser in `include/minicz/cz1_sysex.h` is explicitly a **tone-frame** parser:

- Direct `0x30` tone dumps are supported.
- Slot-addressed `0x20/0x21` tone receive frames are supported individually.
- Concatenated tone-bank parsing is for direct `0x30` frames; it does not compact slot-addressed frames.
- Request/acknowledgement handshakes and interleaved MIDI stream sequencing are explicitly outside this parser.

`include/minicz/operation_memory.h` defines the 20-byte operation-memory record and its nibble codec, plus MiniCZ1's own 64-slot CRC-protected file container. This is **not** a parser/encoder for Casio's native operation-memory SysEx frame.

The README and roadmap identify the native operation-memory transfer path as unfinished. In particular, do not mistake the existing local `minicz1.ops` storage format or the decoded-record `minicz_ops` host utility for native Casio SysEx transfer support.

## Recommended next work, in order

1. **Establish the three CZ SysEx formats represented in CZ-Vault.** Inventory the archive, identify representative files for each format, record provenance and distinguish confirmed structure from assumptions. Use the corpus as the compatibility baseline throughout parser/encoder development.
2. **Establish the exact native `0x22` operation-memory frame format.** Re-check the primary Casio documentation and known-good CZ-1 captures or user-supplied SysEx files. Confirm header/model/device/channel bytes, slot/address fields, data ordering, frame length, terminator, and any checksum/validation rules. Do not infer a format from the existing 20-byte record codec alone.
3. Add separate format-aware SysEx parser/encoder APIs rather than overloading tone-only parsing. Preserve raw tone and 20-byte operation-memory data and validate all nibble-expanded bytes.
4. Add tests using independently verified CZ-Vault fixtures and known vectors for all three formats. Include malformed framing, wrong model/command, invalid nibbles, invalid slots, truncation, and round-trip checks.
5. Implement mixed tone/operation-memory import while preserving the original slot/address mapping. Do not silently compact or reorder slot-addressed records.
6. Research and implement the REQUEST 3 send/receive state machine only after the request, acknowledgement, pacing and response semantics are supported by evidence. Cover timeout, cancellation, retransmission/error handling and partial transfers.
7. Add a host-side test harness or simulator for complete 64-slot transfers, then validate with the CZ-Vault corpus and, when available, a real CZ-1.
8. Continue DSP calibration and hardware bring-up separately: Pi 4 render deadlines/underruns, audio output conditioning, MIDI DIN/USB interoperability, display/encoder validation, storage power-loss behavior, and controlled audio comparison against a physical CZ-1.

## Reference research to retain

The user asked that the following sources inform the CZ-1 analysis, with provenance documented per feature rather than treating them as interchangeable implementations:

- M-VAVE FM1 custom firmware variants: **Melodee**, **VintageS**, and **Patchwerk**. The user specifically noted that at least one contains undocumented ring/noise behavior; identify the exact firmware/source and evidence before attributing a feature.
- [Crazyphase CZP-1](https://www.crazyphase.com/czp-1/)
- [Kasploosh CZ notes](https://www.kasploosh.com/cz/)
- Existing repository source register and reference-engine analysis: `docs/REFERENCE_SOURCES.md` and `docs/REFERENCE_ENGINE_ANALYSIS.md`.

Review licenses before copying any code. The README currently notes the separate BSD-3-Clause provenance of the Melodee uPD933-derived renderer and the non-redistributable status of bundled Casio factory tones. Do not add proprietary Casio firmware, ROMs, samples or factory data.

## Validation status and cautions

- This checkpoint did **not** run a build, CTest, Circle cross-build, GitHub Actions workflow, or physical hardware test.
- CI status was not established during the checkpoint. Do not describe the current baseline as passing unless a fresh workflow/build result confirms it.
- A successful host build is not evidence of CZ-1 sound parity, SysEx interoperability, or Pi 4 hardware reliability.
- Keep the README, roadmap, compatibility notes and validation documents synchronized when implementation changes.
- Continue the existing practice of documenting uncertain/provisional DSP mappings rather than labeling them CZ-1 accurate without reference evidence and regression fixtures.

## Resume command

Start by checking out the `main` branch and reading this hand-off together with `README.md`, `docs/ROADMAP.md`, `docs/COMPATIBILITY.md`, `docs/REFERENCE_SOURCES.md`, and `docs/VALIDATION.md`. Then inspect the current SysEx and operation-memory implementation before changing code; the repository may have advanced beyond this checkpoint.
