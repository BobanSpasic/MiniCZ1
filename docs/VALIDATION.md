# Validation status

## Automated host validation

The GitHub Actions host workflow is configured in `.github/workflows/host-ci.yml`. The first recorded successful run is workflow run #20:

- [Host CI run #20](https://github.com/BobanSpasic/MiniCZ1/actions/runs/51674937228) — completed successfully.
- CMake configure, C++ build and CTest passed.

Build locally with:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The current tests are scaffold-level tests: finite oscillator output, envelope sustain/release behavior, dual-line rendering, all eight prototype phase-map selectors, normalized phase progression, and 16-voice allocation/stealing. They are not proof of CZ-1 accuracy.

## Reference-engine analysis

The native CZ-1 implementation in Melodee and its documented uPD933 model have now been inspected. See [REFERENCE_ENGINE_ANALYSIS.md](REFERENCE_ENGINE_ANALYSIS.md). This research identifies the prototype's principal shortcomings and defines the next engine replacement work.

## Not yet validated

- Native CZ-1 DCO/DCW/DCA rate, target, key-follow and modulation behavior in MiniCZ1.
- Phase-function and window parity against the uPD933 model.
- DCA logarithmic amplitude response and output-stage calibration.
- Native CZ-1 tone import/export and SysEx interoperability.
- All CZ-1 factory voice parameters (factory sound data is not included).
- Polyphony, ring/noise modulation and chorus parity.
- Circle Pi 4 build or physical boot.
- PWM audio quality, worst-case timing and underrun behavior.
- DIN/USB MIDI interoperability.
- HD44780, SSD1306 or ST7789 hardware.
- Audio/SysEx comparison with an original Casio CZ-1.

Do not describe these items as working until tests and evidence are committed.
