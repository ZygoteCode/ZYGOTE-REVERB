# Changelog

All notable changes to ZYGOTE REVERB are documented here. The project follows [Semantic Versioning](https://semver.org/); dates are ISO 8601.

## [Unreleased]

### Added
- Project scaffold: CMake build (MSVC + Ninja), pinned dependencies (JUCE 9.0.7, Catch2 v3.16.1), AGPL-3.0 licence.
- DSP foundation library (`zygote_reverb_dsp`): radix-2 complex and real FFT, fractional delay lines (linear, cubic Hermite, Lagrange-3), RBJ biquads, TPT state-variable filters, parameter smoothers, deterministic random generator, multi-shape LFOs.
- Foundation test suite (15 test cases).
