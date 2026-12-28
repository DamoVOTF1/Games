"""Films spells, to look at without Unreal: python3 Tools/effects/film.py <where> <spell or scene> ... Needs g++ and OpenCV.

Makes a sheet of moments, <where>/<spell>.png, and with GIF=1 a moving picture as well. Besides spells there are Staff, Burning, Frozen and Coals.
"""
import os
import subprocess
import sys

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.join(HERE, "..", "..")
SOURCE = os.path.join(GAME, "Source", "TheCollapse")
WIDE, HIGH = 800, 500


def linear(a):
    return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)


def pictures(out):
    names = [n[:-4] for n in os.listdir(os.path.join(GAME, "Content", "Textures")) if n.startswith("Fx_")] + ["StoneFloor", "StoneRock"]
    with open(out, "wb") as f:
        f.write(np.int32(len(names)).tobytes())
        for n in names:
            a = cv2.imread(os.path.join(GAME, "Content", "Textures", n + ".png"), -1)
            a = a if a.shape[2] == 4 else np.dstack([a, np.full(a.shape[:2], 255, np.uint8)])
            a = a.astype(np.float32) / 255
            f.write(n.encode().ljust(64, b"\0") + np.int32(a.shape[0]).tobytes())
            f.write(np.dstack([linear(a[..., 2::-1]), a[..., 3]]).astype(np.float32).tobytes())


def developed(raw):
    """Bloom, and the film curve that Unreal puts over everything."""
    bright = np.clip(raw - 1.0, 0, 12)
    small = cv2.resize(bright, (WIDE // 4, HIGH // 4), interpolation=cv2.INTER_AREA)
    glow = sum(w * cv2.GaussianBlur(small, (0, 0), s) for w, s in ((0.14, 2), (0.10, 6), (0.07, 16)))
    x = (raw + cv2.resize(glow, (WIDE, HIGH), interpolation=cv2.INTER_LINEAR)) * 0.85
    grey = x @ np.array([0.27, 0.67, 0.06], np.float32)
    x = x * 0.93 + grey[..., None] * 0.07
    x = np.clip(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)
    return (x[..., ::-1] ** (1 / 2.2) * 255).astype(np.uint8)


def main(where, scenes):
    os.makedirs(where, exist_ok=True)
    tool, packed = os.path.join(where, "show"), os.path.join(where, "pictures.bin")
    pictures(packed)
    rules = [os.path.join(SOURCE, d, f) for d in ("Rules", "MapDesign", "Economy", "Characters", "Gameplay", "Effects") for f in sorted(os.listdir(os.path.join(SOURCE, d))) if f.endswith(".cpp")]
    objects, jobs = [], []
    newest = max(os.path.getmtime(os.path.join(p, f)) for p, _, fs in os.walk(SOURCE) for f in fs if f.endswith(".h"))
    for f in rules:
        o = os.path.join(where, os.path.basename(f) + ".o"); objects.append(o)
        if not os.path.exists(o) or os.path.getmtime(o) < max(newest, os.path.getmtime(f)):
            jobs.append(["g++", "-std=c++20", "-O2", "-c", "-I" + SOURCE, f, "-o", o])
    while jobs:
        now, jobs = jobs[:2], jobs[2:]
        for p in [subprocess.Popen(j) for j in now]:
            if p.wait():
                sys.exit("did not compile")
    subprocess.check_call(["g++", "-std=c++20", "-O3", "-march=native", "-ffast-math", "-fopenmp", "-w", "-I" + SOURCE, '-DCONTENT="' + os.path.abspath(os.path.join(GAME, "Content")) + '"', os.path.join(HERE, "show.cpp"), *objects, "-o", tool])
    rate, seconds = 30, float(os.environ.get("SECONDS_", 2.6))
    for scene in scenes:
        raw = os.path.join(where, scene + ".raw")
        subprocess.check_call([tool, scene, packed, raw, str(WIDE), str(HIGH), str(rate), str(seconds)])
        frames = np.fromfile(raw, np.float32).reshape(-1, HIGH, WIDE, 3); os.remove(raw)
        shown = [developed(f) for f in frames]
        picks = [int(x) for x in os.environ.get("PICKS", "8,12,16,20,26,32,42,60").split(",")]
        rows = [cv2.resize(shown[min(p, len(shown) - 1)], (600, 375), interpolation=cv2.INTER_AREA) for p in picks]
        half = (len(rows) + 1) // 2
        sheet = np.vstack([np.hstack(rows[:half]), np.hstack(rows[half:])])
        cv2.putText(sheet, scene, (16, 34), cv2.FONT_HERSHEY_SIMPLEX, 1, (255, 255, 255), 2)
        cv2.imwrite(os.path.join(where, scene + ".png"), sheet)
        if os.environ.get("KEEP"):
            np.save(os.path.join(where, scene + ".npy"), np.stack(shown))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:])
