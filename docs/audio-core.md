# Audio core

Link `hum::core` for audio storage and block timing, and `hum::dsp` for the
processor interface and gain. These APIs use caller-supplied memory and time
positions and have no audio-device dependency.

## Samples, layouts, and storage

A `Sample` is a C++ `float` (IEEE 754 binary32 on supported platforms).
The nominal full-scale range is `[-1, 1]`. Buffers can hold values outside
that range and perform no automatic clipping or sanitization. A frame is
one sample from each channel at the same time. Sample rates are positive,
finite doubles in frames per second. Counts and strides are in frames or
samples as indicated by each API.

| Layout | Channel order |
| --- | --- |
| `mono` | One channel |
| `stereo` | Left, then right |
| `discrete` | A positive number of numbered channels with caller-defined meaning |

`AudioBuffer::prepare` allocates and zero-initializes packed planar or
interleaved storage on the control path. An invalid layout, storage order,
or size leaves the existing buffer intact. Allocation failure propagates
without replacing the existing storage. Successful preparation replaces
the storage and invalidates prior views. Moving a buffer transfers the
allocation and any views into it to the destination and leaves the source
empty. Move assignment invalidates views into the destination's prior
allocation. Destruction invalidates views into the owned allocation.

`AudioView` and `ConstAudioView` borrow a single contiguous allocation.
Planar layout can pad between channel planes, and interleaved layout can
pad between frames. In both layouts the samples within each plane or frame
are contiguous. Separately allocated channel planes require copying into
a supported layout first. A zero stride selects packed storage. View
creation checks the required extent without overflowing size arithmetic.
The backing allocation must stay alive and stationary. A const view
prevents writes through that view.

A subview selects a frame interval and retains the parent strides. An
empty view retains the channel configuration and has no accessible samples.
`sample(channel, frame)` returns null for an out-of-bounds index.
`subview(first, count)` returns no value for an invalid range. Creating,
slicing, and accessing views does not allocate.

## Processing blocks and parameters

Prepare a `Processor` with a `ProcessingSpec` containing the rate, maximum
block size, and channel configuration. Processors use the same format for
input and output and write into the supplied block. A `ProcessingContext`
carries the block size and absolute position of its first frame, counted
per channel. The block size must match the view, and the exclusive end
position must fit in `SampleCount`. Hosts advance the position by the number
of processed frames. An empty block is valid with matching preparation.

Successful preparation clears processing history. Invalid preparation
preserves the prior setup. `reset()` clears history without changing the
prepared format or the caller's timeline. `process()` returns false on
rejection and leaves samples and history unchanged. Prepare and destroy
on the control path. Processing and resetting must be non-throwing and
allocation-free. Serialize calls on each processor instance.

`parameters()` exposes stable identifiers, units, inclusive limits, and
defaults in the order expected by `process()`. Omitted trailing signals
use their defaults. A `SignalView` represents one of three rates.

- Scalar stores a constant by value.
- Control holds each value for a fixed positive number of frames from an
  absolute starting frame.
- Audio supplies one value per frame from an absolute starting frame.

Borrowed parameter storage must remain valid and unchanged for the call
and must be separate from the writable block. A supplied signal must cover
every frame in the block. The absolute origin keeps time-varying values
aligned when a host splits a render into different block sizes.

```cpp
#include <hum/core/AudioBuffer.hpp>
#include <hum/dsp/Gain.hpp>

bool render_example()
{
    using namespace hum;
    constexpr core::AudioChannels stereo{core::ChannelLayout::stereo, 2};
    core::AudioBuffer storage;
    dsp::Gain gain;
    if (!storage.prepare(stereo, 128) || !gain.prepare({48000, 128, stereo}))
        return false;

    const auto block = storage.view().subview(0, 96);
    const dsp::SignalView parameters[] = {dsp::SignalView::scalar(0.5f)};
    return block && gain.process({48000, 1024, 96}, *block, parameters);
}
```

## Oscillators

Include `<hum/dsp/Oscillator.hpp>` for `Oscillator` and the standalone
`PhaseAccumulator`. The accumulator holds double-precision cycles in
`[0, 1)`. Reset wraps any finite phase modulo one cycle. Advance accepts
increments in `[-0.5, 0.5]`. Invalid resets or increments leave it unchanged.

Prepare the oscillator with the output format. It overwrites the block and
writes the same sample to every channel. Successful preparation and
`reset()` set phase to zero. Call `reset_phase(cycles)` between blocks to set a
different phase, or use the phase-reset signal for resets within a block.

