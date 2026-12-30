"""Records what is said on the radio in Mission01.ini into Content/Voices. Run it again after changing any of the words.

The voices are Kokoro's (https://github.com/hexgrad/kokoro, Apache 2.0). Needs: pip install kokoro-onnx numpy scipy, and from
https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0 the files kokoro-v1.0.onnx and voices-v1.0.bin.
    python Tools/make_voices.py folder-with-those-two-files          every line
    python Tools/make_voices.py folder-with-those-two-files Stray   only the lines whose names start with Stray
"""
import os
import re
import struct
import sys

import numpy as np
from kokoro_onnx import Kokoro
from scipy import signal

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content")
# Who sounds like whom, and how fast they talk
CAST = {"Point Control": ("bf_emma", 1.04), "Alpha One": ("bm_george", 1.06), "Alpha Two": ("bm_lewis", 1.02), "Alpha Three": ("bf_alice", 1.04), "Warthog": ("bf_isabella", 1.04), "Deck Control": ("bm_fable", 1.05)}
RATE = 24000


def radio(a):
    """Squeezed through a small speaker, with a little crackle under it."""
    a = a / max(np.abs(a).max(), 1e-6)
    low = signal.butter(3, (330, 3500), "bandpass", fs=RATE, output="sos")
    a = signal.sosfilt(low, a)
    a = a / np.abs(a).max()
    a = np.tanh(a * 3.0) / np.tanh(3.0)
    rng = np.random.default_rng(len(a))
    hiss = signal.sosfilt(signal.butter(2, (900, 5200), "bandpass", fs=RATE, output="sos"), rng.normal(size=len(a)))
    a = 0.62 * a + 0.010 * hiss
    edge = int(0.02 * RATE)
    a[:edge] *= np.linspace(0, 1, edge)
    a[-edge:] *= np.linspace(1, 0, edge)
    return a


if __name__ == "__main__":
    text = open(os.path.join(HERE, "Tuning", "Mission01.ini"), encoding="utf-8").read()
    lines = re.findall(r"^\[Line (.+?)\]\s*\nWho = (.+?)\s*\nText = (.+?)\s*$", text, re.M)
    model = Kokoro(os.path.join(sys.argv[1], "kokoro-v1.0.onnx"), os.path.join(sys.argv[1], "voices-v1.0.bin"))
    os.makedirs(os.path.join(HERE, "Voices"), exist_ok=True)
    for name, who, words in lines:
        if len(sys.argv) > 2 and not name.startswith(tuple(sys.argv[2:])):
            continue
        voice, speed = CAST[who]
        a, rate = model.create(words, voice=voice, speed=speed, lang="en-gb")
        assert rate == RATE
        loud = np.where(np.abs(a) > 0.01)[0]
        a = radio(np.concatenate([a[max(loud[0] - 1200, 0):loud[-1] + 2400]]))
        with open(os.path.join(HERE, "Voices", name + ".voice"), "wb") as out:
            out.write(b"FPV1" + struct.pack("<II", RATE, len(a)) + (np.clip(a, -1, 1) * 32000).astype("<i2").tobytes())
        print("%-10s %-14s %4.1f s  %s" % (name, who, len(a) / RATE, words), flush=True)
