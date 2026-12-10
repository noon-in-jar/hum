# DSP mathematics and unit conversions

Link `hum::dsp` and include `<hum/dsp/Conversions.hpp>` for conversions,
`<hum/dsp/Math.hpp>` for frequency validation and phase wrapping, or
`<hum/dsp/Constants.hpp>` for constants. These APIs live in `hum::dsp`. Core owns generic finite checks, sample-rate validation, and range mapping and exposes them through the DSP math header for compatibility. See [Time, samples, and musical tempo](units-and-conversions.md) for the corresponding time and tempo APIs.
Use floating-point arguments of the same type in calls with multiple arguments.
The MIDI conversions have `float` and `double` overloads. The other functions are
floating-point templates.

```cpp
#include <hum/dsp/Conversions.hpp>

const auto increment = hum::dsp::hz_to_radians_per_sample(440.0, 48000.0);
const auto next_phase = hum::dsp::wrap_phase(6.25 + increment);
const auto gain = hum::dsp::decibels_to_amplitude(-6.0);
const auto concert_a = hum::dsp::midi_note_to_hz(69.0);
```

Typed constants `pi<T>`, `two_pi<T>`, `half_pi<T>`, and `sqrt_two<T>` derive from
`std::numbers`. The integral constants are `default_a4_frequency` (440 Hz, also available as `a4_reference_frequency`),
`a4_midi_note` (69), `semitones_per_octave` (12), `cents_per_semitone` (100),
and `cents_per_octave` (1200).

## Numerical and real-time contract

Invalid domains return quiet NaN, or `false` for the validation predicates.
This lets callers detect invalid numerical input without exceptions or fallback
values. Unless a row explicitly permits an infinity, both infinities and all NaN
inputs are invalid. Both signed zeros compare equal to zero. Strictly positive
parameters reject either zero and all negative values. Linear unit conversions
preserve the sign of zero. Wraps and relative magnitude/power conversions
canonicalize zero to positive zero. The sign of a zero from range arithmetic
follows the floating-point operations used by that mapping.

The numerical contract assumes IEEE 754 arithmetic with default rounding,
gradual underflow, and non-trapping floating-point exceptions. Finite valid
inputs may produce infinity on overflow, a subnormal result, or a zero on
underflow. Subnormal inputs are accepted whenever they meet the domain. The
library does not use or clear floating-point status flags or `errno` as part of
its API. It does not change the process's floating-point environment. Conversions
that produce a non-finite value or lose precision at an endpoint may fail to
round-trip. Standard-library transcendental results can differ across platforms.

The functions are reentrant and `noexcept`. Hum's code uses local arithmetic and
standard math functions, with no heap allocation, blocking synchronization,
mutable shared state, or I/O. Wrapping makes a single remainder call. Validate
sample rates and other configuration on the control path before audio
processing. The library provides no fixed latency bound for platform math
routines, especially for subnormals and remainder reduction of large phases.

## Frequency

Hertz counts cycles per second. Analog angular frequency counts radians per
second. Digital angular frequency counts radians per sample. Normalized
frequency counts cycles per sample, so Nyquist is 0.5 cycles/sample or π
radians/sample. A Nyquist-relative ratio would instead be 1 at Nyquist.
Linear conversions allow any finite signed frequency, including values outside
the Nyquist interval, and perform no clamping. In the table, `s` is a strictly
positive, finite sample rate in samples per second.

| API | Definition and units | Example |
| --- | --- | --- |
| `hz_to_radians_per_second(f)` | `2π * f`, Hz → rad/s | 1000 → 2000π |
| `radians_per_second_to_hz(w)` | `w / (2π)`, rad/s → Hz | 2000π → 1000 |
| `hz_to_radians_per_sample(f, s)` | `2π * f / s`, Hz → rad/sample | (12000, 48000) → π/2 |
| `radians_per_sample_to_hz(w, s)` | `w * s / (2π)`, rad/sample → Hz | (π/2, 48000) → 12000 |
| `hz_to_normalized_frequency(f, s)` | `f / s`, Hz → cycles/sample | (12000, 48000) → 0.25 |
| `normalized_frequency_to_hz(n, s)` | `n * s`, cycles/sample → Hz | (0.25, 48000) → 12000 |
| `hz_to_period(f)` | `1 / f`, positive finite Hz → seconds | 1000 → 0.001 |
| `period_to_hz(p)` | `1 / p`, positive finite seconds → Hz | 0.001 → 1000 |

## Relative amplitude, power, and decibels

Amplitude is a dimensionless, non-negative magnitude relative to a reference.
When starting from a signed signal sample, take its magnitude explicitly if
that is the quantity you want to measure. Power is a dimensionless ratio.
Amplitude dB uses a factor of 20 and power dB uses 10, consistent with power
being proportional to squared amplitude. These equations do not measure
absolute physical power, sound pressure, or loudness.

