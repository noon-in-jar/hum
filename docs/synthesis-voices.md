# Synthesis voices

Link `hum::dsp`. The voices below produce one mono sample per `next()` call. Prepare each instance at the output sample rate, then call `next()` once per output frame. Mix voices or copy their output to channels in the caller. Apply gate changes and trigger calls immediately before rendering the frame on which they should take effect. Distinct instances have independent phase, envelope, filter, and random state.

Run preparation, asset creation, and destruction on the control thread. Invalid settings return false or an empty asset and preserve any previous preparation. Allocating preparation and asset creation can throw on allocation failure. The prepared `next()`, trigger, and `reset()` methods are allocation-free and `noexcept`. Keep access to each voice on one thread at a time. Reset clears playback history and rewinds a voice's seeded generator. Voices emit silence before preparation. Apply gain staging when mixing voices or layers.

## Additive, subtractive, and FM

Include `<hum/dsp/Instruments.hpp>`.

- `AdditiveVoice` copies up to 128 signed harmonic amplitudes. The first is the fundamental and successive entries are integer multiples. All harmonics share a phase origin, and harmonics at or above Nyquist are omitted.
- `SubtractiveVoice` routes a PolyBLEP oscillator through a fixed biquad designed for the output rate, then through an AD, AR, or ADSR amplitude envelope. The oscillator and filter run continuously through gate transitions. Envelope durations are in output frames.
- `FmVoice` sums up to 16 parallel sine modulators into the phase of a sine carrier. Each operator has a positive frequency ratio and an index in radians within ±32. An empty bank produces an unmodulated sine. Operators at or above Nyquist hold phase and are omitted. FM sidebands can still alias. Additive and FM fundamentals must be strictly between zero and Nyquist. Invalid fundamentals emit silence and hold phase.

## Band-limited wavetable

Include `<hum/dsp/Wavetable.hpp>`. Pass one normalized period without the duplicate endpoint to `BandLimitedWavetable::create`. The period length must be a power of two from 2 through 65,536 and samples must be in `[-1, 1]`. Preparation uses an FFT to build octave-spaced levels down to DC. At render time the table selects a level whose harmonic cutoff is below Nyquist and crossfades toward the next lower level as the cutoff approaches Nyquist.

Pass the shared table to `WavetableOscillator::band_limited` to use the existing block and signed-frequency signal interface. For per-frame use, call `lookup` with a phase in cycles and a signed increment in cycles per output sample. Advance the phase in the caller. Level spacing can attenuate upper harmonics conservatively. Linear interpolation and rapid frequency changes can introduce additional spectral images.

## Sample playback and grains

Include `<hum/dsp/SamplePlayback.hpp>`. `SampleClip::create` copies already decoded, finite mono PCM and keeps its native sample rate. Several voices can share an immutable clip. The playback step in source frames is the source rate divided by the output rate, multiplied by pitch. A pitch of 2 raises playback one octave at twice the speed. Playback and grains use linear interpolation. Downsampling and transposition can alias.

A rising gate starts `SampleVoice` at frame zero. With a loop configured, holding the gate plays the intro and wraps at the exclusive loop end to the inclusive loop start. Interpolation bridges that seam. A falling gate exits the loop from the current cursor and releases the amplitude envelope. Playback holds the last source value for the fractional interval before the end and then emits silence, even if the gate is still open. `playing()` reports cursor activity, including frames where the envelope may be silent.

`GranularVoice` schedules a grain on frame zero after preparation or reset when density is positive and starts are enabled. Subsequent scheduling uses a fractional phase at density starts per second, with at most one start per frame. Each grain uses a Hann window over its fixed duration, with silent endpoints. Its position and pitch are drawn at launch using seeded uniform variation. The start position is clamped to the clip, and source reads after its end are silent. The pool holds up to 64 grains. A start scheduled while all slots are occupied is dropped, still consuming its variation draws. Slots whose final frame renders on that sample become available on the subsequent sample. Calling `next(false)` skips starts without pausing the schedule or interrupting existing grains. There is no overlap normalization.

## Physical and modal models

Include `<hum/dsp/PhysicalModel.hpp>`.

- `PluckedString` restarts a Karplus–Strong delay line with one period of seeded noise. Fractional delay compensates for the phase shift of the averaging loss filter at the fundamental. The prepared period must be between 4 and 65,536 frames. Feedback is at least zero and strictly below unity. The brighter partials decay faster than the fundamental, and the excitation and averaging filter also affect the measured decay. Retriggering replaces the existing string vibration.
- `ModalVoice` drives up to 64 damped modes with a one-frame impulse or a seeded, linearly tapered noise burst. Each mode has a frequency, gain, and nominal amplitude T60 in seconds. Frequencies are strictly between DC and Nyquist. Decay is capped at pole radius `1 - 1e-12` to preserve stability at extreme settings. A new strike replaces pending excitation while existing resonances continue. Strike strengths range from 0 to 1, and bursts range from 1 to 65,536 output frames.

## Layered noise

`NoiseVoice` in `<hum/dsp/Instruments.hpp>` sums up to 16 seeded white-noise layers. Each layer has its own fixed biquad and gain, and the sum passes through a shared amplitude envelope. Layers continue advancing when the gate is closed. Reusing the same seed across layers gives them the same excitation sequence.
