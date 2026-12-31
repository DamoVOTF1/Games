"""Records what is said on the radio and on the mission board, in every Mission file, into Content/Voices. Run it again after changing any of the words.

The voices are Kokoro's (https://github.com/hexgrad/kokoro, Apache 2.0). Needs: pip install kokoro-onnx numpy scipy praat-parselmouth, and from
https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0 the files kokoro-v1.0.onnx and voices-v1.0.bin.
    python Tools/make_voices.py folder-with-those-two-files          every line
    python Tools/make_voices.py folder-with-those-two-files Stray   only the lines whose names start with Stray

A line may have Say as well as Text, when what is written would be read out wrongly, Pace for how fast (1 is as usual, and more is angrier),
and Gap for how long to wait after each sentence, in seconds.
"""
import glob
import os
import re
import struct
import sys

import numpy as np
import parselmouth
from kokoro_onnx import Kokoro
from parselmouth.praat import call
from scipy import signal

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content")
# Who sounds like whom. Each is a mixture of two of Kokoro's voices, so that nobody sounds like one of its own. Then how fast they talk,
# how high (1 is as it comes), and how much their voice goes up and down: people on a radio keep it level, and it carries better
CAST = {
    "Sector Control": ({"bf_emma": 0.6, "af_kore": 0.4}, 0.82, 0.95, 0.80),
    "Alpha One": ({"bm_george": 0.55, "am_michael": 0.45}, 0.90, 0.94, 0.85),
    "Alpha Two": ({"bm_lewis": 0.55, "am_eric": 0.45}, 0.90, 0.96, 0.75),
    "Alpha Three": ({"bf_alice": 0.45, "af_nova": 0.55}, 0.90, 0.95, 0.75),
    "Warthog": ({"bf_isabella": 0.55, "af_sarah": 0.45}, 0.90, 0.92, 0.75),
    "Deck Control": ({"bm_fable": 0.55, "am_liam": 0.45}, 0.92, 0.95, 0.80),
    "Captain Marsh": ({"bf_emma": 0.55, "af_bella": 0.45}, 0.79, 0.90, 0.85),
    "Lt Commander Oskker": ({"bm_daniel": 0.55, "am_onyx": 0.45}, 0.84, 0.95, 0.85),
}
CAST["Ruairi M"] = CAST["Alpha One"]
RATE = 24000


def band(low, high, order=2):
    return signal.butter(order, (low, high), "bandpass", fs=RATE, output="sos")


def level(a, high, swing):
    """The same words at another height, and going up and down more or less than they did."""
    sound = parselmouth.Sound(a.astype(float), RATE)
    work = call(sound, "To Manipulation", 0.01, 70, 400)
    tier = call(work, "Extract pitch tier")
    count = call(tier, "Get number of points")
    if count < 3:
        return a
    at = [(call(tier, "Get time from index", i + 1), call(tier, "Get value at index", i + 1)) for i in range(count)]
    middle = float(np.median([f for _, f in at]))
    call(tier, "Remove points between", 0, sound.duration)
    for t, f in at:
        call(tier, "Add point", t, middle * high * (f / middle) ** swing)
    call([tier, work], "Replace pitch tier")
    return call(work, "Get resynthesis (overlap-add)").values[0]


def say(model, words, who, pace, gap, short):
    """One sentence at a time, each of them finished before the next begins, which is most of what makes somebody sound as if they mean it."""
    mixed, speed, high, swing = CAST[who]
    voice = sum(model.get_voice_style(name) * share for name, share in mixed.items())
    out = []
    for one in re.findall(r"[^.!?]+[.!?]*", words):
        one = one.strip()
        if not one:
            continue
        a, rate = model.create(one, voice=voice, speed=speed * pace, lang="en-gb")
        assert rate == RATE
        loud = np.where(np.abs(a) > 0.012 * np.abs(a).max())[0]
        a = np.concatenate([np.zeros(240), a[max(loud[0] - 2200, 0):loud[-1] + 1800]])
        # Anger is higher, and goes up and down more
        a = level(a, high * (1 + 0.45 * max(0, pace - 1)), swing + 1.6 * max(0, pace - 1))
        a = a / max(np.abs(a).max(), 1e-6)
        # Every word at much the same strength
        size = np.sqrt(signal.sosfiltfilt(signal.butter(2, 6, fs=RATE, output="sos"), a * a).clip(1e-5))
        a = a / (size + 0.10) * 0.30
        a[:1500] *= np.linspace(0, 1, 1500) ** 2
        a[-900:] *= np.linspace(1, 0, 900)
        out += [a, np.zeros(int(RATE * (gap or (0.20 if one[-1] in "!?" and pace > 1 else short))))]
    return np.concatenate(out[:-1])


