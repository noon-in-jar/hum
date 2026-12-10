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
