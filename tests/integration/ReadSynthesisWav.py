"""Check the audition files with Python's independent PCM WAV reader."""

from pathlib import Path
import struct
import sys
import wave


def read(path):
    with wave.open(str(path), "rb") as wav:
        assert wav.getparams()[:5] == (1, 2, 48000, 96000, "NONE"), path
        samples = struct.unpack("<96000h", wav.readframes(96000))
    assert samples[0] == samples[-1] == 0, path
    assert 8000 <= max(map(abs, samples)) <= 8192, path
    # Count rising zero crossings over one second away from the audition ramps.
    crossings = sum(a <= 0 < b for a, b in zip(samples[4800:52800], samples[4801:52801]))
    assert abs(crossings - 440) <= 1, (path, crossings)
    return samples


root = Path(sys.argv[1])
waveforms = {
    name: read(root / "waveforms" / (name + ".wav"))
    for name in ("sine", "triangle", "sawtooth", "square", "pulse")
}
assert len(set(waveforms.values())) == len(waveforms)
assert read(root / "single" / "sine.wav") == waveforms["sine"]