| API | Definition and units | Example |
| --- | --- | --- |
| `decibels_to_amplitude(d)` | `10^(d / 20)`, amplitude dB → magnitude | −20 → 0.1 |
| `amplitude_to_decibels(a)` | `20 * log10(a)`, magnitude → amplitude dB | 0.5 → about −6.0206 |
| `decibels_to_power(d)` | `10^(d / 10)`, power dB → power ratio | 10 → 10 |
| `power_to_decibels(p)` | `10 * log10(p)`, power ratio → power dB | 0.5 → about −3.0103 |
| `amplitude_to_power(a)` | `a * a`, magnitude → power ratio | 0.5 → 0.25 |
| `power_to_amplitude(p)` | `sqrt(p)`, power ratio → magnitude | 0.25 → 0.5 |

The dB inputs accept finite values and both infinities. Negative infinity dB
converts to positive zero. Magnitude and power inputs accept both zeros,
positive finite values, and positive infinity. Either zero converts to negative
infinity dB with no finite floor. Positive infinity produces positive infinity
in all six functions. Negative magnitudes and power ratios and NaNs return NaN.

## Musical pitch and frequency ratios

MIDI note numbers and pitch intervals can be signed and fractional. The MIDI
conversions use twelve-tone equal temperament and default to A4 = 440 Hz at
note 69. A custom reference `a4` must be positive and finite. Note numbers span
the finite input type, with no MIDI protocol range restriction. Frequencies
and ratios used as logarithm inputs must be positive and finite. Exponential
results can overflow to positive infinity or underflow to a subnormal value or
positive zero. For octave ratios, binary32 and binary64 results overflow at
128 and 1024 octaves, respectively. Their smallest subnormal ratios are
`2^-149` and `2^-1074`. For MIDI frequencies, the representable note span also
depends on the reference. Exponent scaling keeps the tuning and ratio from
overflowing or underflowing separately before the final frequency is computed.

| API | Definition and units | Example |
| --- | --- | --- |
| `midi_note_to_hz(note, a4)` | `a4 * 2^((note - 69) / 12)`, MIDI note → Hz | (69, 442) → 442 |
| `hz_to_midi_note(f, a4)` | `69 + 12 * log2(f / a4)`, Hz → MIDI note | (880, 440) → 81 |
| `semitones_to_ratio(x)` | `2^(x / 12)`, semitones → ratio | −12 → 0.5 |
| `ratio_to_semitones(r)` | `12 * log2(r)`, ratio → semitones | 2 → 12 |
| `cents_to_ratio(x)` | `2^(x / 1200)`, cents → ratio | 100 → about 1.059463 |
| `ratio_to_cents(r)` | `1200 * log2(r)`, ratio → cents | 2 → 1200 |
| `octaves_to_ratio(x)` | `2^x`, octaves → ratio | −1 → 0.5 |
| `ratio_to_octaves(r)` | `log2(r)`, ratio → octaves | 0.5 → −1 |
| `semitones_to_cents(x)` | `100 * x`, semitones → cents | 1.5 → 150 |
| `cents_to_semitones(x)` | `x / 100`, cents → semitones | 150 → 1.5 |
| `octaves_to_semitones(x)` | `12 * x`, octaves → semitones | 0.5 → 6 |
| `semitones_to_octaves(x)` | `x / 12`, semitones → octaves | 6 → 0.5 |

## Angles and phase

Conversions support negative finite angles and multiple rotations. Use a
separate wrapping function to reduce the result to one turn. Radian wrapping
uses the floating-point constant `two_pi<T>` as its modulus. At large
magnitudes, the input can already have lost the precision needed to describe
the intended phase. Exact multiples wrap to positive zero. Negative remainders
are shifted by one turn. If that sum rounds to the excluded endpoint, wrapping
returns the greatest representable value below it.

| API | Definition and units | Example |
| --- | --- | --- |
| `degrees_to_radians(x)` | `x * π / 180`, degrees → radians | 180 → π |
| `radians_to_degrees(x)` | `x * 180 / π`, radians → degrees | π → 180 |
| `cycles_to_radians(x)` | `x * 2π`, cycles → radians | 0.5 → π |
| `radians_to_cycles(x)` | `x / (2π)`, radians → cycles | π → 0.5 |
| `cycles_to_degrees(x)` | `x * 360`, cycles → degrees | 1 → 360 |
| `degrees_to_cycles(x)` | `x / 360`, degrees → cycles | 720 → 2 |
| `wrap_phase(x)` | Radian phase modulo `two_pi<T>`, into `[0, two_pi<T>)` | −π → π |
| `wrap_normalized_phase(x)` | Phase in cycles modulo 1, into `[0, 1)` | −0.25 → 0.75 |

