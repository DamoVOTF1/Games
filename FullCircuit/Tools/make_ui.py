"""Draws your kart from above for the display, piece by piece from the game's own models, into Content/Textures/UI_Kart_*.png.

Needs numpy and Pillow. Every piece is drawn on a sheet of the same size, so the display lays them on top of each other, and in shades of grey, so
that it can colour each one by what is wrong with it.
"""
import os
import struct

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
CONTENT = os.path.join(HERE, "..", "Content")
W, H, TIMES = 384, 512, 3
PER = H / 3.10 * TIMES  # dots a metre
MIDDLE = (0.045, 0.0)  # of the sheet, forwards and to the right


def mesh(name):
    raw = open(os.path.join(CONTENT, "Models", name + ".mesh"), "rb").read()
    many, tris = struct.unpack("<II", raw[4:12])
    v = np.frombuffer(raw, dtype=np.dtype([("p", "<3f4"), ("n", "<3f4"), ("c", "4u1"), ("s", "<2f4")]), count=many, offset=12)
    return v["p"].copy(), v["n"].copy(), v["c"].copy(), np.frombuffer(raw, dtype="<u4", offset=12 + many * 36, count=tris * 3).reshape(-1, 3)


def draw(pieces, name, plain=False, lift=1.0):
    """pieces is a list of (model, (x, y, z)). plain leaves out the model's own colours."""
    w, h = W * TIMES, H * TIMES
    deep = np.full((h, w), -9.0, np.float32)
    light = np.zeros((h, w), np.float32)
    sun = np.array((0.45, -0.45, 0.77))
    for model, at in pieces:
        p, n, c, tris = mesh(model)
        p = p + np.array(at)
        sx = (p[:, 1] - MIDDLE[1]) * PER + w / 2
        sy = -(p[:, 0] - MIDDLE[0]) * PER + h / 2
        own = c[:, :3].astype(np.float32).mean(1) / 255
        shade = np.clip(0.34 + 0.72 * np.clip(n @ sun, 0, 1), 0, 1) * (1.0 if plain else 0.30 + 0.70 * own)
        for a, b, d in tris:
            x, y = sx[[a, b, d]], sy[[a, b, d]]
            area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])
            if abs(area) < 1e-6:
                continue
            x0, x1, y0, y1 = int(max(0, x.min())), int(min(w - 1, x.max() + 1)), int(max(0, y.min())), int(min(h - 1, y.max() + 1))
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            k1 = ((gx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (gy - y[0])) / area
            k2 = ((x[1] - x[0]) * (gy - y[0]) - (gx - x[0]) * (y[1] - y[0])) / area
            k0 = 1 - k1 - k2
            z = k0 * p[a, 2] + k1 * p[b, 2] + k2 * p[d, 2]
            here = (k0 >= 0) & (k1 >= 0) & (k2 >= 0) & (z > deep[y0:y1 + 1, x0:x1 + 1])
            deep[y0:y1 + 1, x0:x1 + 1][here] = z[here]
            light[y0:y1 + 1, x0:x1 + 1][here] = (k0 * shade[a] + k1 * shade[b] + k2 * shade[d])[here]
    there = (deep > -9).astype(np.float32)
    grey = np.clip(light * lift, 0, 1)
    # Shrunk with the see-through part weighing nothing, or the edges would go dark.
    small = lambda v: np.asarray(Image.fromarray(v).resize((W, H), Image.BOX))
    a = small(there)
    g = small(grey * there) / np.maximum(a, 1e-3)
    out = np.dstack([g, g, g, a])
    Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(CONTENT, "Textures", name + ".png"))
    return a


def panel(name, w, h, corner):
    """A dark sheet with round corners."""
    y, x = np.mgrid[0:h * 4, 0:w * 4] / 4.0
    out = np.hypot(np.maximum(0, np.abs(x - w / 2) - w / 2 + corner), np.maximum(0, np.abs(y - h / 2) - h / 2 + corner)) - corner
    a = np.clip(0.5 - out, 0, 1).reshape(h, 4, w, 4).mean((1, 3))
    Image.fromarray((np.dstack([np.ones((h, w, 3)), a]) * 255).astype(np.uint8), "RGBA").save(os.path.join(CONTENT, "Textures", name + ".png"))


if __name__ == "__main__":
    whole = np.zeros((H, W), np.float32)
    zero = (0, 0, 0)
    for part, model in (("Front", "Kart_Nose"), ("Rear", "Kart_Rear"), ("Left", "Kart_PodLeft"), ("Right", "Kart_PodRight")):
        whole = np.maximum(whole, draw([(model, zero)], "UI_Kart_" + part, plain=True, lift=1.05))
    for i, (x, y) in enumerate(((0.946, -0.81), (0.946, 0.81), (-0.714, -0.81), (-0.714, 0.81))):
        whole = np.maximum(whole, draw([("Kart_WheelFront" if i < 2 else "Kart_WheelRear", (x, y, 0.215))], "UI_Kart_Tyre%d" % i, plain=True, lift=1.15))
    whole = np.maximum(whole, draw([("Kart_Frame", zero), ("Kart_Driver", zero), ("Kart_Steering", (0.25, 0, 0.62))], "UI_Kart_Frame"))
    draw([("Kart_Helmet", (-0.40, 0, 0.90))], "UI_Kart_Helmet", plain=True)
    # A soft dark edge round all of it, which lifts it off whatever is behind
    edge = Image.fromarray((whole * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(5))
    Image.merge("RGBA", (*[Image.new("L", (W, H), 255)] * 3, edge)).save(os.path.join(CONTENT, "Textures", "UI_Kart_Edge.png"))
    panel("UI_Panel", 304, 232, 18)
