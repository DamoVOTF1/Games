"""Draws the frames, sockets, medals and signs that the screens are made of, into Content/Textures/UI_*.png.

    python3 Tools/make_ui.py [Name ...]      all of them, or just these

UI_Panel, UI_Slot and UI_Rim are stretched: their corners keep their size, and what is between them grows. How big the corners are
is in CollapseHUD.cpp. UI_Rim, UI_Line and UI_Rays are pale, so that the game can colour them."""
import math, os, sys
import cairocffi as cairo
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Textures")
MADE = {}


def picture(f):
    MADE[f.__name__] = f
    return f


def rgb(code):
    return tuple(int(code[i:i + 2], 16) / 255 for i in (0, 2, 4))


def sheet(w, h=None):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h or w)
    c = cairo.Context(s)
    c.set_antialias(cairo.ANTIALIAS_BEST)
    return s, c


def pixels(s):
    a = np.frombuffer(bytes(s.get_data()), "u1").reshape(s.get_height(), s.get_width(), 4).astype(float) / 255
    rgb_, al = a[..., 2::-1], a[..., 3:]
    return np.dstack([np.where(al > 0, rgb_ / np.maximum(al, 1e-6), 0), al])


def over(a, b):
    """b on top of a, neither of them premultiplied."""
    al = b[..., 3:] + a[..., 3:] * (1 - b[..., 3:])
    col = (b[..., :3] * b[..., 3:] + a[..., :3] * a[..., 3:] * (1 - b[..., 3:])) / np.maximum(al, 1e-6)
    return np.dstack([col, al])


def grain(w, h, scale, seed):
    n = gaussian_filter(np.random.default_rng(seed).random((h, w)), scale, mode="wrap")
    return (n - n.min()) / (n.max() - n.min())


def cut(c, x, y, w, h, r):
    """A square with its corners cut off."""
    c.move_to(x + r, y)
    for p in ((x + w - r, y), (x + w, y + r), (x + w, y + h - r), (x + w - r, y + h), (x + r, y + h), (x, y + h - r), (x, y + r)):
        c.line_to(*p)
    c.close_path()


def metal(c, x0, y0, x1, y1, stops=("F3D9A0", "B98B4A", "6E4A22", "3A2612")):
    g = cairo.LinearGradient(x0, y0, x1, y1)
    for i, s in enumerate(stops):
        g.add_color_stop_rgb(i / (len(stops) - 1), *rgb(s))
    c.set_source(g)


@picture
def Panel():
    n = 256
    s, c = sheet(n)
    cut(c, 3, 3, n - 6, n - 6, 20)
    c.set_source_rgb(*rgb("17130F"))
    c.fill()
    a = pixels(s)
    # Old stone: blotches, grit, and darker towards the middle, where the words go.
    ys, xs = np.mgrid[:n, :n]
    edge = np.minimum.reduce([xs, ys, n - 1 - xs, n - 1 - ys]) / 60
    worn = 0.55 * grain(n, n, 14, 1) + 0.25 * grain(n, n, 4, 2) + 0.2 * grain(n, n, 0.8, 3)
    a[..., :3] *= (0.62 + 0.55 * worn + 0.55 * np.clip(1 - edge, 0, 1) ** 1.5)[..., None]
    a[..., 3] *= 0.955
    s, c = sheet(n)
    # The frame: a dark gap, a bevelled band, and a thread of gold inside it.
    cut(c, 3, 3, n - 6, n - 6, 20)
    c.set_line_width(6)
    c.set_source_rgba(0, 0, 0, 0.95)
    c.stroke()
    cut(c, 7, 7, n - 14, n - 14, 19)
    c.set_line_width(6)
    metal(c, 0, 0, n * 0.55, n, ("D9B878", "9A713B", "5E4020", "8A6434"))
    c.stroke()
    cut(c, 5, 5, n - 10, n - 10, 19.5)
    c.set_line_width(1.2)
    c.set_source_rgba(1, 0.93, 0.75, 0.55)
    c.stroke()
    cut(c, 10.5, 10.5, n - 21, n - 21, 18)
    c.set_line_width(1.6)
    c.set_source_rgba(0, 0, 0, 0.8)
    c.stroke()
    cut(c, 16, 16, n - 32, n - 32, 16)
    c.set_line_width(1.2)
    c.set_source_rgba(*rgb("B98B4A"), 0.45)
    c.stroke()
    # A bracket and a stud in each corner.
    for k in range(4):
        c.save()
        c.translate(n / 2, n / 2)
        c.rotate(k * math.pi / 2)
        c.translate(-n / 2, -n / 2)
        c.move_to(8, 48); c.line_to(8, 27); c.line_to(27, 8); c.line_to(48, 8); c.line_to(42, 17); c.line_to(31, 17)
        c.line_to(17, 31); c.line_to(17, 42)
        c.close_path()
        metal(c, 6, 6, 40, 40, ("F0D49A", "A97C41", "6B4822"))
        c.fill_preserve()
        c.set_line_width(1.2)
        c.set_source_rgba(0, 0, 0, 0.8)
        c.stroke()
        c.arc(22, 22, 4.2, 0, 7)
        g = cairo.RadialGradient(20.6, 20.6, 0.3, 22, 22, 4.6)
        g.add_color_stop_rgb(0, *rgb("FFF0C8")); g.add_color_stop_rgb(0.5, *rgb("C08E48")); g.add_color_stop_rgb(1, *rgb("3A2612"))
        c.set_source(g)
        c.fill()
        c.restore()
    return over(a, pixels(s))


