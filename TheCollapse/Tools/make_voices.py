"""Records the spoken lines into Tools/sounds/voices. Only needed again if the words change; then run make_sounds.py.

The voices are Kokoro's (https://github.com/hexgrad/kokoro, Apache 2.0). Needs: pip install kokoro-onnx soundfile, and from
https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0 the files kokoro-v1.0.onnx and voices-v1.0.bin.
    python Tools/make_voices.py folder-with-those-two-files
"""
import os
import sys

import numpy as np
import soundfile
from kokoro_onnx import Kokoro

# Name: what to say, whose voice, and how fast. A pair of voices is a mix of the two.
LINES = {
    "WakesFemale": ("Where am I?", "bf_emma", 0.80),
    "WakesMale": ("Where the fuck am I?", "bm_george", 0.95),
    "Narrator": ("Welcome, to the dungeon. Best dig your way, to the exit.", "bm_lewis", 0.80)}

if __name__ == "__main__":
    folder = sys.argv[1]
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds", "voices")
    os.makedirs(out, exist_ok=True)
    speaker = Kokoro(os.path.join(folder, "kokoro-v1.0.onnx"), os.path.join(folder, "voices-v1.0.bin"))
    for name, (words, voice, speed) in LINES.items():
        sound, rate = speaker.create(words, voice=voice, speed=speed, lang="en-gb")
        loud = np.nonzero(np.abs(sound) > 0.01)[0]
        sound = sound[max(0, loud[0] - 600):loud[-1] + 2400]
        soundfile.write(os.path.join(out, name + ".wav"), sound / np.abs(sound).max() * 0.9, rate, subtype="PCM_16")
        print(name, round(len(sound) / rate, 2), "seconds")
