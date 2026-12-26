# External reference sources and provenance

This register identifies external material used to guide MiniCZ1. A reference
being listed does not mean its code, firmware image, sound bank or assets were
copied. The implementation status and confidence of each source are described
in [REFERENCE_ENGINE_ANALYSIS.md](REFERENCE_ENGINE_ANALYSIS.md).

## CZ synthesis and FM-1 firmware references

- [Melodee — M-VAVE FM-1 firmware](https://github.com/keremimo/melodee) — primary
  native CZ-1 implementation reference for tone layout, envelopes, oscillator,
  key follow, vibrato, modulation, editor and SysEx workflow.
  Reviewed revision: `73b54d4946c945a17b28bd99462dbaa07afecca2`.
- [Melodee CZ-1 SysEx notes](https://github.com/swe24-phon/fm1-melodee/blob/main/docs/CZ1_SYSEX.md) —
  native tone frame notes and observed 0x20/0x21/0x30 message handling. This is
  a related Melodee-derived reference, not an independent implementation.
- [VintageS](https://github.com/jazzfolderPARLA/VintageS/tree/nightly) —
  historical synthesizer-focused Melodee fork used to inspect engine ancestry.
  Reviewed revision: `816cc5b9c956725396758133a297c36b27c086fd`.
- [Patchwerk](https://github.com/MattKuebrich/patchwerk) — modular FM-1
  integration reference; its CZ engine is credited to Melodee/MAME, so it is
  not an independent DSP confirmation. Reviewed revision:
  `3e55960d83cf45ad0c3956d0803e6a715c5e8699`.
- [Ravel_FM1](https://github.com/De-Pattern/Ravel_FM1) — separate CZ renderer
  used as a cross-check for line rendering, envelope/key-follow behavior,
  ring and noise modulation. Reviewed revision:
  `62626d9dcf279014827601eaf54f19a744738cf7`.
- [Crazyphase CZP-1](https://www.crazyphase.com/czp-1/) — user-identified
  comparison target. It has not yet been successfully inspected for source
  code or licensing; no implementation claim is based on it.

## Chip and hardware documentation

- [MAME uPD933 device model](https://github.com/mamedev/mame/blob/master/src/devices/sound/upd933.cpp) —
  chip-level phase-transfer, window and voice behavior reference. The
  uPD933-derived implementation retains the BSD-3-Clause attribution in
  `LICENSES/BSD-3-Clause-uPD933.txt`.
- [Casio CZ-1 Service Manual](https://www.bustedgear.com/images/schematics/Casio_CZ-1_ServiceManual.pdf) —
  service-level hardware architecture and music-LSI information.
- [Casio CZ-1 Service Manual mirror](https://analogpolyphonic.com/public/files/casio-cz-1-service-manual.pdf) —
  alternate copy used when cross-checking the service documentation.
- [VirtualCZ manual — requesting patches from CZ synths](https://olilarkin.co.uk/downloads/VirtualCZ%20manual.pdf) —
  independent operational reference for requesting individual patches from
  supported CZ hardware. It is not a substitute for the exact CZ-1 REQUEST 3
  byte-level protocol.
- [Kasploosh CZ research index](https://www.kasploosh.com/cz/) — empirical
  research into waveform/window combinations, undocumented modulation and
  envelope machine values. These observations remain subject to physical
  CZ-1 validation.

## Kasploosh technical pages used

- [CZ-1 spelunking overview](https://www.kasploosh.com/cz/11800-spelunking/)
- [Packed bits and SysEx offsets](https://www.kasploosh.com/cz/11800-spelunking/1-which_bits/)
- [Basic waveforms](https://www.kasploosh.com/cz/11800-spelunking/2-basic_waves/)
- [Combination waves](https://www.kasploosh.com/cz/11800-spelunking/3-combo_waves/)
- [Window function](https://www.kasploosh.com/cz/11800-spelunking/4-window/)
- [Window on single waves](https://www.kasploosh.com/cz/11800-spelunking/5-window-single/)
- [Window on combination waves](https://www.kasploosh.com/cz/11800-spelunking/6-window-combo/)
- [Unique waveform/window combinations](https://www.kasploosh.com/cz/11800-spelunking/7-window-unique/)
- [Undocumented modulation types](https://www.kasploosh.com/cz/11800-spelunking/8-modulation/)
- [CZ envelope overview](https://www.kasploosh.com/cz/13466-envelopes/1-cz_envelopes/)
- [Envelope machine values](https://www.kasploosh.com/cz/13466-envelopes/2-machine_values/)
- [Envelope conversion analysis](https://www.kasploosh.com/cz/13466-envelopes/3-the_myth/)
- [Envelope conversion specification PDF](https://media.kasploosh.com/pdf/cz/13466-envelopes/Casio_CZ_MIDI_Specification-Envelope_Data.pdf)
- [CZ-1 feature overview](https://www.kasploosh.com/cz/cz_basics/)
- [CZ SysEx transfer instructions](https://www.kasploosh.com/cz/13549-how_to_transfer_sysex/)

## Platform and build references

- [Circle filesystem documentation](https://circle-rpi.readthedocs.io/en/50.0/subsystems/filesystems.html) — documents Circle's FAT filesystem variants and FatFs directory support. MiniCZ1 uses the standard Newlib directory iteration interface for the `voices/` browser.

- [Circle bare-metal framework](https://github.com/rsta2/circle) — Raspberry Pi
  bare-metal runtime and device drivers.
- [MiniDexed](https://github.com/probonopd/MiniDexed) — hardware/runtime
  configuration precedent for the Pi instrument platform and INI conventions.
  MiniCZ1 is an independent project and does not copy MiniDexed's synth engine.

## Licensing and asset handling

- MiniCZ1 is licensed under GPL-3.0-only.
- The uPD933-derived code carries its separately documented BSD-3-Clause
  attribution. Keep the notice with any redistributed derivative.
- Review the exact license of every upstream source before copying code.
  Similar behavior or public availability is not a license grant.
- Do not copy Casio factory tone dumps, proprietary firmware, ROMs or other
  factory assets into MiniCZ1 without explicit permission. The Melodee
  repository's factory-tone data has separate rights notices.
- Preserve source revision identifiers when updating a port or rechecking a
  behavior. If an upstream branch is moving, record the commit SHA actually
  inspected rather than citing only the branch name.