@picture
def Slot():
    n = 128
    s, c = sheet(n)
    c.rectangle(4, 4, n - 8, n - 8)
    c.set_source_rgb(*rgb("0F0C0A"))
    c.fill()
    a = pixels(s)
    ys, xs = np.mgrid[:n, :n] / (n - 1)
    # Sunk in: in shadow along the top and left, and a little light on the floor of it.
    deep = np.clip(1 - np.minimum(xs, ys) / 0.2, 0, 1) ** 1.6
    lit = np.clip(1 - np.hypot(xs - 0.55, ys - 0.62) / 0.75, 0, 1)
    a[..., :3] = np.array(rgb("16110D")) * (0.75 + 1.5 * lit * (0.8 + 0.4 * grain(n, n, 2, 5)))[..., None] * (1 - 0.75 * deep)[..., None]
    a[..., 3] *= 0.96
    return a


@picture
def Rim():
    n = 128
    s, c = sheet(n)
    c.rectangle(3, 3, n - 6, n - 6)
    c.set_line_width(6)
    c.set_source_rgba(0, 0, 0, 0.9)
    c.stroke()
    c.rectangle(4.5, 4.5, n - 9, n - 9)
    c.set_line_width(4.5)
    metal(c, 0, 0, n * 0.4, n, ("FFFFFF", "C4C4C4", "7E7E7E", "A8A8A8"))
    c.stroke()
    c.rectangle(8.2, 8.2, n - 16.4, n - 16.4)
    c.set_line_width(1.4)
    c.set_source_rgba(0, 0, 0, 0.75)
    c.stroke()
    for x in (0, 1):
        for y in (0, 1):
            c.save()
            c.translate(x * n, y * n)
            c.scale(1 - 2 * x, 1 - 2 * y)
            c.move_to(2, 2); c.line_to(17, 2); c.line_to(11, 9); c.line_to(9, 11); c.line_to(2, 17); c.close_path()
            c.set_source_rgb(0.95, 0.95, 0.95)
            c.fill()
            c.restore()
    return pixels(s)


@picture
def Line():
    w, h = 512, 32
    s, c = sheet(w, h)
    g = cairo.LinearGradient(0, 0, w, 0)
    for at, al in ((0, 0), (0.42, 1), (0.58, 1), (1, 0)):
        g.add_color_stop_rgba(at, 1, 1, 1, al)
    c.set_source(g)
    c.rectangle(0, 15, w, 2)
    c.fill()
    c.set_source_rgb(1, 1, 1)
    for x, r in ((w / 2, 9), (w / 2 - 24, 4.5), (w / 2 + 24, 4.5)):
        c.move_to(x - r, 16); c.line_to(x, 16 - r); c.line_to(x + r, 16); c.line_to(x, 16 + r); c.close_path()
        c.fill()
    c.set_operator(cairo.OPERATOR_CLEAR)
    c.move_to(w / 2 - 4, 16); c.line_to(w / 2, 12); c.line_to(w / 2 + 4, 16); c.line_to(w / 2, 20); c.close_path()
    c.fill()
    return pixels(s)


