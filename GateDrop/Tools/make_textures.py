"""Draws every picture in Content/Textures. Needs numpy and Pillow. Names ending in _N are bumps, not colours.

The sponsors are made up. If one of them turns out to exist, change it here.
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Content", "Textures")
FONTS = os.path.join(HERE, "..", "Content", "Fonts")
BIG = os.path.join(FONTS, "Kanit-ExtraBoldItalic.ttf")
SMALL = os.path.join(FONTS, "BarlowSemiCondensed-SemiBold.ttf")
os.makedirs(OUT, exist_ok=True)


def cloud(n, low, high, power, seed, stretch=1.0):
    """Noise that repeats, with lumps between two sizes. stretch pulls it out along Y."""
    rng = np.random.default_rng(seed)
    f = np.fft.fft2(rng.normal(size=(n, n)))
    k = np.fft.fftfreq(n) * n
    r = np.hypot(k[None, :], k[:, None] * stretch)
    f *= np.where((r >= low) & (r <= high), 1 / np.maximum(r, 1) ** power, 0)
    x = np.fft.ifft2(f).real
    return x / x.std()


def pebbles(n, many, small, big, seed):
    rng = np.random.default_rng(seed)
    h = np.zeros((n, n))
    y, x = np.mgrid[0:n, 0:n]
    for _ in range(many):
        r = rng.uniform(small, big)
        cx, cy = rng.uniform(0, n, 2)
        m = int(r * 1.5) + 2
        xs, ys = (np.arange(int(cx) - m, int(cx) + m) % n), (np.arange(int(cy) - m, int(cy) + m) % n)
        dx, dy = np.arange(int(cx) - m, int(cx) + m) - cx, np.arange(int(cy) - m, int(cy) + m) - cy
        d = np.hypot(dx[None, :] * rng.uniform(0.7, 1.3), dy[:, None]) / r
        part = np.sqrt(np.clip(1 - d ** 2, 0, 1)) * r * 0.10
        h[np.ix_(ys, xs)] = np.maximum(h[np.ix_(ys, xs)], part)
    return h


def save(name, x):
    Image.fromarray(np.clip(np.round(x), 0, 255).astype(np.uint8)).save(os.path.join(OUT, name + ".png"))


def bumps(name, h, strength):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.stack([-dx, -dy, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    save(name, (n * 0.5 + 0.5) * 255)


def ground():
    n = 1024
    h = 0.9 * cloud(n, 2, 90, 1.3, 1) + pebbles(n, 1500, 3, 11, 2) * 2.4 + 0.22 * cloud(n, 60, 400, 0.6, 3)
    bumps("Ground_N", h, 0.55)
    shade = 150 + 17 * cloud(n, 3, 60, 1.0, 4) + 9 * cloud(n, 80, 500, 0.4, 5) + 10 * np.clip(h - h.mean(), -1.6, 1.6)
    tint = cloud(n, 2, 14, 1.0, 6)[..., None] * np.array([3.0, 0.0, -3.0])
    save("Ground", shade[..., None] + tint)


def ruts():
    """14 m of track each way. X goes across it. Grooves, tyre marks, and what the tyres have thrown up."""
    n = 1024
    rng = np.random.default_rng(12)
    grooves = cloud(n, 3, 60, 0.9, 7, stretch=9.0)
    h = 1.5 * grooves + 0.5 * cloud(n, 4, 120, 1.0, 8) + 1.5 * pebbles(n, 900, 2, 8, 9)
    # Knobbly tyres leave ladders
    ladder = np.zeros((n, n))
    y, x = np.mgrid[0:n, 0:n]
    for _ in range(26):
        at, wide = rng.uniform(0, n), rng.uniform(5, 8)
        bend = 26 * np.sin(2 * np.pi * (y / n * rng.integers(1, 3) + rng.uniform()))
        off = (x - at - bend + n / 2) % n - n / 2
        step = n / rng.integers(78, 100)
        tread = 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * (y / step + (np.abs(off) > wide * 0.45) * 0.5)))
        fade = np.clip(0.55 + 0.6 * np.sin(2 * np.pi * (y / n + rng.uniform())), 0, 1)
        ladder = np.maximum(ladder, (np.abs(off) < wide) * tread * fade)
    h = h - 1.0 * ladder
    bumps("Ruts_N", h, 0.62)
    shade = 140 + 15 * np.clip(grooves, -2.2, 2.2) + 10 * cloud(n, 4, 90, 0.9, 10) + 7 * cloud(n, 90, 500, 0.3, 11) - 17 * ladder
    save("Ruts", np.repeat(shade[..., None], 3, -1))


def water():
    n = 512
    bumps("Water_N", 2.2 * cloud(n, 3, 60, 1.5, 20) + 0.4 * cloud(n, 30, 160, 1.0, 21), 0.42)


def soft():
    """Smoke, light and fire. White, and how solid they are is in the alpha."""
    n = 256
    y, x = np.mgrid[0:n, 0:n] / (n - 1) * 2 - 1
    r = np.hypot(x, y)
    lumps = np.array(Image.fromarray(((cloud(n, 2, 22, 1.1, 30) * 0.16 + 0.5).clip(0, 1) * 255).astype(np.uint8))) / 255
    puff = np.clip(1 - r * (1.12 + 0.75 * (lumps - 0.5)), 0, 1) ** 1.25 * (0.62 + 0.76 * lumps)
    white = np.full((n, n), 235.0) + 40 * (lumps - 0.5)
    save("Puff", np.dstack([white, white, white, np.clip(puff, 0, 1) * 255]))
    glow = np.clip(1 - r, 0, 1) ** 2.6 + 0.35 * np.exp(-(r * 9) ** 2)
    save("Glow", np.dstack([np.clip(glow, 0, 1) * 255] * 3 + [np.full((n, n), 255.0)]))
    up = (y + 1) / 2
    wide = 0.62 * np.sin(np.pi * np.clip(up * 0.93 + 0.05, 0, 1)) ** 0.8 * (0.45 + 0.55 * up)
    lick = cloud(n, 2, 14, 1.0, 31) * 0.10
    fire = np.clip(1 - np.abs(x + lick * (1 - up) * 1.6) / np.maximum(wide, 0.02), 0, 1) ** 0.9 * np.clip(up * 6, 0, 1) * np.clip((1 - up) * 12, 0, 1)
    save("Flame", np.dstack([np.clip(fire * 1.25, 0, 1) * 255, np.clip(fire ** 1.7 * 0.80, 0, 1) * 255, np.clip(fire ** 3.6 * 0.42, 0, 1) * 255, np.full((n, n), 255.0)]))


INK, CORAL, TEAL, SUN, PAPER, BLUE, PINK = "#14181C", "#E8503A", "#1597A5", "#F5C22B", "#F2F0E9", "#2C4C9B", "#E98BA6"
SPONSORS = [
    ("KNOBBLY", "tyres that know better", CORAL, PAPER, PAPER), ("BIG DAVE'S SKIPS", "you fill it, he ignores it", SUN, INK, INK),
    ("LOAMWORKS", "suspension", TEAL, PAPER, PAPER), ("ROOST", "energy drink, technically", INK, SUN, PAPER),
    ("MUDGUARD MUTUAL", "we said no last time", PAPER, BLUE, INK), ("HOTDOGS", "behind stand C", PINK, INK, INK),
    ("BERM & SONS", "earth movers since Tuesday", BLUE, PAPER, SUN), ("FULL SEND FREIGHT", "it'll probably get there", PAPER, CORAL, INK),
    ("GATE DROP", "", CORAL, PAPER, PAPER), ("FINISH", "", INK, PAPER, PAPER),
]


def fitted(draw, text, file, size, wide):
    while size > 10:
        font = ImageFont.truetype(file, size)
        if draw.textlength(text, font=font) <= wide:
            return font
        size -= 4
    return font


def signs():
    """Two across and five down. Each is drawn 3 m by 0.9 m and then stretched to fill its place."""
    w, h, sheet = 2048, 614, Image.new("RGB", (2048, 2048))
    for i, (name, line, back, front, small) in enumerate(SPONSORS):
        p = Image.new("RGB", (w, h), back)
        d = ImageDraw.Draw(p)
        if name == "FINISH":
            s = 77
            for y in range(8):
                for x in range(27):
                    if (x + y) % 2 and (x < 6 or x > 20):
                        d.rectangle((x * s, y * s, x * s + s, y * s + s), fill=PAPER)
        else:
            d.polygon([(w - 300, 0), (w - 170, 0), (w - 330, h), (w - 460, h)], fill=front)
            d.polygon([(w - 130, 0), (w - 90, 0), (w - 250, h), (w - 290, h)], fill=front)
        middle = name in ("FINISH", "GATE DROP")
        room = 1080 if name == "FINISH" else w - 620
        font = fitted(d, name, BIG, 470 if not line else 380, room)
        box = d.textbbox((0, 0), name, font=font)
        x = (w - box[2] + box[0]) / 2 - box[0] if name == "FINISH" else 90 - box[0]
        y = (h - (box[3] - box[1])) / 2 - box[1] - (54 if line else 0)
        d.text((x, y), name, font=font, fill=front)
        if line:
            d.text((100, h - 172), line, font=fitted(d, line, SMALL, 104, room), fill=small)
        # A bit of weather
        a = np.asarray(p.resize((1024, 409), Image.LANCZOS)).astype(float)
        dirt = np.linspace(0, 1, 409)[:, None] ** 4 * (0.65 + 0.35 * cloud(1024, 2, 50, 1.0, 40 + i)[:409])
        a = a * (1 - 0.55 * np.clip(dirt, 0, 1)[..., None]) + np.array([112, 78, 52]) * 0.55 * np.clip(dirt, 0, 1)[..., None]
        sheet.paste(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), ((i % 2) * 1024, (i // 2) * 409))
    sheet.save(os.path.join(OUT, "Signs.png"))


def digits():
    """0 to 9 in dark, and under them the same in white with an edge, for the back of a jersey."""
    cell = (96, 128)
    sheet = Image.new("RGBA", (cell[0] * 10, cell[1] * 2), (0, 0, 0, 0))
    font = ImageFont.truetype(BIG, 150)
    for i in range(10):
        for row, (fill, edge) in enumerate(((INK, 0), ("#FFFFFF", 7))):
            big = Image.new("RGBA", (300, 300), (0, 0, 0, 0) if edge == 0 else (20, 24, 28, 0))
            d = ImageDraw.Draw(big)
            d.text((80, 40), str(i), font=font, fill=fill, stroke_width=edge, stroke_fill=INK)
            box = big.getbbox()
            part = big.crop(box)
            part = part.resize((max(1, int(part.width * 118 / part.height)), 118), Image.LANCZOS)
            sheet.paste(part, (i * cell[0] + (cell[0] - part.width) // 2, row * cell[1] + 5), part)
    a = np.asarray(sheet).copy()
    # No dark or light fringe round the edges when it is seen from far off.
    a[:128][a[:128, :, 3] == 0] = (20, 24, 28, 0)
    a[128:][a[128:, :, 3] == 0] = (20, 24, 28, 0)
    Image.fromarray(a).save(os.path.join(OUT, "Digits.png"))


def screen():
    """The pieces the display is made of: a slanted end, so that boxes can lean the way the letters do."""
    n = 128
    s = 4
    big = Image.new("L", (n * s, n * s), 0)
    ImageDraw.Draw(big).polygon([(n * s, 0), (n * s, n * s), (0, n * s)], fill=255)
    a = np.asarray(big.resize((n, n), Image.LANCZOS))
    save("UI_Slant", np.dstack([np.full((n, n), 255)] * 3 + [a]))
    big = Image.new("L", (n * s, n * s), 0)
    ImageDraw.Draw(big).ellipse((s, s, n * s - s, n * s - s), fill=255)
    save("UI_Dot", np.dstack([np.full((n, n), 255)] * 3 + [np.asarray(big.resize((n, n), Image.LANCZOS))]))
    y, x = np.mgrid[0:n, 0:n] / (n - 1)
    save("UI_Shade", np.dstack([np.full((n, n), 255.0)] * 3 + [255 * y ** 1.6]))


for make in (ground, ruts, water, soft, signs, digits, screen):
    make()
    print(make.__name__, flush=True)
