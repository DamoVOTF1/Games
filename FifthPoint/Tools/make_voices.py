"""Records what is said on the radio and on the mission board, in every Mission file, into Content/Voices. Run it again after changing any of the words.

The voices are Kokoro's (https://github.com/hexgrad/kokoro, Apache 2.0). Needs: pip install kokoro-onnx numpy scipy, and from
https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0 the files kokoro-v1.0.onnx and voices-v1.0.bin.
    python Tools/make_voices.py folder-with-those-two-files          every line
    python Tools/make_voices.py folder-with-those-two-files Stray   only the lines whose names start with Stray

A line may have Say as well as Text, when what is written would be read out wrongly, and Pace for how fast: 1 is as usual.
"""
import glob
import os
import re
import struct
import sys

import numpy as np
from kokoro_onnx import Kokoro
from scipy import signal

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content")
# Who sounds like whom, and how fast they talk
CAST = {"Point Control": ("bf_lily", 1.02), "Alpha One": ("bm_george", 1.06), "Ruairi M": ("bm_george", 1.06), "Alpha Two": ("bm_lewis", 1.02), "Alpha Three": ("bf_alice", 1.04), "Warthog": ("bf_isabella", 1.04),
        "Deck Control": ("bm_fable", 1.05), "Commander Vane": ("bf_emma", 0.98), "Captain Marsh": ("bf_isabella", 0.96), "Lt Commander Oskker": ("bm_daniel", 1.0)}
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


def room(a):
    """Somebody in the same room, on the deck of a ship: close, with a little of the room behind them."""
    a = a / max(np.abs(a).max(), 1e-6)
    a = signal.sosfilt(signal.butter(2, 85, "highpass", fs=RATE, output="sos"), a)
    a = a + 0.22 * signal.sosfilt(signal.butter(2, (120, 260), "bandpass", fs=RATE, output="sos"), a)
    rng = np.random.default_rng(4)
    long = int(0.42 * RATE)
    tail = rng.normal(size=long) * np.exp(-np.arange(long) / (0.085 * RATE))
    tail = signal.sosfilt(signal.butter(2, (260, 4200), "bandpass", fs=RATE, output="sos"), tail)
    tail[:int(0.012 * RATE)] = 0
    wet = signal.fftconvolve(a, tail / np.sqrt((tail ** 2).sum()))
    a = np.concatenate([a, np.zeros(len(wet) - len(a))]) + 0.13 * wet
    a = np.tanh(a / np.abs(a).max() * 1.5) / np.tanh(1.5)
    return a[:int(len(a) - 0.12 * RATE)] * 0.80


if __name__ == "__main__":
    model = Kokoro(os.path.join(sys.argv[1], "kokoro-v1.0.onnx"), os.path.join(sys.argv[1], "voices-v1.0.bin"))
    os.makedirs(os.path.join(HERE, "Voices"), exist_ok=True)
    done, wanted = {}, set()
    for file in sorted(glob.glob(os.path.join(HERE, "Tuning", "Mission*.ini"))):
        for block in re.split(r"^(?=\[)", open(file, encoding="utf-8").read(), flags=re.M):
            head = re.match(r"\[(Line|Page) (.+?)\]", block)
            if not head:
                continue
            kind, name = head.groups()
            key = dict(re.findall(r"^(\w+) = (.*?)\s*$", block, re.M))
            words, (voice, speed) = key.get("Say", key["Text"]), CAST[key["Who"]]
            wanted.add(name + ".voice")
            if name in done:
                assert done[name] == (words, voice), name + " means two different things"
                continue
            done[name] = (words, voice)
            if len(sys.argv) > 2 and not name.startswith(tuple(sys.argv[2:])):
                continue
            a, rate = model.create(words, voice=voice, speed=speed * float(key.get("Pace", 1)), lang="en-gb")
            assert rate == RATE
            loud = np.where(np.abs(a) > 0.01)[0]
            a = np.concatenate([a[max(loud[0] - 1200, 0):loud[-1] + 2400]])
            a = radio(a) if kind == "Line" else room(a)
            with open(os.path.join(HERE, "Voices", name + ".voice"), "wb") as out:
                out.write(b"FPV1" + struct.pack("<II", RATE, len(a)) + (np.clip(a, -1, 1) * 32000).astype("<i2").tobytes())
            print("%-10s %-20s %4.1f s  %s" % (name, key["Who"], len(a) / RATE, words), flush=True)
    for old in set(os.listdir(os.path.join(HERE, "Voices"))) - wanted:
        os.remove(os.path.join(HERE, "Voices", old))
        print("removed", old)
