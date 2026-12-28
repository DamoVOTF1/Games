"""Makes every sound and piece of music in Content/Sounds from scratch. Needs numpy and scipy, and takes a few minutes.

It only has to run again if you change something in Tools/sounds:
    python Tools/make_sounds.py            everything
    python Tools/make_sounds.py Dig        only the sounds whose names start with Dig
"""
import os
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds"))
import effects
import music
import synth


def make(name):
    if name in effects.EFFECTS:
        x = effects.EFFECTS[name]()
        if name.startswith("Guest"):
            synth.save(name, x.mean(axis=1) if x.ndim == 2 else x, 24000)  # there are a lot of these, and the voices have nothing above that
        else:
            synth.save(name, x)
    elif name in effects.LOOPS:
        sound, rate = effects.LOOPS[name]
        synth.save(name, sound(), rate)
    else:
        synth.save(name, music.MUSIC[name](), 32000)
    return name


if __name__ == "__main__":
    names = [n for n in list(music.MUSIC) + list(effects.LOOPS) + list(effects.EFFECTS) if len(sys.argv) < 2 or n.startswith(sys.argv[1])]
    with ProcessPoolExecutor() as pool:
        for done in pool.map(make, names):
            print(done, flush=True)
