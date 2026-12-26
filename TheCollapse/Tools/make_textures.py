"""Draws the rock and floor textures in Content/Textures.

Needs numpy, scipy and Pillow, and only has to run again if you change this file:
    python Tools/make_textures.py
Every picture repeats without a seam. The _N pictures hold the bumps: their colours are the
direction the surface faces, stored so that Unreal can read them as an ordinary colour picture.
"""
import os

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

SIZE = 512
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Textures")
rng = np.random.default_rng(1978)
ys, xs = np.mgrid[0:SIZE, 0:SIZE]


def unit(a):
    return (a - a.min()) / (a.max() - a.min())


def noise(scale, stretch=1.0, power=1.8):
    """Cloudy noise that wraps round. scale is roughly how many blobs fit across."""
    fy = np.fft.fftfreq(SIZE)[:, None] * SIZE * stretch
    fx = np.fft.fftfreq(SIZE)[None, :] * SIZE
    f = np.hypot(fx, fy)
    weight = np.where(f < scale * 0.5, 0, 1 / np.maximum(f, 1) ** power)
    a = np.fft.ifft2(np.fft.fft2(rng.standard_normal((SIZE, SIZE))) * weight).real
    lo, hi = np.percentile(a, [1, 99])
    return np.clip((a - lo) / (hi - lo), 0, 1)


def cells(count, wobble=0.0, blobs=6):
    """Distance to the nearest and second nearest of some random points, and which one is nearest."""
    points = rng.random((count, 2)) * SIZE
    dx, dy = (noise(blobs) - 0.5) * wobble, (noise(blobs) - 0.5) * wobble
    where = np.stack([(xs + dx) % SIZE, (ys + dy) % SIZE], -1).reshape(-1, 2)
    d, i = cKDTree(points, boxsize=SIZE).query(where, k=2)
    return d[:, 0].reshape(SIZE, SIZE), d[:, 1].reshape(SIZE, SIZE), i[:, 0].reshape(SIZE, SIZE)


def cracks(count, width, wobble=40):
    """1 along the lines between cells, fading to 0."""
    near, far, _ = cells(count, wobble)
    return np.clip(1 - (far - near) / width, 0, 1)


def pebbles(count, wobble=10):
    """Rounded stones: height, and a shade for each."""
    near, far, which = cells(count, wobble)
    edge = np.clip((far - near) / (SIZE / np.sqrt(count) * 0.55), 0, 1)
    return np.sqrt(1 - (1 - edge) ** 2), rng.random(count)[which]


def blend(a, b, t):
    return a + (b - a) * t[..., None]


def rgb(code):
    return np.array([int(code[i:i + 2], 16) for i in (0, 2, 4)]) / 255


def save(name, colour, height, bump):
    height = gaussian_filter(height, 0.8, mode="wrap")
    # Hollows are darker, as if light struggles to reach them.
    hollow = np.clip(1 + 3.2 * (height - gaussian_filter(height, 14, mode="wrap")), 0.45, 1.35)
    colour = np.clip(colour * hollow[..., None], 0, 1)
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * bump
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * bump
    n = np.dstack([-dx, -dy, np.ones_like(dx)])
    n = n / np.linalg.norm(n, axis=2, keepdims=True) * 0.5 + 0.5
    n = np.where(n <= 0.0031308, n * 12.92, 1.055 * n ** (1 / 2.4) - 0.055)
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray((colour * 255).astype("uint8")).save(os.path.join(OUT, name + ".png"))
    Image.fromarray((n * 255).round().astype("uint8")).save(os.path.join(OUT, name + "_N.png"))


# Packed earth with stones stuck in it.
earth, grain = noise(3), noise(40, power=0.9)
stones, shade = pebbles(150)
buried = (shade > 0.62) * np.clip(noise(5) * 2.4 - 0.5, 0, 1)
split = cracks(26, 7) * np.clip(noise(4) * 2 - 0.4, 0, 1)
height = 0.55 * earth + 0.16 * grain + 0.42 * stones * buried - 0.35 * split
colour = blend(blend(rgb("120D0A"), rgb("35261A"), 0.65 * earth + 0.35 * grain), rgb("39322C"), buried * stones * (0.4 + 0.5 * shade))
save("StoneRock", colour, height, 9)

