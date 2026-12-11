# Hum developer documentation

Hum is a standalone C++20 library for procedural audio synthesis and processing. `hum::core` provides build version metadata. `hum::dsp` provides DSP mathematics and unit conversions. The optional CLI reports the same version.

- [Getting started](getting-started.md) covers building Hum, linking it from a CMake project, and running the version example.
- [C++ API reference](reference/index.html) lists declarations extracted from Hum’s public headers.
- [Audio core](audio-core.md) documents buffers, signal rates, and block processing.
- [DSP mathematics](dsp-math.md) documents conversions, phase wrapping, range mapping, and their numerical contracts.
- [Envelopes and modulation](envelopes-and-modulation.md) covers sample-accurate gates, automation, and modulation routing.
- [Filters and spectral processing](filters-and-spectral-processing.md) covers biquads, modulation, FIR, convolution, EQ, and spectrum analysis.
- [Audio effects and stereo processing](effects.md) covers delay, reverb, dynamics, nonlinear effects, pitch shifting, and stereo mixing.
- [Synthesis voices](synthesis-voices.md) covers oscillator instruments, wavetable and granular synthesis, physical models, sample playback, and noise.
- [Time, samples, and musical tempo](units-and-conversions.md) covers Core time conversion, checked sample counts, rounding, and constant tempo.
- [DSL grammar](dsl-grammar.md), [types and rates](dsl-types.md), [source and lexer](dsl-lexer.md), and [state and execution](dsl-execution.md) specify the planned Hum language.
- [Architecture](architecture.md) covers module boundaries, ownership, and audio-thread constraints.

To contribute, read the [architecture and testing conventions](architecture.md#tests), then visit the [issue tracker](https://github.com/noon-in-jar/hum/issues) or [open a pull request](https://github.com/noon-in-jar/hum/pulls).