def radio(a):
    """Through a headset and out of a small speaker: no bottom, no top, pushed hard, and the channel left open for a moment before and after."""
    a = np.concatenate([np.zeros(int(0.10 * RATE)), a, np.zeros(int(0.16 * RATE))])
    a = signal.sosfilt(band(320, 4000, 4), a)
    # What a headset does to a voice: a hump where the consonants are
    a = a + 0.7 * signal.sosfilt(band(1500, 3400), a)
    a = a / np.percentile(np.abs(a[np.abs(a) > 1e-4]), 97)
    a = np.tanh(a * 1.9) / np.tanh(1.9)
    a = signal.sosfilt(band(300, 4300, 3), a)
    a = a / np.abs(a).max()
    rng = np.random.default_rng(len(a))
    hiss = signal.sosfilt(band(700, 4200), rng.normal(size=len(a)))
    a = 0.66 * a + 0.012 * hiss
    # The switch, at each end
    for at in (0, len(a) - 260):
        a[at:at + 200] += 0.10 * rng.normal(size=200) * np.exp(-np.arange(200) / 45)
    edge = int(0.004 * RATE)
    a[:edge] *= np.linspace(0, 1, edge)
    a[-edge:] *= np.linspace(1, 0, edge)
    return a


def room(a):
    """Somebody in the same room, on the deck of a ship: close, with a little of the room behind them."""
    a = a / max(np.abs(a).max(), 1e-6)
    a = signal.sosfilt(signal.butter(2, 85, "highpass", fs=RATE, output="sos"), a)
    a = a + 0.30 * signal.sosfilt(band(100, 260), a) + 0.25 * signal.sosfilt(band(2200, 4200), a)
    a = np.concatenate([a, np.zeros(int(0.25 * RATE))])
    rng = np.random.default_rng(4)
    long = int(0.42 * RATE)
    tail = rng.normal(size=long) * np.exp(-np.arange(long) / (0.085 * RATE))
    tail = signal.sosfilt(band(260, 4200), tail)
    tail[:int(0.012 * RATE)] = 0
    wet = signal.fftconvolve(a, tail / np.sqrt((tail ** 2).sum()))[:len(a)]
    a = a + 0.10 * wet
    a = np.tanh(a / np.abs(a).max() * 1.3) / np.tanh(1.3)
    a[-600:] *= np.linspace(1, 0, 600)
    return a * 0.80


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
            words, voice = key.get("Say", key["Text"]), str(CAST[key["Who"]])
            wanted.add(name + ".voice")
            if name in done:
                assert done[name] == (words, voice), name + " means two different things"
                continue
            done[name] = (words, voice)
            if len(sys.argv) > 2 and not name.startswith(tuple(sys.argv[2:])):
                continue
            a = say(model, words, key["Who"], float(key.get("Pace", 1)), float(key.get("Gap", 0)), 0.30 if kind == "Line" else 0.45)
            a = radio(a) if kind == "Line" else room(a)
            with open(os.path.join(HERE, "Voices", name + ".voice"), "wb") as out:
                out.write(b"FPV1" + struct.pack("<II", RATE, len(a)) + (np.clip(a, -1, 1) * 32000).astype("<i2").tobytes())
            print("%-10s %-20s %4.1f s  %s" % (name, key["Who"], len(a) / RATE, words), flush=True)
    for old in set(os.listdir(os.path.join(HERE, "Voices"))) - wanted:
        os.remove(os.path.join(HERE, "Voices", old))
        print("removed", old)
