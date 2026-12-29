"""Paints the ground of each circuit, and the small pictures the game needs, into Content/Textures.

Needs numpy, scipy and Pillow, and describe_tracks from Tests (see README). Usage: python Tools/make_ground.py [AlderPark] [SaltHarbour] [Small]

The picture covers 264 by 132 metres with the middle of the circuit in the middle of it. Red, green and blue are the colour,
and the last channel is how rough it is: dark is wet, or painted. The cars line up under a camera close to the ground, so there
is a second and much finer picture of only that part. Where it goes is written in Grid_*.ini beside it.
"""
import json
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter, map_coordinates, zoom
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
OUT = os.path.join(ROOT, "Content", "Textures")


def view(cx, cy, wide, high, w):
    """Which part of the ground is being painted, in metres, and how many dots across the picture is."""
    global CX, CY, WIDE, HIGH, W, H, PER
    CX, CY, WIDE, HIGH, W, H, PER = cx, cy, wide, high, w, int(round(w * high / wide)), w / wide


view(0.0, 0.0, 264.0, 132.0, 4096)


def ini(area):
    out, section = {}, ""
    for line in open(os.path.join(ROOT, "Content", "Tuning", area + ".ini")):
        line = line.split(";")[0].strip()
        if line.startswith("["):
            section = line[1:-1]
        elif "=" in line:
            k, v = line.split("=", 1)
            out[section, k.strip()] = v.strip()
    return out


def numbers(text):
    return [float(x) for x in text.split(",")]


def noise(cell, seed):
    """Smooth blotches about this many metres across, between -1 and 1 or so."""
    shape = (H, W)
    n = max(1.0, cell * PER)
    dice = np.random.default_rng(seed)
    small = dice.normal(size=(int(shape[0] / n) + 4, int(shape[1] / n) + 4)).astype(np.float32)
    big = zoom(small, (shape[0] / (small.shape[0] - 3), shape[1] / (small.shape[1] - 3)), order=3 if n > 2 else 1)[:shape[0], :shape[1]]
    return np.clip(big, -2.5, 2.5)


def step(edge, v, soft=None):
    """0 on one side of an edge and 1 on the other, without jagged pixels."""
    soft = soft or 0.5 / PER
    return np.clip((v - edge) / (2 * soft) + 0.5, 0, 1)


def smooth(lo, hi, v):
    t = np.clip((v - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


class Canvas:
    def __init__(self, colour, rough):
        self.c = np.ones((H, W, 3), np.float32) * np.array(colour, np.float32)
        self.r = np.full((H, W), rough, np.float32)

    def lay(self, mask, colour, rough=None):
        m = np.clip(mask, 0, 1).astype(np.float32)
        for k in range(3):
            tint = np.asarray(colour, np.float32)
            self.c[..., k] += (tint[..., k] - self.c[..., k]) * m
        if rough is not None:
            self.r += (rough - self.r) * m

    def shade(self, amount):
        self.c *= (1 + np.asarray(amount, np.float32))[..., None]

    def save(self, name):
        rgba = np.dstack([np.clip(self.c, 0, 1), np.clip(self.r, 0, 1)])
        Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + ".png"), optimize=True)


def words(text, x, y, turn, tall, spread=1.0):
    """Letters lying on the ground, as a mask."""
    img = Image.new("L", (W, H), 0)
    font = ImageFont.truetype(os.path.join(ROOT, "Content", "Fonts", "SairaCondensed-ExtraBold.ttf"), int(tall * PER * 1.35))
    box = font.getbbox(text)
    tile = Image.new("L", (box[2] - box[0] + 8, box[3] - box[1] + 8), 0)
    ImageDraw.Draw(tile).text((4 - box[0], 4 - box[1]), text, font=font, fill=255)
    tile = tile.rotate(-turn, expand=True, resample=Image.BICUBIC)
    img.paste(tile, (int((x - CX + WIDE / 2) * PER - tile.width / 2), int((y - CY + HIGH / 2) * PER - tile.height / 2)))
    return np.asarray(img, np.float32) / 255