## Validation and range mapping

`is_valid_frequency(f)` checks the finite mathematical domain. Pass a
`FrequencyDomain` to select `mathematical`, `non_negative`, `positive`,
`non_negative_nyquist`, or `signed_nyquist`. For example,
`is_valid_frequency(-24000.0, FrequencyDomain::signed_nyquist, 48000.0)`
returns true. Nyquist domains require a valid sample rate and include the
interval endpoints. The two signed Nyquist endpoints describe the same
discrete-time frequency.

Core range functions accept finite endpoints in ascending or descending order. Normalization yields a coordinate in [0, 1] for values inside the source interval, with the first endpoint mapped to zero. Mapping
extrapolates outside the input interval, including normalized coordinates
outside `[0, 1]`. Equal input endpoints return NaN, including endpoints of
opposite signed zero. An equal output range yields its common endpoint for valid
inputs. Large endpoint differences and extreme normalized coordinates use scaling
where needed. Close endpoint differences and extrapolated coordinates may
magnify rounding error. Constant evaluation follows C++20 limits on operations
that overflow or require runtime standard math.

| API | Definition and units | Example |
| --- | --- | --- |
| `is_finite(x)` | True for finite scalars, including subnormals and both zeros | 0.0 → true |
| `is_valid_sample_rate(s)` | True for finite positive samples per second | 48000.0 → true |
| `is_valid_frequency(f)` | True for finite signed hertz | −100.0 → true |
| `nyquist_frequency(s)` | `s / 2` in Hz, or NaN for an invalid sample rate | 48000.0 → 24000.0 |
| `normalize_range(x, a, b)` | `(x - a) / (b - a)`, input units → dimensionless | (3, 0, 4) → 0.75 |
| `denormalize_range(t, c, d)` | `c + t * (d - c)`, dimensionless → output units | (1.5, 0, 4) → 6 |
| `remap_range(x, a, b, c, d)` | Normalize over `[a, b]`, then denormalize over `[c, d]` | (1, 0, 2, 16, 8) → 12 |

## Interpolation

Include `<hum/dsp/Interpolation.hpp>` for scalar interpolation. The position
is dimensionless, with 0 at the start and 1 at the end. Finite positions outside
that interval return the nearest endpoint sample exactly. Any non-finite
argument returns quiet NaN, including samples or slopes outside the selected
endpoint.

| API | Definition |
| --- | --- |
| `interpolate_linear(start, end, position)` | Linear blend of the two endpoint samples |
| `interpolate_cubic(previous, start, end, next, position)` | Catmull–Rom between the middle two of four uniformly spaced samples, with slopes `(end - previous) / 2` and `(next - start) / 2` |
| `interpolate_hermite(start, end, start_slope, end_slope, position)` | Cubic Hermite with slopes expressed as sample value per unit change in position |

Callers supply the samples and choose how to extend a buffer at its edges.
If slopes are measured per unit of time or distance, multiply them by the
segment duration or width before passing them to Hermite. Cubic and Hermite
can overshoot the sample range. Extreme finite inputs can overflow in the
cubic arithmetic. All three functions support C++20 constant evaluation
when their arithmetic is representable.

## Window coefficients

Include `<hum/dsp/Windows.hpp>` for `hann_window<T>(index, length)`,
`hamming_window<T>(index, length)`, and `blackman_window<T>(index, length)`.
Each returns one coefficient of a symmetric window, with `double` as the
default result type. Indices are zero-based. An empty window has no valid
indices, and any index at or beyond the length returns quiet NaN. At length
one the sole coefficient is 1. For lengths of two or more, Hann and Blackman
have zero endpoints and Hamming has endpoints of 0.08.

For length `N >= 2` and valid index `i`, let `s = sin²(π i / (N - 1))`.
Hann returns `s`, Hamming returns `0.08 + 0.92s`, and the standard Blackman
window with alpha 0.16 returns `s(0.36 + 0.64s)`. The functions use symmetric
sampling with denominator `N - 1`. For a periodic window of length `N`,
evaluate the first `N` coefficients of a symmetric window of length `N + 1`
when that length is representable. Coefficients have no gain normalization.
Very large lengths can lose index resolution at the selected precision.

The interpolators and window functions are allocation-free and `noexcept`.
Window evaluation for a valid window of length two or more uses one sine call
per coefficient. Use existing storage to precompute coefficients on the control
path when processing repeatedly with a fixed window.

## Seeded random numbers

