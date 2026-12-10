# Synthesis playground

Render short tones with Hum buffers and oscillators, then open the resulting
PCM WAV files in an audio player or waveform editor. The programs need no
audio device, external audio library, or Hum DSL.

## Build and run

From the repository root:

```sh
cmake -S . -B build/playground -DHUM_BUILD_EXAMPLES=ON -DBUILD_TESTING=OFF
cmake --build build/playground --config Release
mkdir -p build/playground/waveforms
build/playground/examples/synthesis/hum_synthesis_sine build/playground/sine.wav
build/playground/examples/synthesis/hum_synthesis_waveforms build/playground/waveforms
```

With a multi-config generator, use the executables in
`build/playground/examples/synthesis/Release/`. On Windows they have the
`.exe` suffix. Each program defaults to writing in the current directory.
The waveform program takes an existing output directory and writes
`sine.wav`, `triangle.wav`, `sawtooth.wav`, `square.wav`, and `pulse.wav`.
Existing files at the output paths are replaced. Generated WAV files are
ignored by Git. Set `HUM_BUILD_EXAMPLES=OFF` to skip the example executables.

## Change the sound

Edit the `Settings` defaults in `Render.hpp`, or initialize the settings in
either example. Frequency controls pitch and must be positive and below
Nyquist. Sample rate controls time resolution and Nyquist frequency. Duration
sets the frame count, rounded to the nearest frame. Amplitude is a linear
gain in `[0, 1]`. Start at the default gain of 0.25 and keep playback volume
low when comparing waveforms. Pulse width sets the fraction of a cycle spent
at its positive level. The defaults are 440 Hz, 48 kHz, and two seconds of mono
audio. Change the selected waveform in `sine.cpp` or the file list in
`waveforms.cpp`.

The sine example prepares one oscillator at phase zero. For normalized phase
`p`, it evaluates `sin(2πp)`, then advances phase by frequency divided by
sample rate. The same oscillator renders successive 512-frame views of the
owning buffer, so phase continues across block boundaries. The gain
processor scales each block and the WAV writer runs after rendering.

The waveform comparison keeps the rate, pitch, duration, and gain fixed.
Triangle rises from −1 to +1 in the first half-cycle and falls in the second.
The rising saw evaluates `2p - 1`. Square and pulse compare phase with a
threshold of 0.5 and 0.25 respectively. Their upper and lower levels are
+1 and −1. These unfiltered shapes can alias above the fundamental. The
quarter-duty pulse also contains a DC component. All exports use
approximately 5 ms linear fades at both ends to reduce clicks on playback.
The raw oscillator tests use unfaded signals. WAV quantization introduces
rounding at 16-bit resolution.

## Add an experiment

Add a small executable source and register it in this directory's
`CMakeLists.txt`. Reuse Hum buffers and prepare processors before rendering.
Study the synthesis method, implement the DSP, validate it numerically,
then export and listen to a short example. Compare what you hear with
waveform or spectrum measurements and refine the implementation. Listening
complements automated tests. With `BUILD_TESTING=ON`, CTest runs the examples
and checks their WAV headers. It also checks pitch, peak amplitude and
distinct waveforms when a Python interpreter is available.