# The colours of each kind of place. Mown is the ground beside the road, in two shades, and rock is what shows where it is steep.
PLACES = {
    "Park": dict(mown=((0.345, 0.500, 0.180), (0.420, 0.575, 0.225)), sand=(0.780, 0.690, 0.520), kerb=((0.800, 0.140, 0.130), (0.930, 0.925, 0.900)), foot=(0.26, 0.27, 0.20), words=(0.62, 0.70, 0.36),
                 rock=((0.46, 0.39, 0.29), (0.36, 0.31, 0.23), (0.55, 0.48, 0.37)), tarmac=(0.300, 0.302, 0.312), pad=(0.665, 0.610, 0.495)),
    "Quay": dict(mown=None, sand=None, kerb=((0.060, 0.440, 0.480), (0.930, 0.925, 0.900)), foot=(0.30, 0.30, 0.29), words=(0.93, 0.92, 0.88),
                 rock=((0.66, 0.58, 0.45), (0.58, 0.50, 0.39), (0.74, 0.66, 0.53)), tarmac=(0.318, 0.316, 0.318), pad=(0.665, 0.610, 0.495)),
    "Desert": dict(mown=((0.735, 0.515, 0.345), (0.770, 0.555, 0.380)), sand=(0.870, 0.700, 0.490), kerb=((0.860, 0.360, 0.090), (0.940, 0.915, 0.860)), foot=(0.42, 0.28, 0.19), words=(0.93, 0.80, 0.62),
                   rock=((0.640, 0.320, 0.195), (0.520, 0.245, 0.150), (0.770, 0.470, 0.300)), tarmac=(0.330, 0.318, 0.312), pad=(0.700, 0.520, 0.370)),
    "Snow": dict(mown=((0.820, 0.865, 0.925), (0.880, 0.915, 0.960)), sand=(0.740, 0.800, 0.880), kerb=((0.100, 0.270, 0.640), (0.950, 0.950, 0.960)), foot=(0.52, 0.57, 0.64), words=(0.60, 0.70, 0.82),
                 rock=((0.400, 0.415, 0.450), (0.320, 0.335, 0.370), (0.500, 0.515, 0.550)), tarmac=(0.262, 0.270, 0.290), pad=(0.620, 0.650, 0.690)),
}