| Parameter | Default | Behavior |
| --- | --- | --- |
| `frequency` | `0 Hz` | Signed frequencies in the closed interval `[-rate/2, rate/2]` advance phase by frequency divided by sample rate after each output frame. Zero holds phase and outputs the value at that phase. |
| `pulse_width` | `0.5` | Pulse only. Finite values clamp to `[0, 1]`, non-finite values use the default. Width 0 is constant −1 and width 1 is constant +1. |
| `phase_reset` | `-1` | Values in `[0, 1]` set phase before that frame's output, with 1 equivalent to 0. Other values leave phase unchanged. A held reset applies on every frame it covers. |
| `phase_offset` | `0 cycles` | Finite offsets wrap modulo one cycle and apply to waveform lookup only. Non-finite offsets use zero. |

All four parameters support scalar, control, and audio rates. The block's
absolute frame position indexes the signals. Oscillator phase continues from
the previous block, even when the caller jumps to a new absolute position.
A non-finite or out-of-range frequency emits zero and skips phase advance
for that frame. A valid reset still takes effect before that check.

For normalized phase `p`, sine evaluates `sin(2πp)`, triangle evaluates
`1 - 4 * abs(p - 0.5)`, and rising saw evaluates `2p - 1`. Square is +1
for `p < 0.5` and −1 otherwise. Pulse uses the same rule with its width
in place of 0.5. The single-argument constructor uses these unfiltered
waveforms. The Nyquist check
limits the fundamental frequency. Harmonics and abrupt phase resets can
still alias, and sampled cycle means can depend on phase and frequency.
There is no DC correction. Floating-point rounding can accumulate over
long renders, and sufficiently small increments can round to zero.

Pass `BandLimiting::poly_blep` as the second constructor argument to smooth
the wrap discontinuity of saw and both edges of square and pulse. The
correction width follows the magnitude of the current phase increment, so
signed frequency modulation and audio-rate PWM retain the same phase and
block timing rules. Corrected samples stay in `[-1, 1]`. Between 0.4 and 0.5
cycles per sample, the AC component fades to zero. At Nyquist, saw and
square output zero and pulse outputs its nominal duty-cycle mean
`2 * pulse_width - 1`. Sine, triangle, zero frequency, and the constant
pulse endpoints keep their original behavior. PolyBLEP reduces aliasing.
Fast modulation of pulse width or frequency and abrupt phase resets can
still introduce aliased energy.

### Explore ideal waveforms

These curves show the mathematical definitions over a 10 ms window. At
440 Hz, a sine completes one cycle every 2.27 ms. The square and sawtooth
curves have ideal discontinuities. The plot uses continuous time and
illustrates the formulas independently of Hum's sampled, band-limited modes.

<div class="oscillator-plot">
  <div class="oscillator-controls" hidden>
    <label for="ideal-wave">Waveform</label>
    <select id="ideal-wave">
      <option value="sine">Sine</option>
      <option value="triangle">Triangle</option>
      <option value="square">Square</option>
      <option value="saw">Rising sawtooth</option>
    </select>
    <label for="ideal-frequency">Frequency <output id="ideal-frequency-value" for="ideal-frequency">440 Hz</output></label>
    <input id="ideal-frequency" type="range" min="50" max="1000" step="10" value="440">
  </div>
  <svg viewBox="0 0 360 168" width="360" height="168" role="img" aria-labelledby="ideal-plot-title" hidden>
    <title id="ideal-plot-title">Ideal waveform amplitude versus time in milliseconds</title>
    <path class="plot-grid" d="M37 18H345 M37 75H345 M37 132H345 M37 18V132 M114 18V132 M191 18V132 M268 18V132 M345 18V132"/>
    <g text-anchor="end">
      <text x="30" y="22">+1</text><text x="30" y="79">0</text><text x="30" y="136">−1</text>
    </g>
    <g text-anchor="middle">
      <text x="37" y="146">0</text><text x="191" y="146">5</text><text x="345" y="146">10</text>
      <text x="191" y="164">Time (ms)</text>
    </g>
    <path class="plot-wave"/>
  </svg>
</div>

## Noise, impulse, and constant sources

Include `<hum/dsp/Generator.hpp>` and choose a `GeneratorShape`. The
constructor accepts a seed (default 0) and finite amplitude multiplier
(default 1). Prepare the output format before processing. Each source
overwrites the block and sends the same value to every channel. There
are no runtime parameters. Preparation and reset restart the seed, clear
filter history, and rearm the impulse. The impulse emits the configured
amplitude on the first rendered frame and zero thereafter. Empty blocks
leave it armed. The constant source emits the amplitude on every frame.

White noise uses a uniform signed SplitMix64 sequence. Pink noise runs
the sequence through a six-pole parallel filter with direct and
one-sample-delayed terms. Its gain is divided by an upper bound on the
sum of the absolute impulse response, calculated from the absolute
direct and delayed gains plus `abs(gain) / (1 - abs(pole))` for each
branch. Brown noise uses a one-pole leaky integrator with unity DC gain
and a corner near `sample_rate / 4096`. These normalizations bound peak
output by the magnitude of the configured amplitude. RMS levels vary by
color. Pink and brown approximate −3 and −6 dB per octave respectively
over their useful bands, and flatten at very low frequencies. Filter
frequencies scale with sample rate. Equal seeds and reset histories repeat
on the same build regardless of how frames are partitioned into blocks.
Filtered samples can differ slightly across floating-point implementations.

