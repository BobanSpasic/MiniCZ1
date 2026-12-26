# Contributing and developer hand-off

Welcome. MiniCZ1 is an active prototype; the goal of this guide is to make
changes understandable and reproducible for someone who did not write the
original code.

## Before changing code

1. Read [README.md](../README.md) for build status and current feature limits.
2. Read [ARCHITECTURE.md](ARCHITECTURE.md) for the layer boundaries and state
   ownership rules.
3. Read [REFERENCE_ENGINE_ANALYSIS.md](REFERENCE_ENGINE_ANALYSIS.md) and
   [REFERENCE_SOURCES.md](REFERENCE_SOURCES.md) before changing CZ behavior.
4. Read [ROADMAP.md](ROADMAP.md) and [VALIDATION.md](VALIDATION.md) to avoid
   duplicating work or treating a provisional behavior as proven.

## Build and test on a desktop

From the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

For a Raspberry Pi 4 Circle image, initialize the pinned submodules and use
the project build script:

```sh
bash scripts/init-circle-submodules.sh
bash scripts/build-circle-pi4.sh
```

A successful host build proves only that the host targets compile and pass
their tests. A successful cross-build proves only that the firmware target
compiles. Neither proves audio parity or correct behavior on a physical CZ-1.

## Code conventions and design rules

- Keep portable DSP, codecs and data models independent of Circle and GPIO.
- Keep Circle-specific device access under `platform/circle/`.
- Preserve native tone bytes, operation-memory bytes, unknown values and
  reserved bits unless a verified format rule requires changing them.
- Put platform, audio-device, MIDI-transport, storage and display options in
  INI files. Never put tone, synthesis or performance parameters in INI.
- Keep file I/O and allocation out of realtime audio/MIDI callbacks.
- Prefer fixed-size buffers and bounded work on the Pi target.
- Comment *why* a non-obvious formula, bit layout, timing choice or safety
  check exists. Avoid comments that merely repeat the next line of code.
- If a behavior is provisional, say so in a nearby comment and in the
  validation/roadmap documentation.

## Adding or changing a feature

1. Identify the native source bytes and authoritative representation.
2. Write a small codec or helper with explicit bounds and failure behavior.
3. Add host tests for valid vectors, boundaries, malformed inputs and
   round-trip preservation.
4. Integrate the helper into the voice/editor/platform layer only after its
   independent tests pass.
5. Update the relevant architecture, validation and roadmap notes.
6. Record the source URL, inspected revision and license/provenance in
   [REFERENCE_SOURCES.md](REFERENCE_SOURCES.md).
7. If the behavior depends on hardware, list the exact physical test still
   required instead of claiming it is verified.

## Pull request / commit checklist

- [ ] Host build succeeds.
- [ ] CTest passes.
- [ ] Circle Pi 4 cross-build succeeds when platform code changed.
- [ ] New native data mappings have regression vectors.
- [ ] Existing raw tone/operation-memory bytes remain lossless.
- [ ] INI contains hardware configuration only.
- [ ] Comments explain non-obvious decisions without narrating trivial syntax.
- [ ] External source and license attribution are recorded.
- [ ] Documentation states what remains unverified.
