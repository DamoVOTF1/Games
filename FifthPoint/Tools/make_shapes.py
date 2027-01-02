"""What every ship is when it runs into something: how heavy it is, and for the small ones a handful of balls that fill out the model. The big ones have
walls instead (Content/Models/*.wall). Writes Content/Tuning/Shapes.ini. Run it again when a small ship has been changed.

    python Tools/make_shapes.py
"""
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "preview"))
HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content")

# Tonnes, and how many balls
SMALL = {"Ulysses": (14, 15), "Chiron": (16, 14), "Odysseus": (42, 16), "Hydra": (70, 16), "Hermes": (24, 12), "Iris": (30, 12), "Buoy": (3, 10), "Drone": (2, 10), "Torpedo": (4, 14)}


def read(name):
    with open(os.path.join(HERE, "Models", name + ".ship"), "rb") as f:
        assert f.read(4) == b"FPS3"
        nv, nf = np.frombuffer(f.read(8), "<u4")
        raw = np.frombuffer(f.read(nv * 44), "u1").reshape(44, nv).T
        at = np.frombuffer(raw[:, :12].tobytes(), "<f4").reshape(-1, 3).astype(float)
        return at, np.cumsum(np.frombuffer(f.read(nf * 12), "<i4")).reshape(-1, 3)


def balls(name, many, rng):
    at, faces = read(name)
    a, b, c = at[faces[:, 0]], at[faces[:, 1]], at[faces[:, 2]]
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    pick = rng.choice(len(faces), 9000, p=area / area.sum())
    u, v = rng.random((2, 9000, 1))
    u, v = np.where(u + v > 1, 1 - u, u), np.where(u + v > 1, 1 - v, v)
    p = a[pick] + u * (b[pick] - a[pick]) + v * (c[pick] - a[pick])
    # Left and right are the same, so only one side is worked out and the other is its mirror
    half = np.abs(p * [0, 1, 0]) + p * [1, 0, 1]
    k = many // 2
    mid = half[rng.choice(len(half), k, replace=False)]
    for _ in range(60):
        near = np.argmin(((half[:, None] - mid[None]) ** 2).sum(2), 1)
        mid = np.array([half[near == i].mean(0) if (near == i).any() else mid[i] for i in range(k)])
    out = []
    for i in range(k):
        mine = half[near == i]
        if len(mine) < 20:
            continue
        r = float(np.percentile(np.linalg.norm(mine - mid[i], axis=1), 72))
        out.append((*mid[i], r))
        if mid[i][1] > 0.25 * r:
            out.append((mid[i][0], -mid[i][1], mid[i][2], r))
    out = np.array(out)
    far = np.min(np.linalg.norm(p[:, None] - out[None, :, :3], axis=2) - out[None, :, 3], 1)
    low, high = (out[:, :3] - out[:, 3:]).min(0), (out[:, :3] + out[:, 3:]).max(0)
    print("%-9s %2d balls. %.0f%% of it is inside them, the rest sticks out %.2f m on average. Model %s to %s, balls %s to %s" % (name, len(out), 100 * (far < 0).mean(), far[far > 0].mean(), at.min(0).round(1), at.max(0).round(1), low.round(1), high.round(1)))
    return out


def weight(name):
    """A ship is mostly air. About a tenth of a tonne for each cubic metre that her hull goes round."""
    raw = open(os.path.join(HERE, "Models", name + ".wall"), "rb").read()
    v = np.frombuffer(raw[8:], "<f4").reshape(-1, 3, 3).astype(float)
    full = abs(np.einsum("ij,ij->i", v[:, 0], np.cross(v[:, 1], v[:, 2])).sum() / 6)
    box = np.prod(v.reshape(-1, 3).max(0) - v.reshape(-1, 3).min(0))
    return max(200.0, 0.1 * float(np.clip(full, 0.08 * box, 0.6 * box)))


if __name__ == "__main__":
    rng = np.random.default_rng(5)
    text = ["; What every ship is when it runs into something. Made by Tools/make_shapes.py, which is where to change it.",
            "; Mass is in tonnes. Balls are x, y, z and how big, in metres, one after another: only the small ships have them. The big ones have walls, in Models.", ""]
    for name, (mass, many) in SMALL.items():
        text += ["[%s]" % name, "Mass = %d" % mass, "Balls = " + ", ".join("%.2f" % x for one in balls(name, many, rng) for x in one), ""]
    for file in sorted(os.listdir(os.path.join(HERE, "Models"))):
        if file.endswith(".wall"):
            tonnes = weight(file[:-5])
            text += ["[%s]" % file[:-5], "Mass = %d" % float("%.2g" % tonnes), ""]
    open(os.path.join(HERE, "Tuning", "Shapes.ini"), "w", encoding="utf-8").write("\n".join(text))
