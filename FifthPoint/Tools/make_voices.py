"""Records what is said on the radio and on the mission board, in every Mission file, into Content/Voices. Run it again after changing any of the words.

The voices are Kokoro's (https://github.com/hexgrad/kokoro, Apache 2.0). Needs: pip install kokoro-onnx numpy scipy, and from
https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0 the files kokoro-v1.0.onnx and voices-v1.0.bin.
    python Tools/make_voices.py folder-with-those-two-files          every line
    python Tools/make_voices.py folder-with-those-two-files Stray   only the lines whose names start with Stray

A line may have Say as well as Text, when what is written would be read out wrongly. Write it the way somebody would say it, and not the way they
would write it down: it's, you're, and so on.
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
# Who sounds like whom, and how fast they talk. They are left to say it their own way, a whole thought at a time: cutting it into sentences, or doing
# anything to how the voice goes up and down, makes people sound as if they were reading
CAST = {
    "Sector Control": ("bf_emma", 1.0),
    "Alpha One": ("0.55 bm_lewis + 0.45 am_fenrir", 1.0),     # two people mixed: one of them alone is flat, and the other is Deck Control
    "Alpha Two": ("am_puck", 1.0),
    "Alpha Three": ("af_heart", 1.0),
    "Warthog": ("af_bella", 1.0),
    "Deck Control": ("am_fenrir", 1.0),
    "Captain Marsh": ("af_sarah", 0.96),
    "Lt Commander Oskker": ("bm_george", 0.98),
    "Fleet Control": ("bm_daniel", 0.98),
    "Gamma One": ("bf_isabella", 1.0),
    "Delta One": ("0.5 am_onyx + 0.5 am_echo", 1.0),
}
CLEAR = {"Alpha One"}     # whose headset is a better one: we hear more of him than of anybody
RATE = 24000
LINK = 16000        # nothing over the radio is higher than 4.8 kHz, so there is no need to keep more than this of it


def band(low, high, order=2):
    return signal.butter(order, (low, high), "bandpass", fs=RATE, output="sos")


def say(model, words, who):
    voice, speed = CAST[who]
    parts = [part.split() for part in voice.split(" + ")]
    british = parts[0][-1][0] == "b"
    if len(parts) > 1:
        voice = sum(float(share) * model.get_voice_style(name) for share, name in parts)
    a, rate = model.create(words, voice=voice, speed=speed, lang="en-gb" if british else "en-us")
    assert rate == RATE
    loud = np.where(np.abs(a) > 0.012 * np.abs(a).max())[0]
    a = np.concatenate([a[max(loud[0] - 1400, 0):loud[-1] + 2600]]).astype(float)
    a[:300] *= np.linspace(0, 1, 300)
    a[-1200:] *= np.linspace(1, 0, 1200)
    return a / max(np.abs(a).max(), 1e-6)


def radio(a, clear=False):
    """A good headset: a little thin, and next to no hiss. It is the person that matters, and not the radio."""
    a = signal.sosfilt(band(*((130, 6400) if clear else (230, 4800))), a)
    a = np.tanh(a / np.percentile(np.abs(a), 99) * (0.75 if clear else 1.1))
    return 0.62 * a / np.abs(a).max()


def room(a):
    """Somebody in the same room, on the deck of a ship: close, with a little of the room behind them."""
    a = a / max(np.abs(a).max(), 1e-6)
    a = signal.sosfilt(signal.butter(2, 85, "highpass", fs=RATE, output="sos"), a)
    a = a + 0.12 * signal.sosfilt(band(100, 260), a)
    a = np.concatenate([a, np.zeros(int(0.25 * RATE))])
    rng = np.random.default_rng(4)
    long = int(0.42 * RATE)
    tail = rng.normal(size=long) * np.exp(-np.arange(long) / (0.085 * RATE))
    tail = signal.sosfilt(band(260, 4200), tail)
    tail[:int(0.012 * RATE)] = 0
    wet = signal.fftconvolve(a, tail / np.sqrt((tail ** 2).sum()))[:len(a)]
    a = a + 0.06 * wet
    a = np.tanh(a / np.abs(a).max() * 1.3) / np.tanh(1.3)
    a[-600:] *= np.linspace(1, 0, 600)
    return a * 0.80


def save(name, a, rate, link):
    """Sixteen bits, but only the top thirteen of them are used. Nobody can hear the other three, and it zips to half the size without."""
    if link and rate != LINK:
        part = int(np.gcd(rate, LINK))
        a, rate = signal.resample_poly(a, LINK // part, rate // part), LINK
    with open(os.path.join(HERE, "Voices", name + ".voice"), "wb") as out:
        out.write(b"FPV1" + struct.pack("<II", rate, len(a)) + (np.round(np.clip(a, -1, 1) * 4000) * 8).astype("<i2").tobytes())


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
            a = say(model, words, key["Who"])
            a = radio(a, key["Who"] in CLEAR) if kind == "Line" else room(a)
            save(name, a, RATE, kind == "Line")
            print("%-10s %-20s %4.1f s  %s" % (name, key["Who"], len(a) / RATE, words), flush=True)
    for old in set(os.listdir(os.path.join(HERE, "Voices"))) - wanted:
        os.remove(os.path.join(HERE, "Voices", old))
        print("removed", old)