# Trodden dirt and worn slabs.
flags, tone = pebbles(34, 26)
worn = np.clip(noise(4) * 1.8 - 0.35, 0, 1)
dirt, grain = noise(6), noise(50, power=0.8)
grit, _ = pebbles(900, 4)
slab = np.clip(flags * 1.6, 0, 1) * (1 - worn)
height = 0.42 * slab + 0.20 * dirt + 0.12 * grain + 0.14 * grit * worn
colour = blend(blend(rgb("15110E"), rgb("2E2620"), 0.6 * dirt + 0.4 * grain), blend(rgb("2A2724"), rgb("423D38"), tone), slab * 0.85)
save("StoneFloor", colour, height, 7)

# Old dark ice, layered and cracked.
bands, cloud = noise(3, stretch=3), noise(5)
split, fine = cracks(20, 4), cracks(90, 3) * noise(4)
facet, tone = pebbles(46, 30)
height = 0.40 * facet + 0.25 * cloud - 0.30 * split - 0.1 * fine
colour = blend(rgb("08121C"), rgb("1F4054"), np.clip(0.45 * bands + 0.35 * cloud + 0.25 * tone, 0, 1))
colour = blend(colour, rgb("6E9DB4"), np.clip(0.45 * split + 0.25 * fine, 0, 1))
save("IceRock", colour, height, 6)

snow, cloud = np.clip(noise(5) * 2 - 0.75, 0, 1), noise(3)
split = cracks(16, 3, 60)
height = 0.30 * snow + 0.12 * cloud - 0.25 * split + 0.08 * snow * noise(60, power=0.8)
colour = blend(rgb("070F16"), rgb("162F3E"), cloud)
colour = blend(blend(colour, rgb("4F7D92"), 0.5 * split), rgb("42535E"), 0.7 * snow)
save("IceFloor", colour, height, 6)

# Black basalt with heat in the cracks.
lump, tone = pebbles(40, 34)
rough, grain = noise(6), noise(45, power=0.9)
split = cracks(40, 6, 34)
heat = split ** 2 * np.clip(noise(3) * 2.2 - 0.9, 0, 1)
heat *= 1 - np.clip(gaussian_filter(heat, 7, mode="wrap") * 3, 0, 1)  # thin cracks, not puddles
height = 0.50 * lump + 0.25 * rough + 0.14 * grain - 0.3 * split
colour = blend(rgb("120D0D"), rgb("3A2A28"), np.clip(0.4 * rough + 0.3 * grain + 0.35 * tone, 0, 1))
save("LavaRock", blend(colour, rgb("C23A0C"), heat), height, 9)

plate, tone = pebbles(24, 40)
ash, grain = noise(5), noise(55, power=0.8)
split = cracks(24, 5, 40)
heat = split ** 2 * np.clip(noise(4) * 2.2 - 1.0, 0, 1)
heat *= 1 - np.clip(gaussian_filter(heat, 7, mode="wrap") * 3, 0, 1)
height = 0.32 * np.clip(plate * 1.7, 0, 1) + 0.16 * ash + 0.12 * grain - 0.2 * split
colour = blend(rgb("0E0A0A"), rgb("2B201F"), np.clip(0.4 * ash + 0.3 * grain + 0.3 * tone, 0, 1))
save("LavaFloor", blend(colour, rgb("A8300A"), heat), height, 7)

# ---- Pictures that shine: added on top of whatever is behind them, so black is clear --------------

def shine(name, colour):
    Image.fromarray((np.clip(colour, 0, 1) * 255).astype("uint8")).save(os.path.join(OUT, name + ".png"))


def grey(a):
    return np.repeat(np.clip(a, 0, 1)[..., None], 3, 2)


# Molten rock: a skin that has cooled, torn open by what is underneath.
swirl = noise(5)
near, far, _ = cells(46, 130)
torn = np.clip(1 - (far - near) / 34, 0, 1) ** 1.6
hot = np.clip(0.15 * swirl + 0.95 * torn + 0.5 * np.clip(noise(3) * 2 - 1.1, 0, 1), 0, 1)
stops = [(0.0, "120403"), (0.25, "3E0A04"), (0.5, "C22C06"), (0.75, "FF7A18"), (1.0, "FFD873")]
shine("LavaPool", np.dstack([np.interp(hot, [s for s, _ in stops], [rgb(c)[k] for _, c in stops]) for k in range(3)]))

