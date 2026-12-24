# CZ-1 compatibility research checklist

The CZ-1 is a Phase Distortion synthesizer; it is not an FM instrument. Compatibility must be based on the CZ-1 itself, not inferred from Yamaha DX-family behavior.

Before implementing a wire format or parameter conversion, collect and cross-check:
- CZ-1 owner's manual and MIDI implementation chart.
- CZ-1 service manual and voice parameter tables.
- Known-good CZ-1 voice dumps captured from hardware.
- Independent decoders/librarians, with their source licenses reviewed.
- Real-hardware tests for dump request, single voice transfer and bank transfer.

Record each verified SysEx message with its source, length, checksum rule, device-ID behavior and a test fixture. Never guess proprietary parameter offsets or checksum rules.

## Initial compatibility target

1. MIDI note on/off, pitch bend and channel selection.
2. CZ-1 identity and voice dump exchange.
3. Single-voice editing and transfer.
4. Bank management and bulk transfer.
5. Performance modes and any CZ-1-specific controller behavior.

The current repository contains no fabricated CZ SysEx implementation.