## Wavetable oscillator and control-rate LFO

`<hum/dsp/Wavetable.hpp>` provides `Wavetable::create`, which copies at least
two finite samples describing one evenly spaced cycle, excluding its
duplicate endpoint. Invalid input returns an empty pointer. Build tables
on the control path, where allocation failure can propagate.
`WavetableOscillator` retains shared ownership of the immutable data and
writes identical samples to every output channel. It linearly interpolates
between adjacent points, including from the last point back to the first.
It accepts one optional signed frequency signal in hertz and uses the same
frequency and phase-advance rules as `Oscillator`. Phase continues across
blocks and frequency changes. Hosts can reset it between blocks. Table
lookup allocates no storage. A fixed table and linear interpolation can
alias when harmonics exceed Nyquist, especially for bright tables at high
pitches. Choose table content appropriate to the pitch range.

`<hum/dsp/Lfo.hpp>` provides `Lfo`. Pass the audio sample rate, a positive
integer number of audio frames per control tick, the maximum ticks per
render, and a frequency in hertz to `prepare`. The control rate is
`audio_sample_rate / frames_per_tick`, and the frequency magnitude must
fit within its Nyquist limit. Render one value per tick into caller-owned
storage. The returned `SignalView` holds each value for
`frames_per_tick` audio frames starting from the supplied frame index.
Keep the storage alive and unchanged while a processor reads the view.
For consecutive renders, move the first frame forward by the number of
ticks rendered times the period. Frame labels map values to the audio
timeline. Phase advances only by the ticks actually rendered. The
zero-order hold produces stepped modulation, and discontinuous LFO
waveforms can alias at the control rate.

## Numerical and real-time checks

`Gain` applies a shared linear multiplier in `[0, 4]`, with a default of 1.
It accepts all three rates and any valid channel layout. It clamps finite
parameters to the declared range, maps non-finite inputs or gains to silence,
and saturates results only at the finite limits of `Sample`. It maps input
and output magnitudes below the smallest positive normal `Sample` to positive
zero without changing the thread's floating-point environment. Other
processors must document their own numerical policy. Gain has no processing
history, so reset retains its prepared format and the next call still uses
the signal supplied by the caller.

Partition tests compare scalar, control, and audio-rate gain renders with an
absolute tolerance of four `Sample` epsilons times `max(1, abs(expected))`.
This is a test bound for the chosen vectors. Exact checks cover zero and
saturation behavior. A dedicated test executable replaces global C++
allocation and deallocation functions and counts calls on the rendering
thread during a guarded region. It verifies both the allocation-free gain
path and detection of a deliberately allocating processor. The probe
covers global C++ allocation functions on that thread. Direct C allocator
calls, custom allocators that bypass those functions, and other threads
are outside its coverage.

## Exporting PCM WAV

Link `hum::io` and include `<hum/io/WavWriter.hpp>` to export a
`ConstAudioView` on the control path. The writer emits a 44-byte RIFF/WAVE
header followed by little-endian signed 16-bit PCM. The view must use the
mono or stereo layout. Stereo is always left then right, regardless of
whether the source is planar, interleaved or padded. Empty views produce
a valid header with an empty data chunk. Sample rates are positive integer
hertz, with a byte rate that must fit in a 32-bit unsigned field.

Finite samples clamp to `[-1, 1]`. Each is multiplied by 32768 and rounded
to the nearest integer with ties away from zero. The positive endpoint
saturates to 32767, the negative endpoint maps to −32768, and silence
maps to zero. A NaN or infinity rejects the entire export before opening
the destination. There is no dithering.

The largest allowable data payload is `UINT32_MAX - 36` bytes, rounded
down to a whole frame. The block alignment is two bytes for mono and four
for stereo. Call `validate_pcm16_wav` to check the layout, rate and
frame count before allocating. The writer reports format and size errors,
non-finite samples, and open, write or close failures through `WavResult`.
It verifies flushing and closing before returning success. An I/O failure
may leave a partial file. Successful validation permits replacement of an
existing file. The writer does not create parent directories or guarantee
durability after a crash. It borrows the view for the call and expects
its samples to stay unchanged. Standard-library allocation failures may
propagate as exceptions. [RIFF/WAVE format details](https://mmsp.ece.mcgill.ca/Documents/AudioFormats/WAVE/WAVE.html)

```cpp
#include <hum/io/WavWriter.hpp>

bool export_audio(hum::core::ConstAudioView rendered)
{
    return hum::io::write_pcm16_wav("render.wav", rendered, 48000)
        == hum::io::WavResult::success;
}
```
