# SPDX-License-Identifier: MPL-2.0
"""Check the simulator's stereo recordings from sound.txt at the output jack."""
from array import array
from pathlib import Path
import math
import sys
import wave

def read(name):
    with wave.open(str(Path(sys.argv[1]) / (name + ".wav")), "rb") as f:
        assert (f.getframerate(), f.getnchannels(), f.getsampwidth()) == (44100, 2, 2)
        raw = array("h", f.readframes(f.getnframes()))
    if sys.byteorder != "little":
        raw.byteswap()
    assert max(abs(x) for x in raw) < 32767
    return raw[::2], raw[1::2]

def rms(channel, start, end):
    samples = channel[round(start * 44100):round(end * 44100)]
    return math.sqrt(sum(s*s for s in samples) / len(samples)) / 32768

dry, right = read("dry")
assert dry == right
tone = dry[8820:30870]
edges = [i for i in range(1, len(tone)) if tone[i-1] <= 0 < tone[i]]
hz = 44100 * (len(edges)-1) / (edges[-1] - edges[0])
assert 439.9 < hz < 440.1, hz
assert 0.035 < rms(dry, .2, .7) < .5
assert rms(dry, 1.3, 1.8) < 1e-4
left, right = read("eq")
assert rms(left, .3, .7) > 1.3 * rms(dry, .3, .7)
assert rms(right, .3, .7) < 1e-4
left, right = read("wet")
assert rms(right, .1, .4) > 2*rms(left, .1, .4)
assert rms(left, .7, 1.1) > .0005 and rms(right, .7, 1.1) > .0005
assert rms(left, 2.6, 2.9) < .0001 and left != right
comp = rms(read("comp")[0], .1, .5)
chord = rms(read("chord")[0], .1, .5)
assert 0 < comp < .8 * chord, (comp, chord)
print(f"Stereo render passed. Pitch {hz:.2f} Hz, compression {20*math.log10(chord/comp):.1f} dB.")