def paint(area, close=False):
    print("Painting", area, "close up" if close else "")
    tune, race = ini(area), ini("Race")
    tool = os.environ.get("DESCRIBE", os.path.join(ROOT, "Tests", "build", "describe_tracks"))
    d = json.loads(subprocess.run([tool, area], capture_output=True, text=True, check=True).stdout)
    if close:
        # From in front of pole back past the last car, and across to the pit boxes
        spot = lambda s, k: d[k][int((s % d["lap"]) / d["lap"] * len(d["x"]))]
        cx, cy, up, side = spot(-15.0, "x"), spot(-15.0, "y"), spot(-15.0, "wx"), d["pits"]["side"]
        assert abs(up) > 0.999, "the start straight has to go straight across the screen"
        cy += 2.5 * side * up
        view(cx, cy, 64.0, 24.0, 4096)
    else:
        view(0.0, 0.0, 264.0, 132.0, 4096)
    fine = 6
    lap, half, kerb = d["lap"], d["half"], d["kerb"]
    n = len(d["x"])
    at = np.arange(n * fine) / fine
    wrap = lambda key: np.interp(at, np.arange(n + 1), np.r_[d[key], d[key][0]]).astype(np.float32)
    mx, my, wx, wy = (wrap(k) for k in ("x", "y", "wx", "wy"))
    X, Y = np.meshgrid((np.arange(W) + 0.5) / PER - WIDE / 2 + CX, (np.arange(H) + 0.5) / PER - HIGH / 2 + CY)
    X, Y = X.astype(np.float32), Y.astype(np.float32)
    # What is up on a bridge is not on the ground.
    aloft = wrap("deck") > 0.5
    _, near = cKDTree(np.c_[np.where(aloft, 1e5, mx), my]).query(np.c_[X.ravel(), Y.ravel()], workers=-1)
    near = near.reshape(H, W).astype(np.int32)
    D = (X - mx[near]) * -wy[near] + (Y - my[near]) * wx[near]
    S = near / (n * fine) * lap + ((X - mx[near]) * wx[near] + (Y - my[near]) * wy[near])
    if aloft.any():
        # Nor does the road go on past where the bridge starts.
        beyond = np.abs((X - mx[near]) * wx[near] + (Y - my[near]) * wy[near]) > 0.35
        ends = aloft | np.roll(aloft, 2) | np.roll(aloft, -2)
        D = np.where(beyond & ends[near], 1e3 * np.sign(D), D)
    far = np.abs(D)
    right = D > 0
    pick = lambda a, b: np.where(right, wrap(b)[near], wrap(a)[near])
    wall, kerbs, gravel = pick("left", "right"), pick("kerbleft", "kerbright"), pick("gravelleft", "gravelright")
    line, bend = wrap("line")[near], wrap("bend")[near]
    inside = step(-half, -far)
    style = tune["Paint", "Style"]
    park, place = style != "Quay", PLACES[style]
    # How high it is and how steep. The heights are a metre apart.
    land = np.array(d["land"], np.float32).reshape(153, 281)
    high = np.empty((H, W), np.float32)
    for row in range(0, H, 128):
        high[row:row + 128] = map_coordinates(land, [Y[row:row + 128] + 76, X[row:row + 128] + 140], order=3, mode="nearest")
    down, along_x = np.gradient(high, 1 / PER)
    steep = np.hypot(down, along_x)
    speck = noise(0.07, 1)
    grit = noise(0.16, 2)
    blot = noise(3.0, 3)
    broad = noise(16.0, 4)

    # ---- The land
    if style == "Desert":
        g = Canvas((0.800, 0.600, 0.415), 0.95)
        g.lay(smooth(-0.6, 0.9, broad + 0.4 * blot) * 0.7, (0.865, 0.675, 0.480))
        g.lay(smooth(0.7, 1.9, noise(2.4, 9) - 0.4 * broad) * 0.55, (0.690, 0.440, 0.285))
        ripple = np.sin((X * 0.5 + Y) * 2 * np.pi / 1.7 + 2.2 * noise(5.0, 12) + 0.8 * blot)
        g.shade(ripple * 0.022 * smooth(-0.5, 0.8, broad) + speck * 0.050 + grit * 0.050)
        stones = noise(0.22, 31) > 2.05
        g.lay(gaussian_filter(stones.astype(np.float32), 0.6) * 1.2, (0.52, 0.33, 0.23))
        # Tracks where the machines have been about
        for k in range(5):
            line_ = np.abs((X * np.sin(k * 1.3 + 0.4) + Y * np.cos(k * 1.3 + 0.4)) - (k * 17 - 34) - 3 * np.sin(X * 0.05 + k))
            g.lay((np.exp(-((line_ - 0.9) / 0.22) ** 2) * 0.22), (0.60, 0.41, 0.28))
    elif style == "Snow":
        g = Canvas((0.905, 0.930, 0.965), 0.62)
        g.lay(smooth(-0.4, 1.2, broad + 0.35 * blot) * 0.55, (0.835, 0.880, 0.940))
        g.lay(smooth(0.8, 1.9, noise(3.4, 9)) * 0.5, (0.960, 0.970, 0.985))
        g.shade(np.sin((X + Y * 0.35) * 2 * np.pi / 3.1 + 2.5 * noise(6.0, 12)) * 0.010 + speck * 0.018 + grit * 0.018)
        # Skiers have been this way
        for k in range(7):
            c0 = k * 23 - 70
            for side in (-0.35, 0.35):
                away_ = np.abs(X - c0 - 7 * np.sin(Y * 0.16 + k * 2.0) - side)
                g.lay(np.exp(-(away_ / 0.10) ** 2) * 0.55, (0.72, 0.79, 0.88))
    elif park:
        g = Canvas((0.355, 0.475, 0.185), 0.93)
        meadow = smooth(-0.6, 0.9, broad + 0.35 * blot)
        g.lay(meadow * 0.75, (0.440, 0.520, 0.235))
        g.lay(smooth(0.9, 1.9, noise(1.1, 9) + 0.5 * broad) * 0.55, (0.560, 0.565, 0.300))
        g.lay(smooth(0.6, 1.8, noise(0.5, 10) - 0.4 * broad) * 0.45, (0.260, 0.380, 0.145))
        g.shade(speck * 0.050 + grit * 0.045)
        # Daisies
        flowers = (noise(0.13, 31) > 2.15) & (noise(5, 32) > 0.4) & (far > wall + 1.0)
        g.lay(gaussian_filter(flowers.astype(np.float32), 0.7) * 1.6, (0.93, 0.92, 0.84))
    if park:
        # Mown in stripes, up to the walls and a bit past them. In the desert it is packed flat, and in the snow it is groomed.
        mown = step(-(wall + 1.0), -far, 0.15)
        stripes = 0.5 + 0.5 * np.clip(np.sin(S * 2 * np.pi / 7.0) * 8, -1, 1)
        g.lay(mown * 0.85, place["mown"][0])
        g.lay(mown * stripes * 0.75, place["mown"][1])
        g.shade(mown * (speck * 0.05 + grit * 0.03))
    if style == "Quay":
        g = Canvas((0.700, 0.655, 0.570), 0.85)
        slab = 3.0
        tint = np.random.default_rng(5).normal(size=(200, 200)).astype(np.float32)
        g.shade(tint[((Y + 100) / slab).astype(int) % 200, ((X + 200) / slab).astype(int) % 200] * 0.022)
        g.lay(smooth(0.2, 1.8, broad + 0.6 * blot) * 0.45, (0.600, 0.560, 0.490))
        g.shade(speck * 0.030 + grit * 0.030)
        seam = np.minimum(np.abs((X + 200) % slab - slab / 2), np.abs((Y + 200) % slab - slab / 2))
        joint = step(slab / 2 - 0.035, np.maximum(np.abs((X + 200) % slab - slab / 2), np.abs((Y + 200) % slab - slab / 2)))
        g.lay(joint * 0.45, (0.44, 0.40, 0.34))
        g.lay(smooth(1.5, 2.4, noise(0.9, 41)) * 0.35, (0.33, 0.32, 0.31))

    asphalt = np.dstack([np.full((H, W), v, np.float32) for v in ((0.345, 0.345, 0.352) if park else (0.365, 0.360, 0.355))]) * (1 + speck * 0.05 + grit * 0.04 + blot * 0.025)[..., None]
    for i in range(1, 9):
        if ("Paint", "Road%d" % i) in tune:
            v = numbers(tune["Paint", "Road%d" % i])
            nearest = np.full((H, W), 1e6, np.float32)
            for a in range(1, len(v) - 3, 2):
                ax, ay, bx, by = v[a:a + 4]
                t = np.clip(((X - ax) * (bx - ax) + (Y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2), 0, 1)
                nearest = np.minimum(nearest, np.hypot(X - ax - t * (bx - ax), Y - ay - t * (by - ay)))
            edge = v[0] / 2 + (0.12 * noise(0.8, 50 + i) if park else 0)
            g.lay(step(0, edge - nearest), asphalt, 0.86)
        if ("Paint", "Pad%d" % i) in tune:
            x0, y0, x1, y1 = numbers(tune["Paint", "Pad%d" % i])
            inn = np.minimum(np.minimum(X - x0, x1 - X), np.minimum(Y - y0, y1 - Y))
            gravelly = np.array(place["pad"]) * (1 + speck * 0.07 + grit * 0.09)[..., None]
            g.lay(step(0, inn + 0.10 * noise(0.7, 60 + i)), gravelly if i == 1 or not park else asphalt, 0.92)
        if ("Paint", "Pond%d" % i) in tune:
            px, py, rx, ry = numbers(tune["Paint", "Pond%d" % i])
            away = np.arctan2((Y - py) / ry, (X - px) / rx)
            shape = np.hypot((X - px) / rx, (Y - py) / ry) - 0.10 * np.sin(away * 3 + 1) - 0.05 * np.sin(away * 5 + 2)
            size = min(rx, ry)
            g.lay(step(-1.0, -shape - 0.10 + 0.02 * noise(0.5, 70), 0.05), np.array((0.60, 0.53, 0.38)) * (1 + grit * 0.06)[..., None], 0.9)
            deep = smooth(0.95, 0.35, shape)[..., None]
            water = np.array((0.235, 0.420, 0.400)) * (1 - deep) + np.array((0.085, 0.235, 0.280)) * deep
            g.lay(step(-0.90, -shape, 0.03), water, 0.07)
    if not park:
        # Coping stones round the water, and a yellow line to stand behind
        for i in range(1, 9):
            if ("Water", "Pool%d" % i) in tune:
                x0, y0, x1, y1 = numbers(tune["Water", "Pool%d" % i])
                out = np.maximum(np.maximum(x0 - X, X - x1), np.maximum(y0 - Y, Y - y1))
                along = np.where(np.maximum(x0 - X, X - x1) > np.maximum(y0 - Y, Y - y1), Y, X)
                g.lay(step(0, 0.75 - out) * step(0, out + 0.5), np.array((0.80, 0.78, 0.72)) * (1 + 0.05 * np.sin(along * 4.2) + grit * 0.03)[..., None])
                g.lay(step(0, 0.75 - out) * step(0, out) * (np.abs(along % 1.5 - 0.75) > 0.71), (0.50, 0.49, 0.46))
                g.lay(step(0, 0.10 - np.abs(out - 1.05)), (0.93, 0.73, 0.16), 0.6)
        # Yellow boxes where the containers go
        for x0, y0, x1, y1 in ((12.2, -2, 18.6, 19), (22.3, 3, 32.2, 18)):
            inn = np.minimum(np.minimum(X - x0, x1 - X), np.minimum(Y - y0, y1 - Y))
            g.lay(step(0, 0.09 - np.abs(inn)), (0.93, 0.73, 0.16), 0.6)
    wx_, wy_, tall, turned = numbers(tune["Paint", "WordsAt"]) if ("Paint", "WordsAt") in tune else (0, 0, 0, 0)
    if tall > 0:
        w = words(tune["Paint", "Words"], wx_, wy_, turned, tall)
        free = step(0, far - wall - 0.3)
        g.lay(w * free * 0.80, place["words"])

    # ---- Where it is too steep for anything to lie there is rock, in layers that follow the hill round. On the quay it is laid stone.
    p0, p1, p2 = (np.array(c, np.float32) for c in place["rock"])
    outside = step(0.25, far - wall, 0.25)
    rough_ = 0.20 * noise(1.1, 101) + 0.12 * noise(0.45, 102)
    if style == "Quay":
        course = high / 0.55
        run = np.where(np.abs(along_x) > np.abs(down), Y, X) / 1.3 + (np.floor(course) % 2) * 0.5
        joint_ = np.maximum(step(0.42, np.abs(course % 1 - 0.5), 0.05), step(0.46, np.abs(run % 1 - 0.5), 0.03))
        tone = np.random.default_rng(8).random((64, 256)).astype(np.float32)[np.floor(course).astype(int) % 64, np.floor(run).astype(int) % 256]
        face = p0 + (p2 - p0) * tone[..., None]
        face = face * (1 - 0.35 * joint_[..., None])
        bare = smooth(0.42, 0.60, steep + 0.4 * rough_)
    else:
        layer = high * 1.35 + 0.55 * noise(3.0, 103) + 0.35 * rough_
        band = 0.5 + 0.5 * np.sin(layer * 2 * np.pi)
        face = p0 + (p1 - p0) * smooth(0.55, 0.95, band)[..., None] + (p2 - p0) * smooth(0.45, 0.05, band)[..., None]
        crack = smooth(0.030, 0.0, np.abs((layer * 1.0) % 1 - 0.5))
        face = face * (1 - 0.40 * crack[..., None])
        if style == "Snow":
            # Snow stays on the ledges
            face = face + (np.array((0.90, 0.93, 0.97)) - face) * (smooth(0.62, 0.86, 0.5 + 0.5 * np.sin(layer * 2 * np.pi + 1.6)) * 0.85)[..., None]
        bare = smooth(0.40, 0.62, steep + rough_) if style != "Desert" else smooth(0.34, 0.54, steep + 0.55 * rough_)
    g.lay(bare * outside, face * (1 + speck * 0.06 + grit * 0.07 + 0.05 * noise(0.6, 104))[..., None], 0.9)
    # Darker at the foot of a bank, and a little lighter along the top of it
    fold = np.clip(high - gaussian_filter(high, 2.6 * PER, mode="nearest"), -1.5, 1.5)
    g.shade(np.where(fold < 0, 0.24, 0.07) * fold * outside)

    # ---- Run-off
    beyond = step(half, far)
    upto = step(-wall, -far)
    if park:
        rake = 0.5 + 0.5 * np.sin((far - half) * 2 * np.pi / 0.55 + 0.6 * np.sin(S * 0.7))
        sand = np.array(place["sand"]) * (1 + speck * 0.09 + grit * 0.08 + rake * 0.05 - 0.02)[..., None]
        g.lay(beyond * upto * smooth(0.40, 0.60, gravel + 0.05 * noise(0.6, 80)) * step(half + 1.3, far + 0.12 * noise(0.7, 81), 0.1), sand, 0.96)
    else:
        # Painted: bands of two blues across it, white along the edges
        g.lay(beyond * upto, asphalt, 0.80)
        bands = (np.floor((S + (far - half) * 0.9) / 1.6) % 2)
        wide = smooth(0.8, 1.6, wall - half - 1.2)
        g.lay(beyond * upto * wide * 0.92, np.where(bands[..., None] > 0, np.array((0.105, 0.430, 0.520)), np.array((0.150, 0.560, 0.620))) * (1 + speck * 0.04 + grit * 0.05)[..., None], 0.62)
        g.lay(beyond * upto * (1 - wide) * 0.5, (0.50, 0.50, 0.49))
    g.lay(upto * step(wall - 0.40, far, 0.2) * 0.45, place["foot"])

    # ---- The pit lane, on its own tarmac, out to its far wall
    pit = d["pits"]
    loop = (S + lap / 2) % lap - lap / 2
    across = D * pit["side"]
    along = smooth(pit["opens"] - 0.5, pit["opens"] + 2.5, loop) * smooth(pit["closes"] + 0.5, pit["closes"] - 2.5, loop)
    lane = step(half, across) * upto * along
    if pit["there"]:
        g.lay(lane, np.array((0.262, 0.264, 0.276)) * (1 + speck * 0.05 + grit * 0.035 + blot * 0.03)[..., None], 0.78)

    # ---- The track
    old = np.array(place["tarmac"])
    tarmac = old * (1 + speck * 0.055 + grit * 0.035 + blot * 0.022 + broad * 0.022)[..., None]
    g.lay(inside, tarmac, 0.80)
    # Laid in lanes and in lengths, so there are joins, and a few newer patches
    lanes = np.minimum(np.abs(D - half * 0.34), np.abs(D + half * 0.34))
    g.lay(inside * step(0, 0.045 - lanes) * 0.50, (0.17, 0.17, 0.18))
    dice = np.random.default_rng(12 if park else 13)
    for _ in range(7):
        s0, long = dice.uniform(20, lap - 40), dice.uniform(6, 16)
        d0 = dice.choice([-0.67, 0.0, 0.67]) * half
        patch = step(0, np.minimum(np.minimum(S - s0, s0 + long - S), half * 0.33 - np.abs(D - d0)))
        g.lay(inside * patch * 0.55, np.array((0.225, 0.226, 0.236)) * (1 + speck * 0.06)[..., None])
    # Rubber: where everybody drives, more in the corners, and most where they brake
    hard = np.interp(S % lap, np.arange(n) * lap / n, gaussian_filter(np.abs(np.array(d["bend"])), 9, mode="wrap")).astype(np.float32)
    ahead = np.interp((S + 16) % lap, np.arange(n) * lap / n, gaussian_filter(np.abs(np.array(d["bend"])), 9, mode="wrap")).astype(np.float32)
    worn = 0.30 + 0.45 * smooth(0.01, 0.06, np.maximum(hard, ahead))
    off = D - line
    groove = np.exp(-(off / 1.55) ** 2) * worn
    ruts = (np.exp(-((np.abs(off) - 0.80) / 0.26) ** 2)) * worn * 0.55
    g.lay(inside * np.clip(groove * (0.92 + 0.10 * noise(0.9, 90)) + ruts, 0, 0.88), (0.125, 0.125, 0.135), 0.62)
    # Single tyre marks going into and out of corners
    for k in range(34 if park else 44):
        s0, long = dice.uniform(0, lap), dice.uniform(7, 24)
        t = ((S - s0) % lap) / long
        if np.interp((s0 + long * 0.6) % lap, np.arange(n) * lap / n, np.abs(np.array(d["bend"]))) < 0.02:
            continue
        path = line + dice.uniform(-1.6, 1.6) + dice.uniform(-1.8, 1.8) * t * t
        on = (t < 1) * np.sin(np.clip(t, 0, 1) * np.pi) ** 0.6
        for side in (-0.8, 0.8):
            g.lay(inside * on * step(0, 0.12 - np.abs(D - path - side), 0.05) * dice.uniform(0.25, 0.65), (0.085, 0.085, 0.095))
    # Lines, then kerbs over the outside of them
    g.lay(step(0, 0.11 - np.abs(far - half + 0.13)) * (0.90 + 0.05 * speck), (0.90, 0.90, 0.88), 0.55)
    red = (np.floor(S / 1.15) % 2)[..., None]
    first, second = place["kerb"]
    block = np.where(red > 0, np.array(first), np.array(second)) * (1 + speck * 0.03 + grit * 0.04)[..., None]
    g.lay(step(0.5, kerbs, 0.05) * step(half - 0.02, far) * step(-(half + kerb), -far), block, 0.50)
    g.lay(step(0.5, kerbs, 0.05) * step(0, 0.05 - np.abs(far - half - kerb)) * 0.6, (0.15, 0.15, 0.14))
    if pit["there"]:
        white = (0.92, 0.92, 0.90)
        rect = lambda a, b, c, e: step(0, np.minimum(np.minimum(loop - a, b - loop), np.minimum(across - c, e - across)))
        edge = lambda a, b, c, e, t: rect(a, b, c, e) * (1 - rect(a + t, b - t, c + t, e - t))
        # Rubber down the middle of the lane, and more where they set off again
        g.lay(lane * rect(pit["opens"], pit["closes"], pit["far"], pit["outer"]) * np.exp(-((across - pit["lane"]) / 0.95) ** 2) * (0.42 + 0.1 * noise(1.2, 91)), (0.13, 0.13, 0.14), 0.62)
        # What the wall stands on, and solid lines leading in and out of the gap in front of its ends
        g.lay(rect(pit["from"] - 0.4, pit["to"] + 0.4, pit["near"] - 0.12, pit["far"] + 0.12), (0.62, 0.61, 0.58), 0.85)
        for a, b in ((pit["opens"] + 5.0, pit["from"] - 0.4), (pit["to"] + 0.4, pit["closes"] - 5.0)):
            g.lay(rect(a, b, pit["near"] + 0.10, pit["near"] + 0.32) * 0.92, white, 0.5)
            stripe = np.abs(((loop + across) % 1.5) - 0.75) < 0.30
            g.lay(rect(a + 2, b, half + 0.1, pit["near"] - 0.1) * stripe * 0.55, white, 0.55)
        # Where the speed limit starts and ends
        for at, colour in ((pit["from"], (0.93, 0.73, 0.12)), (pit["to"], (0.93, 0.73, 0.12))):
            g.lay(rect(at - 0.22, at + 0.22, pit["far"] + 0.15, pit["outer"] - 0.3) * 0.95, colour, 0.5)
        # The line between the lane and the boxes, and a numbered box for everybody. Yours is filled in.
        inner = pit["box"] - (pit["outer"] - pit["box"])
        first, last = pit["first"] - pit["apart"] / 2, pit["first"] + pit["apart"] * 7.5
        g.lay(rect(first, last, inner - 0.07, inner + 0.07) * 0.9, white, 0.5)
        for k in range(8):
            mid = pit["first"] + pit["apart"] * k
            own = numbers(race["Colours", "Body%d" % (k + 1)])
            tint = np.array(own) / 255
            box = (mid - 2.55, mid + 2.55, inner + 0.35, pit["outer"] - 0.55)
            g.lay(rect(*box) * (0.60 if k == 0 else 0.26), tint, 0.6)
            g.lay(edge(*box, 0.14) * 0.95, white if k else (0.98, 0.98, 0.96), 0.5)
            # Stop with the nose here
            g.lay(rect(mid + 1.55, mid + 1.75, inner + 0.35, pit["outer"] - 0.55) * 0.95, (0.93, 0.73, 0.12), 0.5)
            i = int(((mid - 1.45) % lap) / lap * n)
            px = d["x"][i] - d["wy"][i] * pit["box"] * pit["side"]
            py = d["y"][i] + d["wx"][i] * pit["box"] * pit["side"]
            g.lay(words(str(k + 1), px, py, 0, 1.45) * 0.95, white, 0.5)
    if style in ("Desert", "Snow"):
        # It blows on to the edges of the road
        drift = smooth(half - 1.15, half + 0.25, far + 0.55 * noise(1.3, 111) + 0.25 * noise(0.4, 112)) * inside
        g.lay(drift * (0.42 if style == "Desert" else 0.62), place["mown"][1], 0.8)
    # Start line and grid
    check = ((np.floor(loop / 0.5) + np.floor((D + 100) / 0.5)) % 2)[..., None]
    g.lay(step(0, 0.5 - np.abs(loop - 0.0)) * step(-(half - 0.24), -far), np.where(check > 0, 0.93, 0.06) * np.ones(3), 0.5)
    for s, dd in d["grid"]:
        front = s - lap + 1.72
        box = lambda a, b, c, e: step(0, np.minimum(np.minimum(loop - a, b - loop), np.minimum(D - c, e - D)))
        g.lay(np.maximum(box(front - 0.17, front, dd - 1.2, dd + 1.2), np.maximum(box(front - 1.7, front, dd - 1.2, dd - 1.07), box(front - 1.7, front, dd + 1.07, dd + 1.2))) * 0.92, (0.93, 0.93, 0.91), 0.5)
    # Arrows showing the way round
    for s in (10.0, 15.0, 20.0):
        v = loop - s - np.abs(D) * -0.9
        g.lay(step(0, 0.32 - np.abs(v)) * step(-1.5, -np.abs(D)) * 0.55, (0.93, 0.93, 0.91), 0.5)
    if close:
        g.save("Grid_" + area)
        open(os.path.join(OUT, "Grid_%s.ini" % area), "w").write("; Written by Tools/make_ground.py: the middle of the finer picture, and its size, in metres.\n[Place]\nAt=%.4f, %.4f, %.4f, %.4f\n" % (CX, CY, WIDE, HIGH))
    else:
        g.save("Ground_" + area)


def small():
    """Grain for close up, waves for the sea, a puff of smoke, and shapes for the display."""
    def tiled(size, waves, seed):
        """Noise that joins up with itself."""
        dice = np.random.default_rng(seed)
        f = np.fft.fft2(dice.normal(size=(size, size)))
        k = np.hypot(np.fft.fftfreq(size)[:, None] * size, np.fft.fftfreq(size)[None] * size)
        n = np.real(np.fft.ifft2(f * np.exp(-((k - waves) / (waves * 0.45)) ** 2)))
        return n / n.std()
    s = 512
    grain = np.clip(0.5 + 0.10 * tiled(s, 90, 1) + 0.07 * tiled(s, 30, 2) + 0.05 * tiled(s, 8, 3), 0, 1)
    Image.fromarray(np.dstack([(grain * 255).astype(np.uint8)] * 3 + [np.full((s, s), 255, np.uint8)]), "RGBA").save(os.path.join(OUT, "Grain_N.png"))
    h = tiled(s, 7, 4) + 0.55 * tiled(s, 17, 5) + 0.25 * tiled(s, 40, 6)
    dx, dy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 1.6, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 1.6
    nn = np.dstack([-dx, -dy, np.ones_like(h)])
    nn /= np.linalg.norm(nn, axis=2, keepdims=True)
    Image.fromarray(np.dstack([((nn * 0.5 + 0.5) * 255).astype(np.uint8), np.full((s, s), 255, np.uint8)]), "RGBA").save(os.path.join(OUT, "Waves_N.png"))
    s = 128
    y, x = np.mgrid[0:s, 0:s] / (s - 1) * 2 - 1
    r = np.hypot(x, y)
    lumps = gaussian_filter(np.random.default_rng(7).normal(size=(s, s)), 9)
    lumps /= lumps.std()
    soft = np.clip(1 - r * (1.05 + 0.10 * lumps), 0, 1) ** 1.3 * np.clip(0.88 + 0.14 * lumps, 0, 1)
    light = np.clip(0.90 + 0.06 * lumps - 0.08 * y, 0, 1)
    Image.fromarray((np.dstack([light, light, light, np.clip(soft, 0, 1)]) * 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "Puff.png"))
    white = lambda a: (np.dstack([np.ones_like(a)] * 3 + [np.clip(a, 0, 1)]) * 255).astype(np.uint8)
    Image.fromarray(white((1 - r) * s / 4), "RGBA").save(os.path.join(OUT, "UI_Dot.png"))
    Image.fromarray(white((0.16 - np.abs(r - 0.80)) * s / 4), "RGBA").save(os.path.join(OUT, "UI_Ring.png"))
    # The mark on the ground under your car: a ring that fades inwards
    ring = np.clip((1 - r) * 14, 0, 1) * np.clip((r - 0.62) / 0.26, 0, 1) ** 1.5
    Image.fromarray(white(ring), "RGBA").save(os.path.join(OUT, "Ring.png"))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for each in sys.argv[1:] or ["AlderPark", "SaltHarbour", "CopperCanyon", "FrostHollow", "Small"]:
        if each == "Small":
            small()
        else:
            paint(each)
            paint(each, close=True)