@picture
def Medal():
    n = 256
    s, c = sheet(n)
    m = n / 2
    c.arc(m, m, 122, 0, 7); c.set_source_rgba(0, 0, 0, 0.85); c.fill()
    c.arc(m, m, 118, 0, 7); metal(c, 40, 20, 210, 240, ("F6DFAC", "B5874A", "5B3D1D", "A97C41")); c.fill()
    # Notches all round the rim.
    c.set_line_width(2.2)
    for k in range(48):
        t = k * math.pi / 24
        c.move_to(m + 106 * math.cos(t), m + 106 * math.sin(t)); c.line_to(m + 114 * math.cos(t), m + 114 * math.sin(t))
    c.set_source_rgba(0, 0, 0, 0.45); c.stroke()
    c.arc(m, m, 102, 0, 7); c.set_source_rgba(0, 0, 0, 0.9); c.fill()
    c.arc(m, m, 98, 0, 7); metal(c, 200, 230, 50, 30, ("E3C282", "8D6434", "4A3218")); c.fill()
    g = cairo.RadialGradient(m, m * 1.15, 8, m, m, 92)
    g.add_color_stop_rgb(0, *rgb("3A2A1C")); g.add_color_stop_rgb(1, *rgb("0E0A08"))
    c.arc(m, m, 91, 0, 7); c.set_source(g); c.fill()
    return pixels(s)


def glyph(draw):
    """A sign in pale gold, a little raised."""
    n = 128
    s, c = sheet(n)
    draw(c)
    shape = pixels(s)[..., 3]
    ys, xs = np.mgrid[:n, :n] / n
    up = gaussian_filter(shape, 1.6)
    gy, gx = np.gradient(up)
    light = np.clip(0.72 + 2.6 * (gx + gy) + 0.30 * (0.5 - ys), 0.25, 1.15)
    col = np.array(rgb("F2D08A")) * light[..., None]
    dark = np.zeros((n, n, 4)); dark[..., 3] = np.clip(gaussian_filter(np.roll(shape, 3, 0), 2.4) * 0.8, 0, 1)
    return over(dark, np.dstack([np.clip(col, 0, 1), shape]))


@picture
def Strength():
    def draw(c):  # a dumbbell
        c.translate(64, 64); c.rotate(-0.55)
        for x, w, h in ((-52, 13, 44), (-39, 15, 66), (24, 15, 66), (39, 13, 44)):
            c.rectangle(x, -h / 2, w - 2, h)
        c.rectangle(-26, -7, 52, 14)
        c.fill()
    return glyph(draw)


@picture
def Constitution():
    def draw(c):  # a heart
        c.move_to(64, 112)
        c.curve_to(20, 78, 12, 58, 14, 44); c.curve_to(17, 18, 50, 12, 64, 38)
        c.curve_to(78, 12, 111, 18, 114, 44); c.curve_to(116, 58, 108, 78, 64, 112)
        c.fill()
        c.set_operator(cairo.OPERATOR_CLEAR)
        c.set_line_width(6); c.set_line_join(cairo.LINE_JOIN_ROUND)
        c.move_to(8, 62); c.line_to(42, 62); c.line_to(51, 44); c.line_to(64, 82); c.line_to(76, 54); c.line_to(82, 62); c.line_to(122, 62)
        c.stroke()
    return glyph(draw)


@picture
def Intelligence():
    def draw(c):  # a light bulb, with a bright idea
        c.arc(64, 48, 32, 0.78 * math.pi, 2.22 * math.pi)
        c.curve_to(80, 78, 80, 82, 79, 88); c.line_to(49, 88); c.curve_to(48, 82, 48, 78, 64 + 32 * math.cos(0.78 * math.pi), 48 + 32 * math.sin(0.78 * math.pi))
        c.close_path(); c.fill()
        c.rectangle(50, 92, 28, 7); c.rectangle(52, 102, 24, 7); c.rectangle(57, 112, 14, 5); c.fill()
        c.set_line_width(7); c.set_line_cap(cairo.LINE_CAP_ROUND)
        for t in (-0.95, -0.5, 0.5 , 0.95, 0):
            a = -math.pi / 2 + t * 1.55
            c.move_to(64 + 43 * math.cos(a), 48 + 43 * math.sin(a)); c.line_to(64 + 46 * math.cos(a) + 5 * math.cos(a), 48 + 51 * math.sin(a))
        c.stroke()
        c.set_operator(cairo.OPERATOR_CLEAR)
        c.set_line_width(4.5)
        c.move_to(56, 86); c.line_to(52, 56); c.line_to(60, 62); c.line_to(64, 54); c.line_to(68, 62); c.line_to(76, 56); c.line_to(72, 86)
        c.stroke()
    return glyph(draw)


