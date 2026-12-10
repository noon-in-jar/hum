# Time, samples, and musical tempo

Include `<hum/core/Time.hpp>` and link `hum::core` for scalar time and sample
conversions. Use `<hum/core/SampleRate.hpp>` when validating a sample rate in
samples per second, and `<hum/core/Math.hpp>` for generic finite checks and range
mapping. Include `<hum/dsp/Tempo.hpp>` and link `hum::dsp` for tempo conversions.
See [DSP mathematics](dsp-math.md) for frequency, gain, pitch, and phase.

## Sample counts and rounding

`hum::core::SampleCount` is an unsigned 64-bit count, from 0 through
(2^{64}-1). It describes a duration in samples. A sample index identifies a
location, and a signed sample offset describes displacement. These APIs accept
non-negative sample durations. For a fractional position measured from a
non-negative time origin, request a floating-point result with
`hum::core::FractionalSamples{}`. Signed time and beat offsets can be converted
between their respective scalar units before choosing a sample origin.

The whole-count overloads of `seconds_to_samples`,
`milliseconds_to_samples`, and `beats_to_samples` return
`std::optional<hum::core::SampleCount>`. An engaged result can contain zero.
An empty result indicates invalid input, an invalid rounding mode, or integer
overflow. The exclusive floating-point bound (2^{64}) is checked before casting.

| `hum::core::SampleRounding` | Rule | 12.25 | 12.50 | 12.75 |
| --- | --- | --- | --- | --- |
| `nearest` (default) | Closest whole count, ties toward the larger count | 12 | 13 | 13 |
| `floor` | Round downward | 12 | 12 | 12 |
| `ceiling` | Round upward | 13 | 13 | 13 |
| `toward_zero` | Discard the fractional part | 12 | 12 | 12 |

Nearest minimizes absolute quantization error and has at most half a sample of
quantization error relative to the computed count. Floor and truncation agree
because these durations are non-negative. Ceiling returns one for a positive
duration whose sample count underflows to zero. Use ceiling when a positive
duration needs at least one sample.

```cpp
#include <hum/core/Time.hpp>
#include <hum/dsp/Tempo.hpp>

const auto whole = hum::core::milliseconds_to_samples(10.0, 48000.0);
const auto fraction = hum::core::seconds_to_samples(
    0.125, 4.0, hum::core::FractionalSamples{});
const auto rounded_up = hum::dsp::beats_to_samples(
    12.25, 60.0, 1.0, hum::core::SampleRounding::ceiling);
```

## Core time and sample conversions

Use `float` or `double` for scalar durations and sample rates. Use matching
floating-point types for duration and rate. The inverse sample conversions also
accept integral counts and return the common floating-point type of the count
and rate. For strongly typed, fixed-ratio duration conversions in application
code, standard `std::chrono::duration` remains available. Hum’s scalar
interfaces also handle runtime sample rates.

Sample rates must be finite and strictly positive. Counts and durations used
as sample counts must be finite and non-negative, including either signed zero.
The four seconds/millisecond/microsecond conversions accept finite signed
intervals. Floating-point functions return quiet NaN for invalid input. Linear
floating-point conversions preserve signed zero.

| Core function | Definition and units | Example |
| --- | --- | --- |
| `seconds_to_samples(seconds, rate)` | `seconds * rate`, seconds → samples | (0.5, 48000) → 24000 |
| `samples_to_seconds(samples, rate)` | `samples / rate`, samples → seconds | (24000, 48000) → 0.5 |
| `milliseconds_to_samples(ms, rate)` | `ms * rate / 1000`, milliseconds → samples | (10, 48000) → 480 |
| `samples_to_milliseconds(samples, rate)` | `1000 * samples / rate`, samples → milliseconds | (480, 48000) → 10 |
| `milliseconds_to_seconds(ms)` | `ms / 1000`, milliseconds → seconds | 1000 → 1 |
| `seconds_to_milliseconds(seconds)` | `1000 * seconds`, seconds → milliseconds | 0.001 → 1 |
| `microseconds_to_seconds(us)` | `us / 1000000`, microseconds → seconds | 1000000 → 1 |
| `seconds_to_microseconds(seconds)` | `1000000 * seconds`, seconds → microseconds | 0.000001 → 1 |

## Constant tempo

BPM measures occurrences per minute of the caller’s designated beat unit.
`hum::core::seconds_per_minute` is 60 and is also visible from the DSP tempo
header. All rates, BPM, beat frequencies, and individual beat durations must
be positive and finite. `beats_to_seconds` and `seconds_to_beats` accept signed
finite offsets. Sample conversions use non-negative durations and accept both
signed zeros. They share Core’s fractional and whole-count rules. All eight
conversions assume constant tempo. Variable-tempo conversion requires
integration over a tempo map.

| DSP function | Definition and units | Example |
| --- | --- | --- |
| `bpm_to_hz(bpm)` | `bpm / 60`, beats/minute → Hz | 120 → 2 |
| `hz_to_bpm(frequency)` | `60 * frequency`, Hz → beats/minute | 2 → 120 |
| `bpm_to_beat_duration(bpm)` | `60 / bpm`, beats/minute → seconds/beat | 120 → 0.5 |
| `beat_duration_to_bpm(seconds)` | `60 / seconds`, seconds/beat → beats/minute | 0.5 → 120 |
| `beats_to_seconds(beats, bpm)` | `60 * beats / bpm`, beats → seconds | (4, 120) → 2 |
| `seconds_to_beats(seconds, bpm)` | `seconds * bpm / 60`, seconds → beats | (0.25, 120) → 0.5 |
| `beats_to_samples(beats, bpm, rate)` | `60 * beats * rate / bpm`, beats → samples | (0.5, 120, 48000) → 12000 |
| `samples_to_beats(samples, bpm, rate)` | `samples * bpm / (60 * rate)`, samples → beats | (96000, 120, 48000) → 4 |

## Precision and processing

The [floating-point contract](dsp-math.md#numerical-and-real-time-contract)
applies to these functions. Infinity and NaN are invalid inputs. A valid
floating-point result can overflow to signed infinity, underflow to signed
zero, or be subnormal. Multi-factor operations separate factors into
significands and exponents at runtime so an intermediate duration or rate can
fall outside the output type’s range while the result remains representable.
Constant evaluation uses ordinary C++20 arithmetic and is subject to its
intermediate-range limits.

Whole-count conversions evaluate in at least `double`. Large floating-point
counts can lose resolution before quantization. Binary32 represents every
integer through (2^{24}), and binary64 through (2^{53}). For example, the
largest `uint64_t` rounds to (2^{64}) in binary64, so that floating-point
value is rejected when converted back to a checked count. Near rounding
boundaries, results apply the selected rule to the computed floating-point
count rather than exact rational arithmetic.

Tests use exact comparisons for exactly representable references and whole
counts. Round trips allow two to eight machine epsilons scaled to the expected
value, according to the number of arithmetic operations. Whole-count tests
check the selected quantization directly. These tolerances describe the test
inputs, with error depending on magnitude, precision, and operation order.

The implementation uses bounded, local arithmetic with standard math calls,
and optional counts are stored by value. Functions are non-throwing and
perform no allocation, locks, I/O, or floating-point environment changes.
Validate BPM and sample rate on the control path. Standard-library math call
latency is platform-dependent.
