# Filters and spectral processing

The filters in `hum::dsp` implement the in-place [processor contract](audio-core.md).
Construct and prepare them on the control path. After preparation, processing and reset
use existing storage. Each channel has independent history, and planar and interleaved
views can both be used. History advances in call order. Reset before starting a new stream
or seeking. A rejected block leaves its samples and filter history unchanged.

## Biquads, IIR cascades, and EQ

`design_biquad` returns a normalized second-order section for low-pass, high-pass,
band-pass, notch, peaking, low-shelf, or high-shelf response. The transfer function
uses the denominator `1 + a1*z^-1 + a2*z^-2`. The band-pass has unity
gain at its center frequency. Peaking and shelf gain is specified in dB. Shelves
use a fixed unit slope.

The design clamps cutoff or center frequency to `[0.00001, 0.499]` times the
sample rate, Q to `[0.1, 32]`, and gain to `[-36, 36]` dB. Invalid rates,
unknown types, and non-finite parameters are rejected.

Construct `Iir` from one section or a cascade of up to 64 sections. It verifies
that coefficients are finite and each pole lies strictly inside the unit circle.
Higher-order filters are represented as cascades of second-order sections.
Processing uses double-precision transposed direct form II. Coefficients stay
fixed, so design them again when changing the sample rate. The response helper
evaluates the complex response of the configured cascade at a frequency in
`[0, sample_rate / 2]` Hz.

Use `design_equalizer` to build a cascade from ordered band designs. The same
result can drive processing and response inspection.

```cpp
#include <hum/dsp/Iir.hpp>
#include <array>

constexpr double rate = 48000;
using hum::dsp::BiquadDesign;
using hum::dsp::BiquadType;
const std::array bands{BiquadDesign{BiquadType::low_shelf, 160, 1, 3},
                       BiquadDesign{BiquadType::peak, 2400, 2, -4}};
if (const auto sections = hum::dsp::design_equalizer(rate, bands))
{
    hum::dsp::Iir eq(*sections);
    if (eq.prepare({rate, 512, {}}))
    {
        // Process mono blocks of up to 512 frames with eq.process().
        const auto response = hum::dsp::frequency_response(*sections, rate, 2400);
    }
}
```

## State-variable filter

`StateVariableFilter` uses topology-preserving integrators and selects one of
low-pass, high-pass, band-pass, and notch as its output. Its band-pass has
center gain Q. It accepts cutoff in hertz followed by Q as scalar, control-rate,
or audio-rate `SignalView` values. Signals must cover the block's absolute
frame positions. Omitted or non-finite values use 1000 Hz and Q `1 / sqrt(2)`
respectively. Cutoff and Q use the same effective bounds as the biquad design.
Modulation takes effect at the supplied frame with no smoothing.

## FIR and FFT convolution

`Convolution` copies a finite mono impulse of 1 to 65,536 taps and uses it for
every prepared channel. A zero FFT hop selects a direct FIR with zero
algorithmic latency and work proportional to the tap count per sample.
A positive hop of up to 65,536 selects overlap-save FFT convolution.
Its transform size is the next power of two at or above
`tap_count + hop - 1`. Transforms run at hop boundaries, so work arrives in
bursts. Choose the hop according to the latency and processing budget.

`latency()` reports the hop size in frames for FFT mode. The stream starts
with that many silent frames and uses zero initial input history. To emit the
full tail after an input stream, process `tap_count - 1 + latency()` zero
frames. Host blocks can cross hop boundaries at any position. Reset clears
the overlap and all pending output.

Non-finite audio inputs become zero in the filters, and outputs beyond the
finite float range saturate. The empty IIR cascade passes samples through
unchanged. If custom IIR coefficients overflow the internal double-precision
state, the affected section is reset and emits zero for that sample.

## Spectrum analysis

`SpectrumAnalyzer` prepares a radix-2 FFT and a rectangular, periodic Hann,
Hamming, or Blackman window. Each call consumes exactly one mono block of its
configured power-of-two size from 2 to 65,536 samples and writes `size / 2 + 1`
bins from DC through Nyquist. Bin `k` represents `k * sample_rate / size` Hz.
The caller manages block selection, overlap, and analysis cadence. Each call
uses bounded FFT work and reusable scratch. Concurrent calls need separate
analyzers.

Magnitudes are linear peak amplitudes, normalized by the window sum and
doubled at interior bins. DC and Nyquist are scaled once. An isolated,
bin-centered cosine gives its peak amplitude at the corresponding bin when
the window's positive and negative frequency lobes do not overlap. Off-bin
tones spread across bins. Phase is the FFT argument in radians relative to
the first sample and is meaningful where the magnitude is appreciable.