Include `<hum/dsp/Random.hpp>` for `hum::dsp::Random`. Construction and
`reseed(seed)` set the instance state directly from a `std::uint64_t` seed.
Every seed is valid, including zero. Each draw first increments that state
modulo 2⁶⁴ and then applies the fixed SplitMix64 output permutation. A seed of
zero gives `0xe220a8397b1dcdaf` on the first integer draw. The integer sequence
is platform-independent and has a period of 2⁶⁴ draws.
[SplitMix64 reference implementation](https://prng.di.unimi.it/splitmix64.c)

```cpp
#include <hum/dsp/Random.hpp>

hum::dsp::Random noise(42);
const float sample = noise.next_signed_float();
const auto word = noise.next_uint64();
```

`next_uint64()` returns the full output word. `next_signed_float()` uses
the upper 24 bits of one word, scaled by 2⁻²³ and shifted by −1. On IEEE 754
binary32 this gives exact, equally spaced values in `[-1, 1)` with equal
frequencies over the full period. The largest value is `1 - 2⁻²³`, so the
grid's mean is `-2⁻²⁴`. Mixed integer and float draws consume the same
sequence. The same seed and call order reproduce the same results.

Each instance owns its state. Copying an instance copies its current sequence
position. Different seeds select offsets in the same period and can produce
overlapping sequences. Each draw is allocation-free and `noexcept`, with no
locking or I/O. Use separate instances when drawing from multiple threads.
Use this generator for deterministic DSP, and use a cryptographic generator
for security-sensitive randomness.

## Complex Fourier transforms

Include `<hum/dsp/Fft.hpp>` and link `hum::dsp`. Both transforms operate on
caller-owned spans of `std::complex<double>` in natural order. The forward
transform uses a negative exponential with no scaling. Pass
`FourierDirection::inverse` for the positive exponential with division by the
transform length. Bin zero is DC. For even lengths, bin `N/2` is Nyquist and
higher bins represent negative frequencies. The APIs expect finite values.
Results are subject to rounding and intermediate overflow.

- `dft(input, output, direction)` is a quadratic-time reference for any
  nonzero length. It requires disjoint spans and evaluates trigonometric
  functions during execution. Use it for small transforms and validation.
- `FftPlan(size)` requires a nonzero power of two, including 1. Its constructor
  allocates twiddle factors, bit-reversal indices, and reusable scratch.
  `transform(input, output, direction)` reuses that storage and runs in
  O(N log N) time with no allocations or trigonometric calls. Matching or
  partially overlapping spans are supported because all input is staged
  before output is written. Give each concurrent transform its own plan.
  Build and destroy plans on the control path.

Both execution APIs require matching span lengths, and the FFT spans must
match the plan size. Invalid arguments return `false` before writing output.
An invalid plan size throws `std::invalid_argument` during construction.
[Radix-2 FFT and bit reversal](https://www.ti.com/lit/an/sprabb6b/sprabb6b.pdf)

## Band-limited sample-rate conversion

Include `<hum/dsp/Resampler.hpp>` and link `hum::dsp`. Prepare a
`ResamplerPlan(input_rate, output_rate)` on the control path with positive
integer rates in hertz and an output-to-input ratio in `[1/16, 16]`. Invalid
rates or ratios throw `std::invalid_argument`. One plan can process different
buffer lengths and can be shared across concurrent calls with independent
buffers.

For `N` input samples, `output_size(N)` returns
`ceil(N * output_rate / input_rate)` using integer arithmetic, with zero
for empty input. Both counts are limited to `UINT32_MAX`.
`process(input, output)` takes finite mono `float` samples and requires a
disjoint output span of exactly that size. Invalid lengths or overlapping
buffers return `false` before writing output. Equal rates copy the samples
exactly.

Output sample `j` is evaluated at input coordinate
`j * input_rate / output_rate`. Input samples outside the buffer use the
nearest endpoint sample. Each call starts at time zero. Convert a complete
buffer per channel, since separate chunks introduce new edges and restart
the fractional phase. The filter can ring near sharp transitions, and outputs
are limited to the finite range of `float`.

The plan uses a DC-normalized, Blackman-windowed sinc filter, with cutoff
at 90% of the lower Nyquist frequency. The support grows as the downsampling
ratio decreases, from 64 to at most 1024 taps per output sample. The filter
interpolates between 257 precomputed phase rows. Processing is allocation-free
and `noexcept`. Frequencies near the cutoff fall in the transition band, and
stopband attenuation is finite. Prepare and destroy the filter table on the
control path. [Windowed sinc interpolation](https://dsprelated.com/freebooks/pasp/Windowed_Sinc_Interpolation.html)

## Test tolerances

Deterministic typed tests exercise `float` and `double`. They compare exact
binary reference values exactly and use a relative tolerance of eight times the
type's machine epsilon for other selected reference values and round trips. This
covers rounding of the inputs, the arithmetic steps, and the standard math
calls in those cases. MIDI round trips use an absolute tolerance scaled by the
note magnitude plus the A4 note number because subtracting nearly equal
quantities around note zero makes relative error unsuitable there. These are
test bounds for the chosen cases, not general error guarantees.
