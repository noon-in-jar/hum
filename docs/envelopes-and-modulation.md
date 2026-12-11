# Envelopes and modulation

Link `hum::dsp` for envelopes, automation, and modulation. Render calls
use caller-owned output and do not allocate, lock, perform I/O, or throw.
Serialize configuration, reset, and rendering on each instance. Keep
borrowed signal storage alive, unchanged, and separate from writable output.

## Envelopes

Include `<hum/dsp/Envelope.hpp>`. Configure `EnvelopeSettings` at
construction and prepare the `Envelope` like any other
[processor](audio-core.md#processing-blocks-and-parameters). Durations are
whole sample-frame intervals. Sustain is a finite level in `[0, 1]`.
The processor overwrites every channel with the same envelope.

Pass a gate as the first signal. A finite value above zero opens it.
Omission and all other values close it. Use an audio-rate view for edges
at arbitrary frames. Held control signals can transition at their tick
boundaries. Reset starts with a closed gate and a zero level.

| Mode | On a rising edge | On a falling edge |
| --- | --- | --- |
| AD | Attack to 1, then decay to 0 | Finish the attack and decay |
| AR | Attack to 1, then hold | Release to 0 |
| ADSR | Attack to 1, decay to sustain, then hold | Release to 0 |

Edges apply before rendering the current frame. Attack and release start
from the level already reached at that frame, including on retriggers.
A held gate triggers only once. An AD retrigger requires closing and
reopening the gate, including while its previous cycle is still active.

A stage starting at frame `t` with duration `N` reaches its endpoint at
`t + N`. For example, a two-frame linear attack from silence produces
`0, 0.5, 1` across three boundary-inclusive frames. A following stage
starts at the same endpoint. Zero-length stages take effect immediately
and may replace that endpoint on the same frame. An ADSR with zero
attack and decay emits sustain on the rising edge. Zero release
emits zero on the falling edge.

Linear stages interpolate with normalized time `p`. Exponential stages
use the normalized blend `expm1(-5 * p) / expm1(-5)`, which reaches both
endpoints and supports stages starting or ending at zero. Stateful
envelopes advance by the frames actually processed. Reset before
starting a fresh render after a seek.

## Ramps, breakpoint curves, and smoothing

Include `<hum/dsp/Automation.hpp>`. A `Ramp` is addressed by absolute
frame. It holds its start value before the first frame and its end
value from the last frame onward. Equal frame positions define a step
to the end value. Linear ramps accept any finite endpoints.
Exponential ramps interpolate the logarithms of endpoint magnitudes
and restore their common sign. Zero endpoints and sign changes
are rejected for exponential ramps.

A `BreakpointCurve` owns up to 64 points. Configure it with at least
one point and strictly increasing frame indices. Each point selects
the interpolation shape for the outgoing segment. Adjacent segments
share the exact breakpoint value. A single point defines a constant.
A curve holds its endpoints outside its configured range. The curve
and ramp can render any block or be queried directly with `value_at`.
Splitting or seeking a render produces the same value at each frame.

A `OnePoleSmoother` takes a time constant in seconds and a finite
initial value. With a fixed finite target, each frame preserves
`exp(-1 / (sample_rate * time_constant))` of the preceding error.
After one time constant, roughly 36.8% of the error remains.
A zero time constant tracks the target immediately. Non-finite
targets hold the previous value. The smoother updates on every
processed frame, including frames that share a held control value.
Reset restores the initial value and history advances only during
rendering. The rendered span can be passed to another processor as an
audio-rate `SignalView` with the same absolute origin.

## Modulation

Include `<hum/dsp/Modulation.hpp>` for amplitude modulation and
routing, and `<hum/dsp/Oscillator.hpp>` for frequency and phase
modulation.

| Operator | Signal and depth |
| --- | --- |
| FM | Supply instantaneous hertz to the oscillator's `frequency` parameter. Use carrier hertz as the base and depth in hertz per unit of modulator. The oscillator advances phase by instantaneous frequency divided by sample rate after each lookup. |
| PM | Supply cycles to the oscillator's fourth parameter, `phase_offset`. Depth is in cycles per unit of modulator. The oscillator adds the wrapped offset to the lookup phase after any phase reset and advances its stored phase using frequency alone. Non-finite offsets contribute zero. |
| AM | With input `x` and modulator `m`, amplitude mode outputs `x * (1 + depth * m)`. Depth 1 lets a unit bipolar modulator swing the gain from 0 to 2. |
| Ring | Ring mode outputs `x * depth * m`. Depth 1 multiplies the input by the modulator. |

The oscillator accepts signed instantaneous frequencies up to
Nyquist. A non-finite or out-of-range frequency emits zero and leaves
the phase unadvanced for that frame. A matrix route to frequency can
clamp to representable bounds within the oscillator's Nyquist domain.
PolyBLEP uses the carrier's instantaneous phase increment and does
not compensate for rapid changes in the phase offset. Modulation can
produce aliased sidebands even when the carrier and modulator
frequencies lie below Nyquist.

AM and ring depth must be finite and nonnegative. Modulator values
can exceed `[-1, 1]` and gains can be negative. Non-finite modulator
or carrier samples contribute zero. AM and ring saturate only at
the finite limits of `Sample`, so amplitudes above nominal full scale
are retained.

### Routing and rate conversion

A `ModulationMatrix` owns up to 64 routes over 32 source indices and 32
destination indices. For one destination, `render` adds the base
signal and all matching sources multiplied by their signed depths.
The matrix clamps once to the supplied finite destination range after
summing. Non-finite signal values contribute zero. The host chooses
the destination indices, units and bounds, supplies source signals,
and passes the rendered span to the target processor as an
audio-rate view. Multiple routes to the same destination add together.
The matrix evaluates one destination at a time and the host schedules
dependencies between processors.

The matrix reads audio values per frame, holds control values for
their declared period, and broadcasts scalars. To convert explicitly,
`convert_signal_rate` samples the source at `first_frame + i * period`
into caller-owned output. A period of one gives audio rate and longer
periods give held control rate. Audio-to-control uses point sampling
without averaging or an antialias filter. Keep the same absolute tick
grid across block boundaries. Every sampled tick must have source
coverage and the output view is valid while its backing storage
remains alive and unchanged.
