# Validation status

## Automated host validation

A GitHub Actions host workflow is configured in `.github/workflows/host-ci.yml`. No successful workflow run has been recorded yet, so the build and tests must still be treated as unverified.

Build with CMake and run CTest:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The initial tests cover finite oscillator output, envelope sustain/release behavior, and basic dual-line voice rendering, all eight phase-map selectors, normalized phase progression, and 16-voice allocation/stealing. They are smoke tests, not proof of CZ-1 accuracy.

## Not yet validated

- Exact CZ-1 DCO/DCW/DCA curves, rates, key follow and modulation.
- All CZ-1 factory voice parameters and SysEx byte layouts.
- Polyphony, ring/noise modulation and chorus parity.
- Circle Pi 4 build or physical boot.
- PWM audio quality, worst-case timing and underrun behavior.
- DIN/USB MIDI interoperability.
- HD44780, SSD1306 or ST7789 hardware.
- Audio/SysEx comparison with an original Casio CZ-1.

Do not describe these items as working until tests and evidence are committed.
