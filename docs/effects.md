# Audio effects and stereo processing

Include `<hum/dsp/Effects.hpp>` and link to `hum::dsp`. The effects implement
the in-place `Processor` interface and accept planar and interleaved views.
Create an effect with its settings, call `prepare` with the sample rate, maximum
block size and layout, then call `process` for each block. Settings are fixed
for each instance, so `parameters()` is empty and `process` rejects supplied
parameter signals. Failed preparation preserves the previous preparation.
Rejected blocks leave the audio and history intact.

Prepare on the control path and serialize preparation, processing and reset.
Processing and reset use prepared storage. State advances by the frames
actually processed, independent of block boundaries or changes to the
absolute sample position. Call `reset` at a discontinuity when you want to
clear history, held samples and modulation phase. DSP state and outputs
suppress nonfinite samples and subnormal values and saturate overflows to the
finite sample range.

## Delay and modulation

`DelayLine` stores up to 384,000 samples in one circular buffer. Read before
pushing the input for the current frame. The read position is measured in
frames into the past and linearly interpolated from the two adjacent samples.
The valid range is one frame through the prepared capacity, inclusive.
Unwritten history and invalid reads return silence.

`Delay` supports mono and stereo. Delay time sweeps sinusoidally between
`seconds - depth_seconds` and `seconds + depth_seconds`, with opposite
modulation on the right. Both extremes must fit the delay line at the
prepared rate. Depth is in [0, 2] seconds, LFO rate is in [0, 20] Hz and must
be at most half the sample rate, and feedback is in [-0.99, 0.99].
Instance memory scales with the maximum tap time and channel count, capped
at two delay lines. Set depth to zero for a fixed echo and enable
`ping_pong` on stereo to cross-route feedback. The chorus preset uses a
16 ms delay with 4 ms depth and zero feedback. The flanger preset uses 3 ms
with 2 ms depth and 0.55 feedback. Wet/dry is a linear mix in [0, 1].

`Phaser` sweeps four first-order normalized lattice all-pass sections on
each mono or stereo channel. The stereo sweep moves in opposite directions
on each side. Cutoffs must be positive, ordered and between 0.00001 and
0.499 times the sample rate. The LFO and wet/dry ranges are the same as for
`Delay`. At constant cutoff, the full-wet cascade has unit magnitude.
Mixing it with the dry signal introduces the phaser notches. Delay
interpolation and phaser modulation can color or shift upper frequencies.

## Algorithmic reverb

`Reverb` supports mono and stereo at 1–384 kHz. Each output averages four
parallel feedback combs, with delays of about 30–48 ms rounded to whole
frames. The right uses a different set of delays and each stereo bank
receives 75% of its own input plus 25% of the other input. The mixed return
uses a linear wet/dry control in [0, 1].

Each loop low-passes its delayed sample with a one-pole filter and
multiplies the result by `0.001^(loop_seconds / decay_seconds)`. Loop time
includes the filter's DC group delay. Damping in [0, 0.99] is the filter's
previous-sample weight. Decay in [0.1, 20] seconds sets the nominal low-frequency
RT60, the time for the amplitude to fall by 60 dB. With zero damping, each
comb's repeat envelope follows that RT60. With damping, actual decay varies
with frequency, and the combined room response has audible comb coloration.
Feedback remains below unity.

Continue feeding silence to render the tail. The tail decays asymptotically
until state falls below the supported sample range. Reset clears the delay
lines and damping state immediately.

## Dynamics and nonlinear processing

`EnvelopeFollower` tracks absolute sample magnitude. A positive attack or
release time is the time constant for moving 63.2% of the way toward a
constant target, and zero follows immediately. Times are in [0, 10] seconds.

`Dynamics` uses the peak across channels to apply the same gain to each.
The threshold in [-120, 0] dB converts to linear amplitude `T`. Let `E`
be the smoothed envelope and `P` the current frame peak.

- The compressor applies unity gain for `E <= T` and
  `(T / E)^(1 - 1 / ratio)` above threshold. Ratio is in [1, 100].
- The limiter applies unity through threshold and `T / max(E, P)` above
  it. It has zero lookahead and caps sample peaks, with possible
  inter-sample peaks and distortion from fast gain changes.
- The gate applies unity gain at or above the threshold and zero below
  it. Hard switching can be audible near threshold.

`Waveshaper` evaluates `tanh(drive * input)` for saturation, or clamps
the driven input to [-1, 1] and interpolates a copied curve of 2–65,536
finite entries. Drive is in [0, 100]. Oversized curves are rejected by the
constructor. `Bitcrusher` clips to [-1, 1] and rounds to the nearest
multiple of `1 / (2^(bits - 1) - 1)` with 2–24 bits. The symmetric
quantizer includes zero, and each quantized sample is held for 1–65,536
frames. These processors run at the host sample rate. Nonlinear harmonics
above Nyquist can alias, and bitcrushing adds quantization distortion and
sample-and-hold images. No internal oversampling or anti-alias filtering
is applied.

## Pitch and stereo

`PitchShift` keeps the block length and sample rate fixed. It supports
mono and stereo, ratios in [0.5, 2] and windows in [32, 8192] frames. Ratio
1 is a zero-latency identity for ordinary finite samples. Other ratios use
two fractional delay heads that scan at the same speed, half a window
apart. Complementary raised-cosine gains hide each head's reset.

After preparation, `latency()` reports the nominal center delay in frames
as `1 + floor(window_frames / 2)`. The source age varies between 1 and
`window_frames + 1` frames, so impulse arrival varies with shift ratio and
phase. Feed silence for at least `window_frames + 1` frames to flush history.
Crossfading can produce sidebands and level changes from interference
between the heads. Shifting upward can alias near Nyquist, and short
transients can smear, repeat or lose level. There is no formant preservation
or anti-alias filter.

`StereoMix` applies a two-by-two matrix to a stereo view with coefficients
in [-4, 4]. The default is identity. `StereoMatrix::balance` leaves one
channel at unity and attenuates the other linearly. `StereoMatrix::pan`
takes the stereo average and distributes it using cosine and sine gains.
Their squares sum to one throughout the range. Both helpers clamp the
position to [-1, 1], from full left to full right.