@picture
def Dexterity():
    def draw(c):  # a boot with a wing on it
        c.move_to(52, 20); c.line_to(84, 20); c.line_to(83, 64)
        c.curve_to(86, 76, 116, 78, 116, 98); c.line_to(52, 98); c.close_path(); c.fill()
        c.rectangle(50, 102, 68, 9); c.fill()
        for k, (y, l) in enumerate(((30, 46), (46, 40), (62, 30))):
            c.move_to(48, y); c.curve_to(34, y - 4, 48 - l * 0.8, y - 10, 48 - l, y - 18)
            c.curve_to(48 - l, y + 2, 30, y + 14, 48, y + 12); c.close_path(); c.fill()
        c.set_operator(cairo.OPERATOR_CLEAR)
        c.set_line_width(5)
        for y in (34, 48, 62):
            c.move_to(66, y); c.line_to(88, y)
        c.stroke()
    return glyph(draw)


@picture
def Plus():
    n = 128
    s, c = sheet(n)
    cut(c, 4, 4, n - 8, n - 8, 20); c.set_source_rgba(0, 0, 0, 0.9); c.fill()
    cut(c, 9, 9, n - 18, n - 18, 18); metal(c, 20, 0, 90, n, ("FFF0BE", "F0B840", "B87A1C", "7A4A10")); c.fill()
    cut(c, 17, 17, n - 34, n - 34, 14); metal(c, 20, 0, 90, n, ("E8A830", "C98A22", "8A5A14")); c.fill()
    for off, col in ((2.5, (0.25, 0.13, 0.02)), (0, rgb("FFF6DC"))):
        c.rectangle(56, 32 + off, 16, 64); c.rectangle(32, 56 + off, 64, 16)
        c.set_source_rgb(*col); c.fill()
    return pixels(s)


@picture
def Coin():
    n = 64
    s, c = sheet(n)
    c.arc(32, 34, 28, 0, 7); c.set_source_rgba(0, 0, 0, 0.8); c.fill()
    c.arc(32, 32, 27, 0, 7); metal(c, 10, 4, 54, 60, ("FFF0B0", "FFC021", "B87A10")); c.fill()
    c.arc(32, 32, 20, 0, 7); metal(c, 54, 60, 10, 4, ("FFD860", "D99A18", "A86C0C")); c.fill()
    c.set_source_rgb(*rgb("FFF3C0")); c.set_line_width(5)  # a pickaxe
    c.move_to(22, 44); c.line_to(41, 24); c.stroke()
    c.move_to(28, 20); c.curve_to(40, 18, 46, 24, 45, 37); c.stroke()
    return pixels(s)


@picture
def Gem():
    n = 64
    s, c = sheet(n)
    top, girdle, tip = 13, 27, 57
    faces = [([(16, top), (32, top), (22, girdle), (4, girdle)], "D98CFF"), ([(32, top), (48, top), (60, girdle), (42, girdle)], "B050F0"), ([(32, top), (42, girdle), (22, girdle)], "F2D0FF"),
             ([(4, girdle), (22, girdle), (32, tip)], "A83CE8"), ([(22, girdle), (42, girdle), (32, tip)], "C864FF"), ([(42, girdle), (60, girdle), (32, tip)], "7420B0")]
    for pts, col in faces:
        c.move_to(*pts[0])
        for p in pts[1:]:
            c.line_to(*p)
        c.close_path(); c.set_source_rgb(*rgb(col)); c.fill_preserve(); c.set_line_width(0.8); c.stroke()
    c.move_to(16, top); c.line_to(48, top); c.line_to(60, girdle); c.line_to(32, tip); c.line_to(4, girdle); c.close_path()
    c.set_source_rgba(0.12, 0, 0.2, 0.95); c.set_line_width(3); c.set_line_join(cairo.LINE_JOIN_ROUND); c.stroke()
    return pixels(s)


@picture
def Rays():
    """Added on top of what is behind it, so black is clear."""
    n = 512
    ys, xs = np.mgrid[:n, :n] - n / 2 + 0.5
    far, turn = np.hypot(xs, ys) / (n / 2), np.arctan2(ys, xs)
    beams = np.clip(np.cos(turn * 9) * 0.5 + np.cos(turn * 14 + 1) * 0.35 + 0.35, 0, 1) ** 1.8
    fade = np.clip(1 - far, 0, 1)
    v = np.clip(0.75 * beams * fade ** 1.6 + 0.8 * fade ** 4, 0, 1)
    return np.dstack([v, v, v, np.ones_like(v)])


for name, make in MADE.items():
    if len(sys.argv) > 1 and name not in sys.argv[1:]:
        continue
    a = (np.clip(make(), 0, 1) * 255 + 0.5).astype("uint8")
    Image.fromarray(a).save(os.path.join(OUT, "UI_" + name + ".png"))
    print("UI_" + name, a.shape[1], "x", a.shape[0])