far = np.hypot(xs - SIZE / 2 + 0.5, ys - SIZE / 2 + 0.5) / (SIZE / 2)
turn = np.arctan2(ys - SIZE / 2 + 0.5, xs - SIZE / 2 + 0.5)
fade = np.clip(1 - far, 0, 1)
shine("Soft", grey(fade ** 2.2))
shine("Smoke", grey(np.clip(fade * 1.5, 0, 1) ** 1.5 * np.clip(noise(4) * 1.7 - 0.35, 0, 1)))

# The way out: light being pulled round into the middle.
arms = 0.5 + 0.5 * np.sin(5 * turn + 11 * far ** 0.7 + 3 * noise(4))
whirl = np.clip(fade * 2.2, 0, 1) * (0.25 + 0.75 * arms ** 2) + 0.9 * np.clip(1 - far * 2.6, 0, 1) ** 1.5
shine("Portal", grey(whirl))

# The warning on the ground before something lands there.
band = lambda at, wide: np.clip(1 - np.abs(far - at) / wide, 0, 1)
teeth = band(0.80, 0.075) * (np.abs((turn / (2 * np.pi) * 24) % 1 - 0.5) < 0.17)
marks = band(0.60, 0.05) * (np.abs((turn / (2 * np.pi) * 9) % 1 - 0.5) < 0.30)
shine("Ring", grey(1.2 * band(0.93, 0.035) + 0.9 * teeth + 0.7 * marks + 0.8 * band(0.50, 0.02) + 0.10 * (far < 0.95)))

# ---- Obsidian, the stone nothing can dig ------------------------------------------------------------
# Last, with dice of its own, so that the pictures above come out as they always have. The model has the dark of the glass and
# the pale of its edges: this is only the ripple in it, the way it spreads from where a flake was struck off.
rng = np.random.default_rng(2024)
near, far, which = cells(30, 30)
struck = np.clip((far - near) / 40, 0, 1)
ripple = 0.5 + 0.5 * np.cos(near * (0.20 + 0.10 * rng.random(30)[which]) + 6 * rng.random(30)[which])
flow, smoke = noise(3, stretch=5), noise(5)
height = 0.30 * ripple * struck * (0.35 + 0.65 * smoke) + 0.25 * noise(4)
colour = blend(rgb("66646E"), rgb("8E8C96"), np.clip(0.5 * flow + 0.3 * smoke + 0.2 * rng.random(30)[which], 0, 1))
save("Obsidian", colour, height, 5)

# ---- Dirt and sand, which are softer than rock and should look it ---------------------------------------
# Warmer and paler than anything else down there, and smoother.
rng = np.random.default_rng(77)
clod, tone = pebbles(260, 26)
crumb, _ = pebbles(1800, 6)
damp, grain = noise(4), noise(60, power=0.7)
root = np.clip(1 - np.abs(noise(5) - 0.5) * 34, 0, 1) * np.clip(noise(4) * 2.4 - 1.1, 0, 1)
height = 0.34 * clod + 0.16 * crumb + 0.22 * damp + 0.12 * grain + 0.16 * root
colour = blend(rgb("2E1C10"), rgb("6A4526"), np.clip(0.45 * damp + 0.25 * grain + 0.35 * tone * clod, 0, 1))
save("Dirt", blend(colour, rgb("8A6A46"), 0.7 * root), height, 8)

drift, fine = noise(3), noise(90, power=0.4)
wave = 0.5 + 0.5 * np.sin(2 * np.pi * (ys * 14 / SIZE + 1.1 * noise(3) + 0.35 * noise(8)))
height = 0.30 * wave ** 1.4 + 0.25 * drift + 0.07 * fine
colour = blend(rgb("7A5C34"), rgb("B8935A"), np.clip(0.45 * drift + 0.25 * wave + 0.35 * fine, 0, 1))
save("Sand", blend(colour, rgb("D8BC84"), np.clip(fine * 3 - 2.35, 0, 1)), height, 5)
