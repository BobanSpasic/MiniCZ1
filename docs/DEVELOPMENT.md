# Development guide

## Host prerequisites

- CMake 3.16 or newer
- C++17 compiler (GCC, Clang or MSVC)

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## DSP implementation policy

The current phase maps are analytical research approximations. Before labeling a waveform or envelope CZ-1 accurate, document the source of its shape and timing and add a regression fixture. Prefer deterministic unit tests over listening-only acceptance.

Keep parameter units explicit (Hz, seconds, semitones, normalized amplitude). Sanitize external values before they reach DSP state. The real-time render path must not allocate or perform I/O.

## Contribution boundaries

- `include/minicz` defines portable engine interfaces.
- `src/engine` contains portable DSP only.
- `src/platform/circle` contains Circle-specific adapters.
- `tests` contains host-side regression tests.
- `docs/COMPATIBILITY.md` records evidence for CZ-1 wire/data compatibility.

Do not copy third-party DSP code until its exact upstream source and license have been reviewed and attribution requirements are understood.
