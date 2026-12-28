"""Every short sound in the game, and the loops of the cave, the fire and the telly."""
import os

from synth import *
from guests import CAST, lines


def grit(seed):
    r = rng(seed)
    return band(noise(0.03, seed), r.uniform(1200, 3000), r.uniform(4000, 9000)) * fall(0.03, r.uniform(0.006, 0.02))


def pebble(seed):
    r = rng(seed)
    f = r.uniform(500, 1900)
    return ringing([(f, 1, 0.03), (f * 2.7, 0.5, 0.02)], 0.07, seed) + band(noise(0.07, seed), 400, 3000) * fall(0.07, 0.02)


def rubble(seed):
    """A lump of stone landing on others: a clack with no note in it."""
    r = rng(seed)
    f = r.uniform(350, 1100)
    long = r.uniform(0.04, 0.09)
    return band(noise(long, seed), f * 0.6, f * 2.2) * fall(long, long * 0.35, 0.001) * 1.6 + band(noise(long, seed + 1), 1800, 4200) * fall(long, 0.006) * 0.4


def pick_on_rock(seed):
    """A point going into stone: a dull crack, the weight behind it, and what comes loose. Nothing in it rings."""
    r = rng(seed)
    n = int(0.16 * SR)
    weight = sine(np.geomspace(r.uniform(165, 205), 62, n)) * fall(0.16, 0.06, 0.001)
    split = band(noise(0.14, seed + 1), 260, 1500) * fall(0.14, 0.035, 0.0005)
    clack = band(noise(0.05, seed + 2), 900, 3400) * fall(0.05, 0.010, 0.0003)
    stone = ringing([(r.uniform(300, 360), 1, 0.030), (r.uniform(470, 560), 0.8, 0.022), (r.uniform(760, 900), 0.5, 0.014)], 0.08, seed)
    again = band(noise(0.06, seed + 5), 400, 2200) * fall(0.06, 0.014)
    x = mix((weight, 1.0), (split, 2.4), (clack, 1.5), (stone, 0.45), (again, 0.7, r.uniform(0.022, 0.034)),
            (scatter(rubble, 0.34, 9, seed + 3, 1.3), 0.55, 0.05), (scatter(grit, 0.3, 24, seed + 4, 1.4), 0.28, 0.03))
    return even(level(trim(cave(x, 0.09, 0.8, 4200)), 0.85, 1.5), -20)


def dig(seed, ice=False):
    if not ice:
        return pick_on_rock(seed)
    r = rng(seed)
    top = r.uniform(0.9, 1.12)
    metal = ringing([(f * top, a, d) for f, a, d in ((2140, 0.5, 0.09), (3310, 0.7, 0.07), (4870, 0.5, 0.05), (6920, 0.3, 0.035))], 0.3, seed)
    knock = mix((band(noise(0.25, seed + 1), 180, 900) * fall(0.25, 0.05), 2.2), (sine(np.linspace(210, 90, int(0.12 * SR))) * fall(0.12, 0.05), 0.9))
    crack = high(noise(0.05, seed + 2), 2500) * fall(0.05, 0.012)
    x = mix((metal, 0.32), (knock, 1.0), (crack, 0.5), (scatter(shard, 0.22, 7, seed + 3), 0.30, 0.02))
    return even(level(trim(cave(x, 0.10, 0.9)), 0.8), -21.5)


def shard(seed):
    r = rng(seed)
    f = r.uniform(2600, 7600)
    return ringing([(f, 1, 0.08), (f * 1.51, 0.6, 0.06), (f * 2.23, 0.3, 0.04)], 0.14, seed)


def crumble(seed, ice=False):
    x = mix((low(noise(0.7, seed), 900) * fall(0.7, 0.28), 1.6), (sine(np.linspace(120, 45, int(0.35 * SR))) * fall(0.35, 0.2), 0.9),
            (scatter(shard if ice else rubble, 0.55, 42, seed + 1, 1.6), 0.5), (scatter(grit, 0.6, 60, seed + 2, 1.5), 0.45))
    return even(level(trim(cave(x, 0.16, 1.1)), 0.9, 1.6), -11.5)


def soft_dig(seed):
    """Into earth: a thump and a scrape, with hardly any ring."""
    r = rng(seed)
    thump = sine(np.geomspace(r.uniform(150, 180), 60, int(0.16 * SR))) * fall(0.16, 0.06)
    push = band(noise(0.2, seed + 1), 250, 1800) * fall(0.2, 0.06, 0.004)
    return even(level(trim(cave(mix((thump, 1.0), (push, 1.4), (scatter(grit, 0.25, 26, seed + 2, 1.5), 0.6, 0.02)), 0.08, 0.7)), 0.8), -20)


def slump(seed, sand=False):
    """Dirt comes down in lumps. Sand just runs."""
    if sand:
        long = 0.9
        run = band(noise(long, seed), 1400, 7000) * fall(long, 0.34, 0.05) * (0.7 + 0.3 * low(noise(long, seed + 1), 30))
        x = mix((run, 1.2), (low(noise(0.4, seed + 2), 300) * fall(0.4, 0.14, 0.01), 1.2))
    else:
        x = mix((low(noise(0.5, seed), 600) * fall(0.5, 0.2), 1.8), (scatter(grit, 0.6, 90, seed + 1, 1.5), 0.8), (scatter(pebble, 0.5, 8, seed + 2, 1.5), 0.25))
    return even(level(trim(cave(x, 0.12, 0.9)), 0.85, 1.4), -13.5)


def coins(seed, count=6, long=0.3):
    def clink(s):
        f = rng(s).uniform(3400, 6200)
        return ringing([(f, 1, 0.12), (f * 1.34, 0.7, 0.10), (f * 2.12, 0.4, 0.05)], 0.2, s)
    return scatter(clink, long, count, seed, 1.0, 0.3)


def bell(f, seconds=1.0, soft=0.0):
    return ringing([(f, 1, seconds * 0.8), (f * 2.0, 0.45, seconds * 0.5), (f * 3.01, 0.22, seconds * 0.3), (f * 4.2, 0.12, seconds * 0.18)], seconds) * np.minimum(1, t_(seconds) / max(soft, 0.002))


def gold():
    return level(trim(cave(mix((bell(1318, 0.5), 0.4), (bell(1976, 0.7), 0.45, 0.07), (coins(3, 5, 0.18), 0.4)), 0.18)), 0.7)


def gem():
    notes = (1568, 2093, 2637, 3136)
    return level(trim(cave(mix(*[(bell(f, 0.9), 0.4, 0.06 * k) for k, f in enumerate(notes)], (scatter(shard, 0.35, 12, 8), 0.12)), 0.35, 1.8, 7000)), 0.7)


def swing(seed, heavy=False):
    r = rng(seed)
    long = 0.42 if heavy else r.uniform(0.2, 0.26)
    t = t_(long) / long
    peak = np.sin(np.pi * t ** (1.4 if heavy else 1.0))
    base = (160, 900) if heavy else (380, 1900)
    x = swept(noise(long, seed), base[0] + base[1] * peak * r.uniform(0.85, 1.15), 1.6) * peak ** 2
    if heavy:
        x = mix((x, 1.0), (sine(np.interp(t, [0, 0.6, 1], [60, 105, 55])) * peak ** 2, 0.35))
    return level(x, 0.7)


def hit(seed, heavy=False):
    r = rng(seed)
    f = r.uniform(130, 170) * (0.7 if heavy else 1)
    thud = sine(np.geomspace(f, f * 0.4, int(0.16 * SR))) * fall(0.16, 0.10)
    slap = band(noise(0.12, seed), 300, 2600) * fall(0.12, 0.03)
    wet = swept(noise(0.16, seed + 1), np.linspace(1500, 350, int(0.16 * SR)), 2.5) * fall(0.16, 0.07, 0.012)
    return level(mix((thud, 1.0), (slap, 0.7), (wet, 1.1, 0.01)), 0.8, 1.5)


def squelch(seed):
    r = rng(seed)
    bits = [(swept(noise(0.14, seed + k), np.linspace(r.uniform(700, 1600), 200, int(0.14 * SR)), 4) * fall(0.14, 0.07, 0.01), 1.0, 0.05 * k) for k in range(4)]
    return level(trim(cave(mix((hit(seed, True), 0.8), *bits), 0.12, 0.9)), 0.8)


def bow(seed):
    r = rng(seed)
    string = pluck(r.uniform(135, 150), 0.4, 0.9, 0.955, seed)
    creak = band(noise(0.05, seed), 900, 2400) * fall(0.05, 0.02)
    away = swept(noise(0.28, seed + 1), np.linspace(3600, 900, int(0.28 * SR)), 2.2) * fall(0.28, 0.16, 0.015)
    return level(mix((string, 0.9), (creak, 0.8), (away, 0.8, 0.01)), 0.75)


def staff(seed):
    r = rng(seed)
    n = int(0.32 * SR)
    f = np.geomspace(r.uniform(820, 960), 240, n)
    x = np.sin(2 * np.pi * np.cumsum(f) / SR + 3.0 * np.sin(2 * np.pi * np.cumsum(f * 1.51) / SR) * np.linspace(1, 0, n)) * fall(0.32, 0.2, 0.004)
    return level(trim(cave(mix((x, 0.7), (swept(noise(0.3, seed), np.linspace(5200, 700, int(0.3 * SR)), 3) * fall(0.3, 0.15), 0.6)), 0.2, 1.2)), 0.65)


def spark():
    r = rng(5)
    x = np.zeros(int(0.45 * SR))
    for k in range(16):
        i = int(r.uniform(0, 0.3) ** 1.2 * SR)
        z = band(noise(0.03, 60 + k), 1800, 11000) * fall(0.03, 0.014)
        x[i:i + len(z)] += z * r.uniform(0.4, 1)
    hum = np.sign(sine(np.full(int(0.35 * SR), 118.0) + 40 * low(noise(0.35, 9), 60))) * fall(0.35, 0.25)
    return level(trim(cave(mix((x, 1.0), (high(hum, 700), 0.35)), 0.2, 1.2)), 0.75)


def flare():
    long = 1.3
    shine = sum(sine(np.linspace(f * 0.5, f, int(long * SR))) * a for f, a in ((880, 0.5), (1320, 0.4), (1760, 0.35), (2640, 0.2)))
    return level(trim(cave(mix((shine * swell(long, 0.35, 0.9), 0.5), (swept(noise(long, 2), np.linspace(600, 7000, int(long * SR)), 1.2) * swell(long, 0.3, 0.9), 0.7)), 0.4, 2.2, 8000)), 0.65)


def heal():
    long = 1.6
    chord = sum(sine(f * (1 + 0.002 * k), long) * a for k, (f, a) in enumerate(((261.6, 0.6), (329.6, 0.5), (392.0, 0.5), (493.9, 0.35), (784, 0.2))))
    return level(trim(cave(mix((chord * swell(long, 0.25, 1.2), 0.5), *[(bell(f, 0.8), 0.18, 0.15 + 0.11 * k) for k, f in enumerate((1047, 1319, 1568, 1976, 2093))]), 0.45, 2.4, 6000)), 0.65)


def greater_heal():
    long = 2.2
    chord = sum(sine(f * (1 + 0.002 * k), long) * a for k, (f, a) in enumerate(((130.8, 0.6), (261.6, 0.6), (329.6, 0.5), (392.0, 0.5), (523.3, 0.4), (784, 0.3))))
    rise = [(bell(f, 1.0), 0.2, 0.12 + 0.09 * k) for k, f in enumerate((523, 659, 784, 1047, 1319, 1568, 2093, 2637))]
    return level(trim(cave(mix((chord * swell(long, 0.4, 1.5), 0.5), *rise), 0.5, 2.8, 6500)), 0.7)


def ice_bolt():
    n = int(0.4 * SR)
    away = swept(noise(0.4, 210), np.geomspace(7500, 1800, n), 2.0) * fall(0.4, 0.25, 0.01)
    return level(trim(cave(mix((scatter(shard, 0.16, 14, 211, 1.6), 0.6), (away, 0.8), (bell(2349, 0.4), 0.2)), 0.25, 1.4, 8000)), 0.7)


def ice_rain():
    long = 1.4
    wind = swept(noise(long, 212), np.linspace(1200, 5200, int(long * SR)), 1.4) * swell(long, 0.5, 0.7)
    return level(trim(cave(mix((wind, 0.8), (scatter(shard, 1.2, 40, 213, 0.7), 0.35)), 0.4, 2.0, 8000)), 0.65)


def ice_lands(seed):
    return even(trim(cave(mix((scatter(shard, 0.2, 16, seed, 2.2), 0.7), (high(noise(0.08, seed), 2500) * fall(0.08, 0.02), 0.6), (sine(np.geomspace(240, 90, int(0.12 * SR))) * fall(0.12, 0.06), 0.6)), 0.2, 1.2, 8000)), -18)


def crackle(long, count, seed):
    r = rng(seed)
    x = np.zeros(int((long + 0.05) * SR))
    for k in range(count):
        i = int(r.uniform(0, long) * SR)
        z = band(noise(0.03, seed + k), 1500, 10000) * fall(0.03, 0.012)
        x[i:i + len(z)] += z * r.uniform(0.3, 1)
    return x


def lightning_hands():
    n = int(0.5 * SR)
    buzz = np.sign(sine(np.full(n, 97.0) + 60 * low(noise(0.5, 220), 45) * 6)) * fall(0.5, 0.35)
    return level(trim(cave(mix((crackle(0.42, 34, 221), 1.0), (band(buzz, 500, 4000), 0.5), (high(noise(0.05, 222), 1500) * fall(0.05, 0.015), 1.2)), 0.25, 1.5)), 0.8, 1.4)


def thunder(seed):
    long = 1.6
    n = int(long * SR)
    crack = high(noise(0.09, seed), 900) * fall(0.09, 0.03)
    roll = swept(noise(long, seed + 1), np.geomspace(2600, 130, n), 0.7, "low") * fall(long, 0.7, 0.01)
    return level(trim(cave(mix((crack, 2.0), (crackle(0.14, 14, seed + 2), 1.1), (roll, 1.5, 0.02), (sine(np.geomspace(90, 40, n)) * fall(long, 0.5), 0.5)), 0.3, 2.2)), 0.9, 1.9)


def lightning_storm():
    long = 1.8
    n = int(long * SR)
    rumble = low(noise(long, 230), 180, 3) * swell(long, 0.7, 0.9)
    return level(trim(cave(mix((rumble, 3.0), (swept(noise(long, 231), np.linspace(400, 2400, n), 1.2) * swell(long, 0.9, 0.7), 0.4), (crackle(1.5, 18, 232), 0.25)), 0.4, 2.6)), 0.75, 1.4)


def blink():
    n = int(0.16 * SR)
    inn = swept(noise(0.16, 240), np.geomspace(500, 6000, n), 1.5) * (t_(0.16) / 0.16) ** 2
    out = swept(noise(0.3, 241), np.geomspace(5000, 400, int(0.3 * SR)), 1.5) * fall(0.3, 0.14)
    return level(trim(cave(mix((inn, 0.9), (out, 0.9, 0.2), (bell(880, 0.5), 0.25, 0.2), (bell(1319, 0.5), 0.2, 0.22)), 0.35, 1.8, 7000)), 0.65)


def fire_arrows():
    long = 0.8
    lit = swept(noise(long, 270), np.geomspace(500, 2600, int(long * SR)), 1.2) * swell(long, 0.12, 0.6)
    return level(trim(cave(mix((lit, 0.9), (scatter(grit, 0.6, 22, 271), 0.3), (pluck(110, 0.6, 0.9, 0.985, 272), 0.5, 0.05)), 0.25, 1.4, 7000)), 0.65)


def frost_arrows():
    away = swept(noise(0.7, 273), np.geomspace(6500, 2200, int(0.7 * SR)), 2.0) * swell(0.7, 0.1, 0.5)
    return level(trim(cave(mix((scatter(shard, 0.4, 20, 274, 1.2), 0.5), (away, 0.6), (bell(1760, 0.6), 0.2), (pluck(147, 0.6, 0.9, 0.985, 275), 0.5, 0.05)), 0.3, 1.6, 8000)), 0.6)


def haste():
    beats = [(swing(250 + k), 0.6, 0.11 * k) for k in range(4)]
    return level(trim(cave(mix(*beats, *[(bell(f, 0.4), 0.2, 0.10 * k) for k, f in enumerate((587, 740, 880, 1175, 1480))]), 0.3, 1.5, 7000)), 0.6)


def shield():
    long = 1.2
    hum = sum(sine(f, long) * a for f, a in ((110, 0.6), (165.5, 0.45), (221, 0.35), (442, 0.2))) * swell(long, 0.08, 0.9)
    return level(trim(cave(mix((hum, 0.7), (ringing([(660, 1, 0.8), (1330, 0.5, 0.6), (2210, 0.3, 0.4)], 1.0, 260), 0.3)), 0.35, 2.0, 6000)), 0.65)


def blocked():
    return level(trim(cave(mix((ringing([(520, 1, 0.25), (1170, 0.7, 0.2), (1990, 0.5, 0.14)], 0.4, 261), 0.6), (band(noise(0.05, 262), 400, 2500) * fall(0.05, 0.02), 0.6)), 0.2, 1.2)), 0.6)


def invulnerability():
    long = 2.2
    x = [(horn(f, 1.6, 3000), a, 0.05) for f, a in ((146.8, 0.5), (220, 0.4), (293.7, 0.45), (370, 0.35), (440, 0.35))]
    shine = [(bell(f, 1.2), 0.16, 0.25 + 0.07 * k) for k, f in enumerate((1175, 1480, 1760, 2349, 2960))]
    return level(trim(cave(mix(*x, *shine), 0.45, 2.8, 7000)), 0.8)


def leech():
    long = 0.7
    n = int(long * SR)
    suck = swept(noise(long, 270), np.geomspace(350, 2200, n), 3.0) * swell(long, 0.45, 0.15)
    return level(trim(cave(mix((suck, 1.0), (sine(np.geomspace(90, 210, n)) * swell(long, 0.4, 0.2), 0.6), (squelch(271), 0.4, 0.45)), 0.25, 1.5)), 0.7)


def tunnel():
    return level(trim(cave(mix(*[(crumble(280 + k), 0.8, 0.13 * k) for k in range(5)], (low(noise(1.0, 285), 160) * swell(1.0, 0.1, 0.6), 1.8)), 0.25, 1.8)), 0.9, 1.6)


def detector():
    beeps = [(sine(1320, 0.07) * swell(0.07, 0.005, 0.02), 0.6, at) for at in (0, 0.24, 0.44, 0.59, 0.70, 0.78, 0.84, 0.90, 0.96)]
    return level(trim(cave(mix(*beeps), 0.25, 1.5)), 0.5)


def bullet_time():
    """A long breath out, and a heart that has all the time in the world."""
    long = 2.6
    n = int(long * SR)
    drop = sine(np.geomspace(520, 38, n)) * fall(long, 1.7, 0.02)
    air = swept(noise(long, 290), np.geomspace(6500, 260, n), 1.1) * fall(long, 1.7, 0.03)
    # The same fall two octaves up, for anybody without big speakers.
    chord = sum(sine(np.geomspace(f, f * 0.25, n)) for f in (880, 1174.7, 1396.9)) * fall(long, 1.9, 0.02)
    beat = [(sine(np.geomspace(74, 42, int(0.2 * SR))) * fall(0.2, 0.1), a, at) for at, a in ((0.9, 1.0), (1.12, 0.6), (1.9, 0.9), (2.12, 0.5))]
    return level(trim(cave(mix((drop, 0.55), (air, 1.5), (chord, 0.16), *beat), 0.45, 3.0, 4500)), 0.8, 1.3)


def fireball():
    long = 0.9
    n = int(long * SR)
    roar = swept(noise(long, 4), np.interp(np.arange(n), [0, n * 0.12, n], [300, 2600, 260]), 0.9, "low") * fall(long, 0.7, 0.05)
    return level(trim(cave(mix((roar, 1.2), (sine(np.geomspace(150, 48, n)) * fall(long, 0.5, 0.02), 0.8), (scatter(grit, 0.6, 26, 9), 0.25)), 0.2, 1.4)), 0.85, 1.6)


def shatter():
    x = mix((scatter(shard, 0.7, 60, 4, 2.2), 0.6), (high(noise(0.3, 5), 3000) * fall(0.3, 0.09), 0.9), (sine(np.geomspace(300, 70, int(0.25 * SR))) * fall(0.25, 0.12), 0.9))
    return level(trim(cave(x, 0.35, 1.8, 8000)), 0.8)


def meteor():
    long = 1.1
    n = int(long * SR)
    fallen = swept(noise(long, 14), np.geomspace(3400, 160, n), 1.4) * swell(long, 0.7, 0.25)
    return level(trim(cave(mix((fallen, 1.2), (sine(np.geomspace(620, 60, n)) * swell(long, 0.6, 0.3), 0.35), (low(noise(long, 15), 200) * swell(long, 0.8, 0.2), 1.6)), 0.25, 1.8)), 0.8, 1.5)


def explode():
    long = 1.6
    n = int(long * SR)
    body = swept(noise(long, 21), np.geomspace(3800, 110, n), 0.7, "low") * fall(long, 0.9)
    return level(trim(cave(mix((body, 1.6), (sine(np.geomspace(95, 28, n)) * fall(long, 0.9), 1.3), (scatter(pebble, 1.1, 40, 22, 1.4), 0.2, 0.08)), 0.25, 1.8)), 0.95, 2.2)


def slam():
    long = 1.0
    n = int(long * SR)
    x = mix((sine(np.geomspace(90, 30, n)) * fall(long, 0.55), 1.4), (low(noise(long, 31), 700) * fall(long, 0.25), 1.6), (scatter(pebble, 0.7, 34, 32, 1.5), 0.3, 0.03))
    return level(trim(cave(x, 0.2, 1.4)), 0.9, 1.8)


def ultimate():
    long = 1.9
    n = int(long * SR)
    rise = swept(noise(0.35, 41), np.geomspace(300, 6000, int(0.35 * SR)), 1.0) * t_(0.35) / 0.35
    boom = mix((explode(), 0.9), (sine(np.geomspace(140, 26, n)) * fall(long, 1.3), 1.0))
    ring = sum(sine(f, long) * a for f, a in ((146.8, 0.5), (220, 0.4), (293.7, 0.4), (440, 0.25), (587.3, 0.15))) * fall(long, 1.6, 0.01)
    return level(trim(cave(mix((rise, 0.8), (boom, 1.0, 0.12), (ring, 0.35, 0.12)), 0.35, 2.6)), 0.95, 1.6)


def hero_hurt(seed):
    r = rng(seed)
    n = int(0.22 * SR)
    # A knock with a grunt somewhere in it.
    f = np.geomspace(r.uniform(170, 190), 105, n)
    voice = ((np.cumsum(f) / SR) % 1) * 2 - 1
    voice = band(voice, 480, 760) + 0.6 * band(voice, 1000, 1350) + 0.15 * band(noise(0.22, seed), 1500, 3500)
    return level(mix((hit(seed + 70), 0.8), (voice * fall(0.22, 0.13, 0.015), 1.0, 0.02)), 0.75)


def hero_down():
    long = 2.4
    n = int(long * SR)
    drone = sum(low(saw(f, long, k * 0.3), 500) for k, f in enumerate((73.4, 73.9, 110.0, 87.3))) * fall(long, 2.0, 0.05)
    return level(trim(cave(mix((hero_hurt(9), 0.7), (slam(), 0.6, 0.35), (drone, 0.30, 0.1), (sine(np.geomspace(220, 55, n)) * fall(long, 1.6, 0.1), 0.35)), 0.4, 3.0)), 0.85)


def jump():
    n = int(0.2 * SR)
    return level(swept(noise(0.2, 50), np.linspace(500, 1500, n), 1.4) * swell(0.2, 0.05, 0.13), 0.5)


def potion():
    out = []
    for k, f in enumerate((330, 390, 460)):
        n = int(0.12 * SR)
        out.append((sine(np.geomspace(f, f * 1.7, n)) * swell(0.12, 0.02, 0.08), 0.8, 0.15 * k))
        out.append((band(noise(0.1, 80 + k), 300, 1200) * fall(0.1, 0.05), 0.35, 0.15 * k))
    return level(mix(*out, (bell(1568, 0.7), 0.12, 0.5)), 0.6)


def horn(f, seconds, bright=2400):
    x = sum(saw(f * (1 + d), seconds, k * 0.37) for k, d in enumerate((-0.004, 0.0, 0.005))) / 3
    n = len(x)
    return swept(x, np.interp(np.arange(n), [0, 0.06 * SR, n], [300, bright, bright * 0.5]), 0.8, "low") * swell(seconds, 0.03, 0.12)


def level_up():
    seq = ((293.7, 0, 0.18), (370.0, 0.13, 0.18), (440.0, 0.26, 0.18), (587.3, 0.39, 0.9))
    x = mix(*[(horn(f, d), 0.55, at) for f, at, d in seq], (horn(440, 0.9), 0.3, 0.39), (horn(370, 0.9), 0.3, 0.39), *[(bell(f, 1.0), 0.12, 0.42 + 0.05 * k) for k, f in enumerate((1175, 1480, 1760, 2349))])
    return level(trim(cave(x, 0.35, 2.2, 6000)), 0.75)


def skill_learnt():
    gong = ringing([(146.8, 1, 1.8), (221, 0.7, 1.4), (349, 0.5, 1.1), (523, 0.4, 0.8), (811, 0.3, 0.5)], 2.0, 3)
    return level(trim(cave(mix((gong, 0.6), (horn(293.7, 0.35), 0.5, 0.05), (horn(440, 1.1), 0.5, 0.32), (horn(587.3, 1.1), 0.35, 0.32), (scatter(shard, 0.8, 18, 12), 0.10, 0.3)), 0.4, 2.6, 6000)), 0.75)


def skill_grew():
    return level(trim(cave(mix((horn(440, 0.22), 0.5), (horn(587.3, 0.7), 0.5, 0.16), (bell(1175, 0.9), 0.15, 0.18)), 0.35, 2.0, 6000)), 0.65)


def item_drop(rank=0):
    return level(trim(cave(mix((bell(784, 0.5), 0.35), (bell(1175, 0.8), 0.4, 0.08), (coins(7, 3, 0.1), 0.2)), 0.35, 1.8, 7000)), 0.6)


def item_found():
    return level(trim(cave(mix((bell(587, 0.5), 0.35), (bell(880, 0.5), 0.35, 0.09), (bell(1175, 0.9), 0.4, 0.18), (hit(3), 0.25)), 0.3, 1.8, 7000)), 0.65)


def map_found():
    rustle = scatter(lambda s: band(noise(0.05, s), 1500, 7000) * swell(0.05, 0.01, 0.03), 0.5, 16, 3)
    return level(trim(cave(mix((rustle, 0.5), (bell(659, 0.9), 0.3, 0.35), (bell(988, 1.1), 0.3, 0.5)), 0.3)), 0.6)


def buy():
    return level(trim(cave(mix((coins(11, 9, 0.35), 0.6), (band(noise(0.06, 4), 500, 2500) * fall(0.06, 0.03), 0.5, 0.36), (bell(1568, 0.5), 0.25, 0.38)), 0.12, 0.9)), 0.65)


def too_dear():
    knock = lambda f: sine(np.geomspace(f, f * 0.8, int(0.14 * SR))) * fall(0.14, 0.1) + 0.4 * band(noise(0.14, 6), 200, 700) * fall(0.14, 0.05)
    return level(mix((knock(190), 1.0), (knock(140), 1.0, 0.16)), 0.55)


def gate_seal():
    iron = ringing([(212, 1, 0.9), (487, 0.8, 0.7), (893, 0.6, 0.5), (1430, 0.5, 0.4), (2210, 0.3, 0.3)], 1.3, 5)
    grind = band(noise(0.35, 51), 150, 900) * swell(0.35, 0.2, 0.05)
    return level(trim(cave(mix((grind, 1.0), (slam(), 1.2, 0.3), (iron, 0.35, 0.3)), 0.35, 2.6)), 0.95, 1.6)


def gate_open():
    long = 1.2
    grind = band(noise(long, 52), 110, 700) * (0.6 + 0.4 * np.sign(sine(23, long)) * low(noise(long, 53), 40) * 4) * swell(long, 0.2, 0.5)
    return level(trim(cave(mix((grind, 1.2), (slam(), 0.5, 0.95)), 0.35, 2.2)), 0.8)


def boss_fell():
    return level(trim(cave(mix((hit(90, True), 0.9), (slam(), 0.7, 0.18), (hit(91, True), 0.5, 0.42)), 0.25, 1.6)), 0.85)


def growl(seconds, f, seed):
    n = int(seconds * SR)
    pitch = f * (1 + 0.10 * np.sin(np.linspace(0, 5, n)) + 0.05 * low(noise(seconds, seed), 25) * 8)
    x = ((np.cumsum(pitch) / SR) % 1) * 2 - 1
    x = x * (1 + 0.7 * sine(27, seconds)) + 0.5 * noise(seconds, seed + 1)
    return (band(x, 220, 520) + 0.7 * band(x, 800, 1200) + 0.5 * low(x, 160)) * swell(seconds, 0.12, 0.35)


def boss_rose():
    return level(trim(cave(growl(1.1, 62, 61), 0.4, 2.4)), 0.8, 1.6)


def box(f, seconds=1.1):
    """One tine of a music box."""
    return ringing([(f, 1, seconds * 0.7), (f * 2.76, 0.25, seconds * 0.25), (f * 5.4, 0.12, 0.08)], seconds)


def child_freed():
    notes = (1175, 1480, 1760)
    return level(trim(cave(mix((crumble(77), 0.7), *[(box(f), 0.35, 0.45 + 0.2 * k) for k, f in enumerate(notes)]), 0.35, 2.4, 6000)), 0.8)


def went_home():
    tune = ((1175, 0), (1480, 0.35), (1760, 0.7), (1568, 1.05), (1480, 1.4), (1319, 1.75), (1175, 2.1))
    pad = sum(sine(f * (1 + 0.0015 * k), 4.2) for k, f in enumerate((293.7, 370, 440, 587.3))) * swell(4.2, 1.2, 2.2)
    return level(trim(cave(mix((pad, 0.10), *[(box(f, 1.5), 0.4, at) for f, at in tune]), 0.45, 3.0, 6000)), 0.7)


def drum(seed=0, f=96.0, long=0.9):
    n = int(long * SR)
    skin = sine(np.geomspace(f, f * 0.52, n)) * fall(long, 0.55, 0.002)
    slap = low(noise(0.09, seed), 1400) * fall(0.09, 0.035)
    return mix((skin, 1.0), (slap, 0.75))


def boss_card():
    roll = [(drum(k, 78), 0.10 + 0.05 * k, 0.07 * k) for k in range(12)]
    brass = [(horn(f, 1.5, 1700), a, 0.9) for f, a in ((73.4, 0.6), (110, 0.4), (146.8, 0.45), (155.6, 0.35), (220, 0.25))]
    return level(trim(cave(mix(*roll, (drum(30, 70, 1.6), 1.5, 0.9), (explode(), 0.35, 0.9), *brass), 0.4, 3.0)), 0.95, 1.5)


def tick():
    return level(ringing([(1900, 1, 0.03), (3100, 0.5, 0.02)], 0.06), 0.35)


def pick():
    return level(trim(cave(mix((ringing([(620, 1, 0.09), (1240, 0.5, 0.07), (1980, 0.3, 0.05)], 0.2), 0.8), (band(noise(0.05, 2), 300, 1500) * fall(0.05, 0.02), 0.6)), 0.2, 1.0)), 0.5)


# ---- What you hit things with --------------------------------------------------------------------
# Each has the blow in it already, so it takes the place of a plain hit. They leave the bass to the explosions.

def blow(seed, long=0.12, f=190.0):
    """A small thump for the front of something else."""
    f *= rng(seed).uniform(0.93, 1.07)
    return mix((sine(np.geomspace(f, f * 0.5, int(long * SR))) * fall(long, long * 0.6), 1.0), (band(noise(0.06, seed), 300, 2400) * fall(0.06, 0.02), 0.6))


GLASS = ((1.0, 1.0, 0.30), (2.32, 0.7, 0.22), (4.25, 0.45, 0.13), (6.63, 0.25, 0.08))  # the ways a wine glass rings


def glass(f, seconds, seed=0, long=1.0):
    return ringing([(f * a, b, c * long) for a, b, c in GLASS] + [(f * 1.004, 0.6, 0.3 * long)], seconds, seed, 0.002)


def ghost_swing(seed):
    r = rng(seed)
    long = r.uniform(0.32, 0.36)
    t = t_(long) / long
    hump = np.sin(np.pi * t ** 0.8) ** 2
    air = swept(noise(long, seed), 1500 + 2900 * hump * r.uniform(0.9, 1.1), 2.6) * hump
    # Three notes that are nearly the same waver against each other.
    voice = sum(sine(f * (1 + 0.012 * np.sin(np.pi * t))) * a for f, a in ((880, 0.5), (886, 0.5), (1174.7, 0.45), (1183, 0.35), (2349, 0.2))) * hump
    return even(trim(cave(mix((air, 0.9), (voice, 0.28)), 0.45, 1.3, 7000)), -15)


def ghost_hit(seed):
    puff = low(noise(0.16, seed), 900) * fall(0.16, 0.07, 0.006)
    through = swept(noise(0.3, seed + 1), np.geomspace(1100, 4200, int(0.3 * SR)), 2.4) * swell(0.3, 0.06, 0.22)
    note = (587.3, 698.5, 880.0)[seed % 3]
    return even(trim(cave(mix((puff, 1.3), (blow(seed, 0.1, 210), 0.45), (through, 0.7), (glass(note, 0.5, seed, 1.2) * np.minimum(1, t_(0.5) / 0.012), 0.16, 0.02)), 0.35, 1.2, 6000)), -14)


def punch(seed):
    """A pat, more than anything."""
    r = rng(seed)
    n = int(0.08 * SR)
    pat = low(noise(0.09, seed), 750) * fall(0.09, 0.04, 0.004)
    body = sine(np.geomspace(r.uniform(225, 255), 150, n)) * fall(0.08, 0.05, 0.004)
    sleeve = band(noise(0.12, seed + 1), 900, 3200) * swell(0.12, 0.02, 0.09)
    return even(mix((pat, 1.5), (body, 0.7), (sleeve, 0.22, 0.01)), -16)


def obsidian(seed):
    """Glass a yard thick. It rings, the pick bounces off, and nothing at all comes away."""
    r = rng(seed)
    f = 1174.7 * r.uniform(0.985, 1.015)
    click = high(noise(0.02, seed), 3500) * fall(0.02, 0.006)
    dead = ringing([(293.7, 1, 0.07), (613, 0.8, 0.05)], 0.12, seed)
    return even(trim(cave(mix((glass(f, 0.8, seed, 1.5), 0.42), (click, 0.9), (dead, 0.7), (glass(f * 1.5, 0.2, seed + 1, 0.3), 0.13, 0.075), (click, 0.22, 0.075)), 0.16, 1.2, 8000)), -14)


def pan_hit(seed):
    r = rng(seed)
    f = 440 * r.uniform(0.975, 1.03)
    bong = ringing([(f, 1, 0.55), (f * 1.008, 0.7, 0.5), (f * 2.02, 0.75, 0.38), (f * 3.17, 0.6, 0.26), (f * 4.71, 0.4, 0.16), (f * 7.3, 0.25, 0.07)], 0.75, seed)
    return even(trim(cave(mix((bong, 0.45), (blow(seed), 0.9), (high(noise(0.015, seed), 2000) * fall(0.015, 0.005), 0.5)), 0.12, 0.9)), -13)


def wood_hit(seed):
    r = rng(seed)
    f = r.uniform(400, 480)
    knock = ringing([(f, 1, 0.075), (f * 2.76, 0.7, 0.045), (f * 5.4, 0.35, 0.025)], 0.16, seed)
    return even(trim(cave(mix((knock, 0.9), (blow(seed), 0.8), (band(noise(0.04, seed), 700, 4000) * fall(0.04, 0.012), 0.6)), 0.08, 0.7)), -14)


def bread_hit(seed):
    """Three days old: a thock like wood, then the crust goes."""
    f = rng(seed).uniform(255, 300)
    thock = ringing([(f, 1, 0.06), (f * 1.9, 0.6, 0.04)], 0.14, seed)
    crust = scatter(lambda k: band(noise(0.012, k), 1300, 5200) * fall(0.012, 0.005), 0.13, 26, seed, 1.7, 0.6)
    crumbs = scatter(lambda k: band(noise(0.008, k), 3000, 8000) * fall(0.008, 0.003), 0.3, 12, seed + 1, 1.0, 0.5)
    return even(trim(mix((thock, 1.0), (low(noise(0.08, seed), 900) * fall(0.08, 0.035), 0.9), (crust, 0.9, 0.012), (crumbs, 0.25, 0.1))), -14)


def alarm_hit(seed):
    """It goes off when it lands. Both bells."""
    r = rng(seed)
    out = [(blow(seed), 1.0), (ringing([(1240, 1, 0.04), (3020, 0.7, 0.03)], 0.08, seed), 0.35)]
    for k in range(9):
        f = (1760, 2093)[k % 2]
        out.append((ringing([(f, 1, 0.22), (f * 2.41, 0.5, 0.12), (f * 3.9, 0.25, 0.06)], 0.3, seed + k), 0.26 * r.uniform(0.8, 1) * (1 - 0.06 * k), 0.02 + 0.042 * k))
    return even(trim(cave(mix(*out), 0.12, 0.9)), -14)


def blade_hit(seed):
    r = rng(seed)
    n = int(0.16 * SR)
    slice_ = swept(noise(0.16, seed), np.geomspace(7800, 2100, n), 1.8) * fall(0.16, 0.09, 0.006)
    f = r.uniform(2250, 2450)
    steel = ringing([(f, 1, 0.16), (f * 1.47, 0.8, 0.12), (f * 2.09, 0.6, 0.08), (f * 2.9, 0.3, 0.05)], 0.3, seed)
    wet = swept(noise(0.12, seed + 1), np.linspace(1500, 400, int(0.12 * SR)), 2.5) * fall(0.12, 0.06, 0.012)
    return even(trim(cave(mix((slice_, 1.2), (steel, 0.17), (blow(seed), 0.35), (wet, 0.9, 0.015)), 0.08, 0.7)), -14)


def paperwork_hit(seed):
    """A sledgehammer with forms nailed to it."""
    iron = ringing([(233, 1, 0.16), (587, 0.8, 0.13), (1010, 0.6, 0.09), (1630, 0.4, 0.06)], 0.35, seed)
    forms = scatter(lambda k: band(noise(0.03, k), 1800, 7500) * swell(0.03, 0.006, 0.02), 0.28, 11, seed, 0.9, 0.5)
    return even(trim(cave(mix((hit(seed, True), 0.8), (iron, 0.45), (band(noise(0.05, seed), 300, 2500) * fall(0.05, 0.02), 0.8), (forms, 0.4, 0.05)), 0.14, 1.0)), -12.5)


def arrow_hit(seed):
    """In it goes, and what is left outside shivers."""
    r = rng(seed)
    f = r.uniform(150, 180)
    shaft = ringing([(f * 2.1, 1, 0.10), (f * 4.6, 0.5, 0.06)], 0.2, seed) * (1 + 0.6 * sine(38, 0.2))
    wet = swept(noise(0.09, seed + 1), np.linspace(1800, 500, int(0.09 * SR)), 2.5) * fall(0.09, 0.045, 0.006)
    return even(trim(mix((blow(seed, 0.09, 240), 0.9), (high(noise(0.02, seed), 2500) * fall(0.02, 0.006), 0.7), (wet, 0.9, 0.006), (shaft, 0.35, 0.012))), -14)


def magic_hit(seed):
    r = rng(seed)
    n = int(0.22 * SR)
    f = np.geomspace(r.uniform(1300, 1500), 300, n)
    zing = np.sin(2 * np.pi * np.cumsum(f) / SR + 2.0 * np.sin(2 * np.pi * np.cumsum(f * 1.41) / SR)) * fall(0.22, 0.11, 0.003)
    fizz = swept(noise(0.26, seed), np.linspace(6000, 1200, int(0.26 * SR)), 2.4) * fall(0.26, 0.13, 0.004)
    return even(trim(cave(mix((blow(seed, 0.1, 170), 0.8), (zing, 0.4), (fizz, 0.8)), 0.18, 1.0)), -14)


def gate_hit(seed):
    """Iron bars as thick as your arm."""
    r = rng(seed)
    f = 262 * r.uniform(0.98, 1.02)
    bars = ringing([(f, 1, 0.5), (f * 2.3, 0.8, 0.4), (f * 4.21, 0.6, 0.26), (f * 6.8, 0.4, 0.15), (f * 9.9, 0.25, 0.08)], 0.8, seed)
    rattle = scatter(lambda k: ringing([(1180 + 90 * (k % 5), 1, 0.03), (2700, 0.5, 0.02)], 0.06, k), 0.25, 6, seed, 1.4, 0.6)
    return even(trim(cave(mix((bars, 0.5), (blow(seed, 0.1, 160), 0.7), (rattle, 0.2, 0.04)), 0.25, 1.6)), -13)


def saved():
    """A heart stops, thinks about it, and a choir that had already started is told to go home."""
    thump = lambda f: sine(np.geomspace(f, f * 0.5, int(0.2 * SR))) * fall(0.2, 0.12, 0.004)
    halo = [(bell(f, 1.5), 0.22, 0.42 + 0.06 * k) for k, f in enumerate((587.3, 740, 880, 1174.7, 1480))]
    return level(trim(cave(mix((thump(95), 1.0), (thump(80), 0.7, 0.16), *halo, (horn(293.7, 1.1), 0.35, 0.46), (horn(440, 1.1), 0.35, 0.46)), 0.4, 2.4, 6500)), 0.75)


def stone_lands(seed):
    """A bit of the roof, and the bits of the bit."""
    r = rng(seed)
    f = r.uniform(85, 115)
    thud = sine(np.geomspace(f, f * 0.45, int(0.22 * SR))) * fall(0.22, 0.13, 0.003)
    crack = band(noise(0.09, seed), 500, 3600) * fall(0.09, 0.025)
    return even(trim(cave(mix((thud, 1.0), (crack, 0.8), (scatter(grit, 0.3, 14, seed, 1.5, 0.7), 0.5, 0.03)), 0.25, 1.6)), -15)


def cave_in():
    """All of it. Rocks closer and closer together, then one very large one, and then nothing."""
    long = 3.4
    t = t_(long) / long
    roar = low(noise(long, 400), 240) * (0.15 + 0.85 * t ** 1.6) * 3.0
    grind = band(noise(long, 401), 200, 1400) * (0.1 + 0.6 * t ** 2)
    rocks = [(stone_lands(410 + k % 9), 0.35 + 0.65 * (k / 46), long * (1 - (1 - k / 46) ** 0.62)) for k in range(46)]
    end = mix((slam(), 1.6), (sine(np.geomspace(70, 24, int(1.1 * SR))) * fall(1.1, 0.7, 0.004), 1.6), (scatter(pebble, 1.6, 40, 402, 1.6, 0.8), 0.35, 0.25))
    return level(trim(cave(mix((roar, 0.9), (grind, 0.5), *[(a if a.ndim == 1 else a.mean(1), b, c) for a, b, c in rocks], (end if end.ndim == 1 else end.mean(1), 1.3, long - 0.25)), 0.3, 2.6)), 0.97, 1.8)


# ---- Voices ------------------------------------------------------------------------------

VOICES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "voices")


def voice(name, wet, seconds, deeper=1.0, body=0.0, loud=-15):
    """A line from the voices folder, said in the cave. Tools/make_voices.py records them."""
    from scipy.io import wavfile
    from scipy.signal import resample
    rate, x = wavfile.read(os.path.join(VOICES, name + ".wav"))
    x = x.astype(float) / 32768
    x = resample(x, int(len(x) * SR / rate * deeper))
    x = high(x, 80)
    if body:
        x = x + body * low(x, 220)
    return even(trim(cave(x, wet, seconds, 4200)), loud)


def late(name, who):
    """Somebody dead, sitting quite close, in a cave, who is not entirely there."""
    from scipy.io import wavfile
    from scipy.signal import resample
    rate, x = wavfile.read(os.path.join(VOICES, name + ".wav"))
    deeper = CAST[who][2]
    x = high(resample(x.astype(float) / 32768, int(len(x) * SR / rate * deeper)), 80)
    x = x + (0.35 * low(x, 240) if deeper > 1.1 else 0)
    at = np.arange(len(x))
    behind = np.interp(at - 0.021 * SR + 60 * np.sin(2 * np.pi * 0.9 * at / SR), at, x)
    return even(trim(cave(x + 0.38 * behind, 0.30, 1.9, 5200)), -15)


def tink(seed, top=1.0, long=0.6):
    """A hammer on an anvil, with something soft and hot in between."""
    r = rng(seed)
    f = r.uniform(0.985, 1.02) * top
    ring = ringing([(1210 * f, 0.8, long * 0.55), (2874 * f, 0.7, long * 0.45), (3921 * f, 0.5, long * 0.3), (6033 * f, 0.25, long * 0.16)], long, seed)
    knock = mix((sine(np.geomspace(210, 90, int(0.1 * SR))) * fall(0.1, 0.035), 1.0), (band(noise(0.05, seed + 1), 700, 3600) * fall(0.05, 0.009), 1.0))
    return mix((ring, 0.42), (knock, 1.1))


def hammer(seed):
    return even(trim(cave(mix((tink(seed), 1.0), (tink(seed + 5, 1.04, 0.3), 0.22, 0.13)), 0.20, 1.2, 6000)), -21)


def weld():
    """Three things becoming one: a blow for each, and into the bucket with it."""
    long = 1.1
    steam = swept(noise(long, 1741), np.geomspace(8000, 1800, int(long * SR)), 0.8) * fall(long, 0.36, 0.02)
    x = mix((tink(1731, 0.94), 0.8), (tink(1732, 0.94), 0.85, 0.24), (tink(1733, 0.84, 0.9), 1.25, 0.52), (slam(), 0.35, 0.52), (steam, 0.55, 0.95),
            (bell(587, 0.7), 0.22, 1.32), (bell(880, 1.1), 0.25, 1.44))
    return level(trim(cave(x, 0.3, 2.0, 7000)), 0.8, 1.2)


def hone():
    """A few turns of the wheel, and a shine."""
    long = 0.75
    turn = 0.6 + 0.4 * sine(9, long)
    wheel = (band(noise(long, 1751), 2600, 6800) + 0.4 * band(saw(410, long), 1200, 4000)) * turn * swell(long, 0.08, 0.2)
    x = mix((wheel, 0.5), (scatter(grit, long, 26, 1752, 1.0), 0.2), (tink(1753, 1.3, 0.7), 0.5, 0.7), (bell(1568, 0.9), 0.25, 0.78), (bell(2349, 1.1), 0.22, 0.88), (scatter(shard, 0.5, 14, 1754), 0.10, 0.8))
    return level(trim(cave(x, 0.28, 1.6, 7000)), 0.7)


def ascend():
    """The heavens open. They have not been oiled."""
    long = 4.2
    t = t_(long)
    def sung(f, seed):
        x = sum((((np.cumsum(f * (1 + d + 0.005 * np.sin(2 * np.pi * (4.7 + 0.4 * k) * t + k + seed))) / SR + 0.23 * k) % 1) * 2 - 1) for k, d in enumerate((-0.006, -0.002, 0.003, 0.007))) / 4
        return (band(x, 560, 860) + 0.6 * band(x, 980, 1320) + 0.25 * band(x, 2300, 2900)) * swell(long, 0.5, 1.6)
    chord = mix(*[(sung(f, k), a) for k, (f, a) in enumerate(((146.8, 0.9), (220.0, 0.8), (293.7, 0.8), (370.0, 0.7), (440.0, 0.6), (587.3, 0.55)))])
    long_creak = 0.7
    creak = band((np.cumsum(np.interp(t_(long_creak), [0, 0.35, 0.7], [95, 150, 120])) / SR % 1) * 2 - 1, 700, 2400) * swell(long_creak, 0.1, 0.2)
    x = mix((tink(1761, 0.8, 1.2), 1.0), (explode(), 0.5, 0.05), (creak, 0.16, 0.35), (chord, 1.25, 0.75), (horn(293.7, 1.4), 0.30, 0.85), (horn(440, 1.4), 0.26, 0.85), (horn(587.3, 1.9), 0.26, 1.15),
            (scatter(shard, 2.6, 70, 1762, 1.0), 0.13, 0.9), *[(bell(f, 1.6), 0.12, 1.1 + 0.16 * k) for k, f in enumerate((587, 740, 880, 1175, 1480, 1760))])
    return level(trim(cave(x, 0.45, 3.2, 7000)), 0.85, 1.2)


def twang(seed, windows=False):
    """A rubber band. Whatever is being fired hardly comes into it."""
    r = rng(seed)
    long = 0.34
    t = t_(long)
    f = 146.8 * r.uniform(0.97, 1.03) * (1 + 0.55 * np.exp(-t * 30)) * (1 + 0.05 * np.sin(2 * np.pi * 17 * t) * np.exp(-t * 9))
    phase = 2 * np.pi * np.cumsum(f) / SR
    band_ = sum(np.sin(phase * k) / k ** 0.8 for k in range(1, 9)) * fall(long, 0.2)
    snap = band(noise(0.03, seed), 1200, 6000) * fall(0.03, 0.008)
    away = swept(noise(0.22, seed + 1), np.linspace(3200, 1000, int(0.22 * SR)), 2.2) * fall(0.22, 0.13, 0.015)
    tinkle = [(scatter(shard, 0.22, 11, seed + 2, 1.2), 0.22, 0.06)] if windows else []
    return even(trim(mix((high(band_, 170), 0.4), (snap, 0.7), (away, 0.6, 0.01), *tinkle)), -14)


def boomerang_throw(seed):
    """A grunt of wood leaving the hand, and the first two turns of it."""
    long = 0.42
    away = swept(noise(long, seed), np.geomspace(500, 1900, int(long * SR)), 2.4) * (0.35 + 0.65 * np.abs(np.sin(2 * np.pi * 4.2 * t_(long)))) * swell(long, 0.05, 0.25)
    creak = ringing([(310, 1, 0.03), (790, 0.4, 0.015)], 0.08, seed)
    return even(trim(cave(mix((away, 1.0), (creak, 0.35)), 0.12, 1.0)), -15)


def boomerang_whirl(seed):
    """One turn of it going past: a soft wup, lower than any arrow."""
    r = rng(seed)
    long = 0.13
    top = r.uniform(620, 760)
    air = swept(noise(long, seed), np.concatenate([np.geomspace(260, top, int(long * SR) // 2), np.geomspace(top, 300, int(long * SR) - int(long * SR) // 2)]), 3.0) * swell(long, 0.05, 0.07)
    hum = sine(np.geomspace(170, 120, int(long * SR))) * swell(long, 0.05, 0.07)
    return even(trim(cave(mix((air, 1.0), (hum, 0.5)), 0.08, 0.7)), -22)


def boomerang_hit(seed):
    """Hollow, and rather pleased with itself."""
    f = rng(seed).uniform(520, 600)
    tock = ringing([(f, 1, 0.06), (f * 2.62, 0.7, 0.035), (f * 4.9, 0.3, 0.015)], 0.2, seed)
    thud = sine(np.geomspace(190, 80, int(0.12 * SR))) * fall(0.12, 0.04)
    return even(trim(cave(mix((tock, 1.0), (thud, 0.9), (band(noise(0.03, seed), 800, 5000) * fall(0.03, 0.008), 0.5)), 0.12, 0.9)), -13)


def boomerang_catch():
    """Slap, into the palm."""
    slap = band(noise(0.06, 5), 700, 4200) * fall(0.06, 0.012)
    palm = sine(np.geomspace(240, 130, int(0.09 * SR))) * fall(0.09, 0.03)
    wood = ringing([(430, 1, 0.025), (1120, 0.4, 0.012)], 0.09, 6)
    return even(trim(cave(mix((slap, 0.9), (palm, 0.8), (wood, 0.6, 0.008)), 0.08, 0.7)), -16)


def till(seed):
    """The beep of a till that is about to ask for help."""
    beep = (sine(1174.7, 0.09) + 0.3 * sine(3524, 0.09)) * swell(0.09, 0.004, 0.02)
    return even(trim(cave(mix((staff(seed), 0.9), (beep, 0.3, 0.015)), 0.08, 0.8)), -14)


# ---- Things --------------------------------------------------------------------------------------

def cloth(seed, long, a=500, b=3800):
    rub = low(np.abs(noise(long, seed + 1)), 22)
    return band(noise(long, seed), a, b) * np.clip(rub / rub.max(), 0, 1) ** 2 * swell(long, long * 0.3, long * 0.4)


def put_on():
    pop = lambda k, f: ringing([(f, 1, 0.03), (f * 2.3, 0.6, 0.02)], 0.06, k)
    return even(trim(cave(mix((cloth(301, 0.26), 1.0), (cloth(302, 0.2, 800, 5000), 0.9, 0.17), (pop(3, 880), 0.45, 0.36), (pop(4, 1174.7), 0.5, 0.47), (bell(1174.7, 0.6), 0.10, 0.47)), 0.16, 1.0)), -15)


def in_bag():
    flop = low(noise(0.16, 311), 520) * fall(0.16, 0.08, 0.008)
    return even(trim(cave(mix((cloth(312, 0.22, 400, 2600), 0.8), (flop, 1.6, 0.15), (sine(np.geomspace(170, 95, int(0.1 * SR))) * fall(0.1, 0.06), 0.6, 0.15),
                              (coins(313, 3, 0.06), 0.12, 0.19), (ringing([(1480, 1, 0.03), (2790, 0.6, 0.02)], 0.06, 5), 0.22, 0.36)), 0.12, 0.9)), -15.5)


def mana():
    """The same three gulps as for health, but it fizzes, and it goes to your head."""
    out = []
    for k, f in enumerate((440, 523.3, 587.3)):
        n = int(0.11 * SR)
        out.append((sine(np.geomspace(f, f * 1.7, n)) * swell(0.11, 0.02, 0.07), 0.7, 0.14 * k))
        out.append((band(noise(0.1, 320 + k), 500, 1800) * fall(0.1, 0.05), 0.3, 0.14 * k))
    fizz = scatter(lambda k: sine(rng(k).uniform(3000, 6500), 0.012) * fall(0.012, 0.006), 0.7, 70, 321, 0.8, 0.7)
    shine = (sine(np.geomspace(587.3, 1174.7, int(0.6 * SR))) + 0.6 * sine(np.geomspace(885, 1770, int(0.6 * SR)))) * swell(0.6, 0.3, 0.28)
    return even(trim(cave(mix(*out, (fizz, 0.16, 0.12), (shine, 0.11, 0.3)), 0.28, 1.6, 7000)), -14)


def scroll():
    """Unrolled in a hurry. It goes under the spell that is on it, so it is all high up and soon over."""
    crackles = scatter(lambda k: band(noise(0.02, k), 2600, 9000) * fall(0.02, 0.008), 0.26, 24, 331, 0.9, 0.2)
    pull = swept(noise(0.28, 332), np.geomspace(2200, 6500, int(0.28 * SR)), 1.6) * swell(0.28, 0.16, 0.06)
    snap = band(noise(0.03, 333), 1500, 7000) * fall(0.03, 0.01)
    return even(trim(mix((crackles, 0.7), (pull, 0.8), (snap, 1.1, 0.27))), -15)


def book():
    """The cover, a lot of pages, and then the penny drops."""
    cover = mix((low(noise(0.12, 341), 700) * fall(0.12, 0.05), 1.4), (sine(np.geomspace(150, 85, int(0.12 * SR))) * fall(0.12, 0.07), 0.7))
    page = lambda k: swept(noise(0.075, k), np.linspace(1800, 5200, int(0.075 * SR)), 1.5) * swell(0.075, 0.045, 0.025)
    pages = [(page(342 + k), 0.55, 0.13 + 0.058 * k) for k in range(8)]
    notes = [(box(f, 1.2), 0.24, 0.56 + 0.10 * k) for k, f in enumerate((587.3, 698.5, 880, 1174.7))]
    glow = sum(sine(f, 1.3) for f in (293.7, 349.2, 440)) * swell(1.3, 0.35, 0.8)
    return even(trim(cave(mix((cover, 0.9), *pages, *notes, (glow, 0.07, 0.6)), 0.35, 2.0, 6000)), -13.5)


# ---- Loops ---------------------------------------------------------------------------------------

def cave_loop():
    long, over = 26.0, 4.0
    whole = long + over
    t = t_(whole)
    wind = np.stack([swept(noise(whole, 100 + c), 260 + 170 * np.sin(2 * np.pi * t / 13 + c * 1.3) + 90 * np.sin(2 * np.pi * t / 6.5), 2.2) for c in (0, 1)], 1)
    fade = np.minimum(1, t / over) * np.minimum(1, (whole - t) / over)
    drone = sum(sine(f, whole) * a for f, a in ((36.92, 0.5), (55.0, 0.35), (55.23, 0.35), (73.54, 0.2))) * (0.75 + 0.25 * np.sin(2 * np.pi * t / 13))
    r = rng(17)
    drips = []
    for k in range(17):
        f = r.uniform(900, 2300)
        n = int(0.07 * SR)
        drop = sine(np.geomspace(f, f * 1.5, n)) * fall(0.07, 0.03)
        drips.append((pan(drop, r.uniform(-0.9, 0.9)), r.uniform(0.05, 0.22), r.uniform(0, long)))
    stones = [(pan(scatter(pebble, 0.6, 7, 200 + k), r.uniform(-0.8, 0.8)), 0.06, r.uniform(0, long)) for k in range(4)]
    x = mix((wind * fade[:, None], 0.8), (drone * fade, 0.16))
    y = cave(mix(*drips, *stones), 1.0, 3.2, 4000)
    return level(loop(mix(x, y), long), 0.55)


def fire_loop():
    long, over = 9.0, 1.0
    whole = long + over
    t = t_(whole)
    fade = np.minimum(1, t / over) * np.minimum(1, (whole - t) / over)
    bed = low(noise(whole, 300), 420) * (0.8 + 0.2 * np.sin(2 * np.pi * t / 1.5)) * fade
    snap = scatter(lambda s: band(noise(0.02, s), 900, 7000) * fall(0.02, rng(s).uniform(0.002, 0.012)) * rng(s).uniform(0.1, 1) ** 2, long, 170, 301, 1.0, 0.0)
    return level(loop(mix((bed, 0.7), (snap, 1.1)), long), 0.5)


def burning_loop():
    """You, on fire: closer and angrier than the camp fire, with a flutter to it."""
    long, over = 4.0, 0.6
    whole = long + over
    t = t_(whole)
    fade = np.minimum(1, t / over) * np.minimum(1, (whole - t) / over)
    flutter = 0.65 + 0.2 * np.sin(2 * np.pi * 6.5 * t + 1.5 * np.sin(2 * np.pi * 1.25 * t)) + 0.15 * np.sin(2 * np.pi * 11 * t)
    roar = band(noise(whole, 320), 180, 1100) * flutter * fade
    hiss = high(noise(whole, 321), 3200) * (0.6 + 0.4 * flutter) * fade
    snap = scatter(lambda s: band(noise(0.02, s), 1200, 8000) * fall(0.02, rng(s).uniform(0.002, 0.01)) * rng(s).uniform(0.2, 1) ** 2, long, 150, 322, 1.0, 0.0)
    return level(loop(mix((roar, 1.0), (hiss, 0.12), (snap, 0.8)), long), 0.55)


def sizzle():
    """A foot going into lava."""
    long = 1.3
    n = int(long * SR)
    steam = swept(noise(long, 330), np.geomspace(9000, 2200, n), 0.8) * fall(long, 0.45, 0.01)
    whoomp = swept(noise(long, 331), np.interp(np.arange(n), [0, n * 0.08, n], [200, 1800, 200]), 0.9, "low") * fall(long, 0.3, 0.02)
    return level(trim(cave(mix((steam, 0.8), (whoomp, 1.1), (sine(np.geomspace(170, 55, n)) * fall(long, 0.18, 0.01), 0.7), (scatter(grit, 0.9, 40, 332), 0.4)), 0.2, 1.4)), 0.85, 1.5)


def snarl(seed):
    """Something small and wet with far too many teeth, breathing in."""
    r = rng(seed)
    long = 0.62
    n = int(long * SR)
    t = t_(long)
    throat = saw(r.uniform(70, 85), long)
    gargle = 0.55 + 0.45 * np.sign(np.sin(2 * np.pi * r.uniform(27, 33) * t))
    growl = (band(throat, 260, 900) + 0.5 * band(noise(long, seed + 1), 500, 1900)) * gargle * swell(long, 0.3, 0.08)
    clicks = scatter(lambda s: band(noise(0.012, s), 1800, 6500) * fall(0.012, 0.003), 0.5, 11, seed + 2, 0.6)
    return even(trim(cave(mix((growl, 1.1), (clicks, 0.7)), 0.18, 1.2)), -16)


def spit_roast_loop():
    """Two long arms of fire going round: a slow whoosh over a deep roar."""
    long, over = 5.0, 0.8
    whole = long + over
    t = t_(whole)
    fade = np.minimum(1, t / over) * np.minimum(1, (whole - t) / over)
    sweep = 0.5 + 0.5 * np.sin(2 * np.pi * t * 0.8) ** 2
    roar = band(noise(whole, 350), 70, 520) * (0.75 + 0.25 * np.sin(2 * np.pi * 7 * t)) * fade
    whoosh = band(noise(whole, 351), 500, 2600) * sweep * fade
    return level(loop(mix((roar, 1.1), (whoosh, 0.5)), long), 0.55)


def hatch():
    """A wet crack, and something small that is pleased to be out."""
    squeak = np.sin(2 * np.pi * np.cumsum(np.interp(np.arange(int(0.22 * SR)), [0, 0.1 * SR, 0.22 * SR], [900, 1700, 1150])) / SR) * swell(0.22, 0.05, 0.08)
    wet = swept(noise(0.3, 360), np.geomspace(2600, 420, int(0.3 * SR)), 1.6) * fall(0.3, 0.09)
    return level(trim(cave(mix((scatter(grit, 0.12, 16, 361, 1.8), 0.9), (wet, 0.9), (squeak, 0.35, 0.16)), 0.2, 1.2)), 0.75)


def mirror_break():
    """One good pane of glass, and the bits of it."""
    return level(trim(cave(mix((scatter(shard, 0.45, 46, 370, 2.6), 0.8), (high(noise(0.12, 371), 3500) * fall(0.12, 0.03), 0.8), (bell(1760, 0.5), 0.16)), 0.25, 1.4, 9000)), 0.75)


def robbed():
    """A purse being lifted, and a snigger."""
    coins = scatter(lambda s: bell(rng(s).choice([2349.0, 2794.0, 3520.0]), 0.18) * rng(s).uniform(0.4, 1), 0.35, 9, 380, 1.4)
    laugh = []
    for k in range(4):
        d = 0.085
        v = saw(150 + 14 * (k % 2) - 9 * k, d) * swell(d, 0.01, 0.05)
        laugh.append((band(v, 500, 1100) + 0.5 * band(noise(d, 381 + k), 900, 2600) * swell(d, 0.01, 0.05), 0.9 - 0.12 * k, 0.38 + 0.13 * k))
    return level(trim(cave(mix((coins, 0.6), *laugh), 0.3, 1.8)), 0.8)


def wet_slap(seed):
    slap = high(noise(0.09, seed), 700) * fall(0.09, 0.018)
    water = swept(noise(0.22, seed + 1), np.geomspace(3200, 600, int(0.22 * SR)), 1.2) * fall(0.22, 0.06)
    return even(trim(cave(mix((slap, 1.0), (water, 0.7, 0.012), (sine(np.geomspace(190, 80, int(0.1 * SR))) * fall(0.1, 0.04), 0.7)), 0.15, 1.0)), -18)


def paper_slap(seed):
    return even(trim(cave(mix((band(noise(0.06, seed), 1100, 7000) * fall(0.06, 0.012), 1.0), (scatter(grit, 0.08, 6, seed + 1, 2.0), 0.35), (sine(np.geomspace(240, 130, int(0.06 * SR))) * fall(0.06, 0.02), 0.5)), 0.12, 0.9)), -18)


def clonk(seed):
    f = rng(seed).uniform(400, 470)
    return even(trim(cave(mix((ringing([(f, 1, 0.12), (f * 2.4, 0.5, 0.06), (f * 4.1, 0.25, 0.03)], 0.3), 0.9), (sine(np.geomspace(150, 70, int(0.09 * SR))) * fall(0.09, 0.04), 0.8)), 0.2, 1.2)), -18)


def racket(seed):
    f = rng(seed).uniform(520, 590)
    return even(trim(cave(mix((ringing([(f, 1, 0.05), (f * 1.98, 0.6, 0.04), (f * 3.1, 0.3, 0.03)], 0.2), 0.9), (band(noise(0.03, seed), 900, 4000) * fall(0.03, 0.008), 0.6)), 0.18, 1.1)), -18)


def plunge(seed):
    r = rng(seed)
    n = int(0.2 * SR)
    suck = np.sin(2 * np.pi * np.cumsum(np.interp(np.arange(n), [0, n * 0.5, n], [170, r.uniform(330, 400), 620])) / SR) * swell(0.2, 0.05, 0.03)
    pop = sine(np.geomspace(900, 180, int(0.06 * SR))) * fall(0.06, 0.02)
    return even(trim(cave(mix((suck, 0.6), (pop, 1.0, 0.19), (band(noise(0.18, seed), 300, 1500) * swell(0.18, 0.05, 0.05), 0.4)), 0.2, 1.2)), -17)


def squirt(seed):
    return even(trim(cave(mix((swept(noise(0.16, seed), np.geomspace(5200, 1900, int(0.16 * SR)), 1.4) * fall(0.16, 0.07, 0.01), 1.0), (band(noise(0.02, seed + 1), 1500, 4000) * fall(0.02, 0.005), 0.6)), 0.12, 0.9)), -20)


def bubble_pop(seed):
    f = rng(seed).uniform(700, 950)
    return even(trim(cave(mix((sine(np.geomspace(f, f * 1.9, int(0.05 * SR))) * fall(0.05, 0.018), 1.0), (high(noise(0.012, seed), 3000) * fall(0.012, 0.003), 0.35)), 0.15, 1.0)), -20)


def telly_loop():
    """A programme you cannot quite make out, and an audience that thinks it is very funny."""
    long, over = 12.0, 1.0
    whole = long + over
    r = rng(401)
    out = [(high(noise(whole, 400), 3000) * 0.02, 1.0, 0.0)]
    at = 0.2
    while at < 11.4:
        words = int(r.integers(4, 9))
        man = r.uniform(105, 125) if r.random() < 0.5 else r.uniform(185, 215)
        for _ in range(words):
            d = r.uniform(0.09, 0.2)
            v = saw(man * r.uniform(0.9, 1.15), d) * swell(d, 0.02, 0.04)
            a, b = r.uniform(300, 750), r.uniform(900, 2100)
            out.append((band(v, a, a * 1.35) + 0.6 * band(v, b, b * 1.2), 0.9, at))
            at += d + r.uniform(0, 0.05)
        if r.random() < 0.55:
            crowd = band(noise(1.3, int(r.integers(9999))), 500, 1900) * swell(1.3, 0.25, 0.8) * (0.7 + 0.3 * sine(6.2, 1.3))
            out.append((crowd, 0.5, at))
            at += 1.1
        at += r.uniform(0.15, 0.5)
    x = band(mix(*out), 320, 3100)
    return level(loop(x[:int(whole * SR)], long), 0.45)


def rumble_loop():
    long, over = 6.0, 1.0
    whole = long + over
    t = t_(whole)
    fade = np.minimum(1, t / over) * np.minimum(1, (whole - t) / over)
    bed = low(noise(whole, 500), 130, 3) * (0.7 + 0.3 * np.sin(2 * np.pi * t / 1.5)) * fade
    return level(loop(mix((bed, 3.0), (scatter(pebble, long, 70, 501, 1.0, 0.0), 0.15), (sine(33, whole) * fade, 0.25)), long), 0.7, 1.4)


# ---- Rooms ---------------------------------------------------------------------------------------
# Three kinds of wall: brick, brick with runes in it, and stone bound in iron with a padlocked door.

def brick(seed):
    """One old brick knocking on another: a clack, with nothing hollow behind it."""
    r = rng(seed)
    f = r.uniform(760, 1250)
    return ringing([(f, 1, 0.035), (f * 1.83, 0.8, 0.026), (f * 3.1, 0.4, 0.014)], 0.08, seed) + 0.8 * band(noise(0.08, seed), 900, 4200) * fall(0.08, 0.014)


def mortar(long, count, seed, early=1.4):
    """What is between the bricks, trickling out."""
    return scatter(lambda k: band(noise(0.012, k), 2600, 8500) * fall(0.012, rng(k).uniform(0.003, 0.008)), long, count, seed, early, 0.8)


def brick_hit(seed):
    r = rng(seed)
    chip = band(noise(0.05, seed + 1), 1500, 6000) * fall(0.05, 0.012)
    thock = ringing([(r.uniform(330, 390), 1, 0.05), (r.uniform(640, 720), 0.7, 0.035)], 0.1, seed)
    return even(trim(cave(mix((brick(seed), 1.0), (thock, 0.8), (chip, 0.7), (brick(seed + 5), 0.3, 0.05), (mortar(0.32, 45, seed + 2), 0.35, 0.03)), 0.05, 0.5)), -17)


def brick_break(seed):
    """The bricks come out one at a time, then all together, and land on each other."""
    r = rng(seed)
    fallen = [(brick(seed + 10 + k), r.uniform(0.5, 1), 0.72 * (k / 20) ** 1.25 + r.uniform(0, 0.02)) for k in range(21)]
    give = mix((low(noise(0.3, seed), 700) * fall(0.3, 0.12), 1.3), (sine(np.geomspace(150, 70, int(0.2 * SR))) * fall(0.2, 0.09), 0.8))
    dust = band(noise(0.9, seed + 1), 1800, 6500) * swell(0.9, 0.12, 0.75)
    return even(trim(cave(mix((give, 1.0), *fallen, (mortar(0.9, 130, seed + 2, 1.1), 0.4, 0.05), (dust, 0.10, 0.05)), 0.08, 0.7)), -13)


def rune_hum(long, bend=None, waver=5.5):
    """D and A, held by something that would rather not be touched."""
    t = t_(long)
    bend = np.ones(len(t)) if bend is None else bend
    return sum(sine(f * bend * (1 + d)) * a for f, d, a in ((293.7, 0, 0.6), (293.7, 0.006, 0.5), (440, 0, 0.4), (440, -0.005, 0.35), (880, 0.002, 0.16))) * (0.75 + 0.25 * np.sin(2 * np.pi * waver * t))


def rune_hit(seed, note):
    long = 0.75
    struck = glass(note, long, seed, 1.6) * np.minimum(1, t_(long) / 0.004)
    spit = scatter(lambda k: sine(np.geomspace(rng(k).uniform(2500, 5000), 1400, 882)) * fall(0.02, 0.008), 0.22, 9, seed, 1.3)
    return even(trim(cave(mix((struck, 0.35), (rune_hum(long) * fall(long, 0.55, 0.012), 0.5), (blow(seed, 0.07, 260), 0.45), (spit, 0.12, 0.02)), 0.2, 1.3, 7000)), -15)


def rune_break():
    """It is held too hard, and then it isn't."""
    long = 1.5
    t = t_(long)
    bend = np.interp(t, [0, 0.42, 0.5, long], [1, 1.03, 1, 0.25])
    held = np.interp(t, [0, 0.03, 0.42, 0.48, long], [0, 0.5, 1, 0.8, 0]) * np.where(t > 0.5, 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * (26 - 14 * t) * t)), 1)
    hum = rune_hum(long, bend, 11) * low(held, 200)
    crack = high(noise(0.06, 601), 2200) * fall(0.06, 0.015)
    chord = [(glass(f, 0.7, 602 + k, 1.3), 0.17, 0.46 + 0.05 * k) for k, f in enumerate((1174.7, 880, 698.5, 587.3))]
    return even(trim(cave(mix((hum, 0.6), (crack, 1.1, 0.45), *chord, (scatter(shard, 0.6, 20, 606, 1.6), 0.16, 0.46), (brick_break(610).mean(1), 1.0, 0.5)), 0.28, 1.7, 6500)), -13)


def scratch(long, seed):
    """A bent bit of wire feeling its way about in a lock."""
    rub = low(np.abs(noise(long, seed + 1)), 45)
    return band(noise(long, seed), 3000, 7500) * np.clip(rub / rub.max(), 0, 1) ** 2 * swell(long, long * 0.4, long * 0.3)


def pin(f, seed):
    return ringing([(f, 1, 0.022), (f * 1.62, 0.7, 0.018), (f * 2.7, 0.4, 0.012)], 0.07, seed) + 0.5 * high(noise(0.07, seed), 2500) * fall(0.07, 0.005)


def lock_pick(seed):
    r = rng(seed)
    a, b = r.uniform(0.09, 0.13), r.uniform(0.07, 0.11)
    click = a + b + r.uniform(0.03, 0.06)
    return even(trim(cave(mix((scratch(a, seed), 1.1), (pin(r.uniform(2900, 3500), seed + 2), 0.22, a * 0.7), (scratch(b, seed + 4), 1.0, a + 0.02),
                              (pin(r.uniform(1650, 2050), seed + 3), 0.8, click), (ringing([(440, 1, 0.03), (930, 0.6, 0.02)], 0.07, seed), 0.35, click)), 0.07, 0.6)), -20)


def door_open():
    """A front door: the latch, a long complaint from the hinge, and a bump against the wall."""
    n = int(0.7 * SR)
    t = t_(0.7)
    f = 330 * (1 + 0.55 * t / 0.7 + 0.05 * np.sin(2 * np.pi * 3.1 * t))
    stick = 0.35 + 0.65 * np.clip(low(np.sign(np.sin(2 * np.pi * np.cumsum(np.linspace(19, 46, n)) / SR)), 300), 0, 1)
    groan = sum(np.sin(2 * np.pi * np.cumsum(f * k) / SR + k) / k for k in range(1, 7)) * stick * swell(0.7, 0.12, 0.25)
    return even(trim(cave(mix((ringing([(1250, 1, 0.03), (2600, 0.5, 0.02)], 0.08, 641), 0.45), (band(groan, 280, 3200), 0.35, 0.06), (blow(642, 0.12, 110), 0.9, 0.62)), 0.18, 1.4)), -15)


def lock_open():
    """The padlock gives. Then the bolt, which nobody has oiled."""
    n = int(0.55 * SR)
    t = t_(0.55)
    chatter = 0.55 + 0.45 * low(np.sign(np.sin(2 * np.pi * np.cumsum(np.linspace(34, 58, n)) / SR)), 400)
    slide = (band(noise(0.55, 621), 350, 1500) + 0.5 * band(noise(0.55, 622), 2200, 5200)) * chatter * swell(0.55, 0.1, 0.06)
    squeal = sine(1174.7 * (1 + 0.03 * np.sin(2 * np.pi * 7 * t) + 0.05 * t)) * swell(0.55, 0.3, 0.2)
    home = mix((ringing([(174.6, 1, 0.22), (415, 0.8, 0.17), (760, 0.5, 0.12), (1390, 0.35, 0.07)], 0.45, 623), 0.6), (blow(624, 0.12, 120), 1.1))
    return even(trim(cave(mix((pin(1760, 625), 0.9), (pin(1320, 626), 0.8, 0.07), (ringing([(880, 1, 0.08), (2110, 0.6, 0.05)], 0.2, 627), 0.45, 0.075), (blow(628, 0.07, 240), 0.5, 0.075),
                              (slide, 1.0, 0.27), (squeal, 0.05, 0.27), (home, 1.0, 0.80)), 0.18, 1.3)), -14)


def iron_hit(seed):
    """Iron straps on a yard of stone. The stone swallows the ring."""
    f = 220 * rng(seed).uniform(0.985, 1.015)
    clang = ringing([(f, 1, 0.26), (f * 2.14, 1.0, 0.22), (f * 3.87, 0.7, 0.15), (f * 6.1, 0.4, 0.08)], 0.45, seed)
    stone = low(noise(0.1, seed), 800) * fall(0.1, 0.035)
    return even(trim(cave(mix((clang, 0.6), (stone, 1.2), (blow(seed, 0.1, 150), 0.9), (high(noise(0.012, seed), 2500) * fall(0.012, 0.004), 0.4)), 0.1, 0.9)), -14)


def room_intro():
    """Somebody on tiptoe, and then somebody who is not."""
    pizz = [(pluck(f, 0.3, 0.45, 0.985, 630 + k), a, at) for k, (f, a, at) in enumerate(((293.7, 0.55, 0), (349.2, 0.5, 0.11), (233.1, 0.55, 0.22), (277.2, 0.6, 0.33)))]
    wobble = t_(0.52)
    low_ones = [(horn(f, 0.5, 1300), a, 0.46) for f, a in ((73.4, 0.45), (146.8, 0.5), (174.6, 0.28))]
    grin = sine(587.3 * (1 + 0.012 * np.sin(2 * np.pi * 9 * wobble))) * fall(0.52, 0.4, 0.01)
    x = cave(mix(*pizz, (drum(631, 88, 0.45), 0.6, 0.46), *low_ones, (grin, 0.09, 0.46), (box(1174.7, 0.5), 0.12, 0.47)), 0.16, 0.8, 5000)[:int(1.18 * SR)]
    return even(trim(x * np.minimum(1, (1.18 - np.arange(len(x)) / SR) / 0.18)[:, None]), -16)


# ---- Who lives in them ---------------------------------------------------------------------------

def cords(f, breath=0.1, seed=0, rough=0.0):
    """What a throat makes before the mouth gets hold of it. f is the pitch for each sample; rough is how badly it holds it."""
    n = len(f)
    if rough:
        f = f * (1 + rough * np.clip(low(noise(n / SR + 0.01, seed + 7), 40)[:n] * 12, -1, 1))
    d = f / SR
    p = np.cumsum(d) % 1
    y = 1 - 2 * p
    a, b = p < d, p > 1 - d
    u, v = p[a] / d[a], (p[b] - 1) / d[b]
    y[a] += u + u - u * u - 1
    y[b] += v * v + v + v + 1
    return y + breath * noise(n / SR + 0.01, seed)[:n]


def mouth(x, shapes, q=6.0, bright=1.0):
    """Vowels. Each shape is (when, first, second, third) with the times from 0 to 1, and it moves from one to the next."""
    at = np.linspace(0, 1, len(x))
    out = 0.12 * low(x, 500)
    for k, loud in ((1, 1.0), (2, 0.7 * bright), (3, 0.35 * bright)):
        out = out + loud * swept(x, np.interp(at, [s[0] for s in shapes], [s[k] for s in shapes]), q, "band", 64)
    return out


def curve(long, *points):
    """points are (when from 0 to 1, how much)."""
    return np.interp(np.linspace(0, 1, int(long * SR)), [p[0] for p in points], [p[1] for p in points])


def bleat(seed, note, long):
    """Meh."""
    r = rng(seed)
    t = t_(long)
    shake = np.sin(2 * np.pi * np.cumsum(np.full(len(t), r.uniform(8.5, 10.5)) * curve(long, (0, 1.15), (1, 0.85))) / SR) * curve(long, (0, 0), (0.18, 1), (1, 1))
    f = note * curve(long, (0, 0.86), (0.14, 1.05), (0.7, 1), (1, 0.84)) * (1 + 0.035 * shake)
    x = mouth(cords(f, 0.12, seed, 0.02), ((0, 280, 1000, 2300), (0.10, 300, 1200, 2400), (0.2, 720, 1750, 2700), (0.8, 640, 1800, 2700), (1, 480, 1600, 2500)))
    return even(trim(cave(x * (0.62 + 0.38 * shake) * curve(long, (0, 0), (0.06, 0.45), (0.2, 1), (0.75, 0.8), (1, 0)), 0.16, 1.2)), -16)


def ram_roar(seed):
    """The same thing, from somebody with horns."""
    r = rng(seed)
    long = r.uniform(1.0, 1.15)
    t = t_(long)
    shake = np.sin(2 * np.pi * r.uniform(12, 14) * t)
    f = 110 * curve(long, (0, 0.7), (0.2, 1.12), (0.65, 1), (1, 0.6)) * (1 + 0.03 * shake)
    x = cords(f, 0.35, seed, 0.09) + 0.6 * cords(f / 2, 0, seed + 1, 0.05)
    x = mouth(x, ((0, 260, 800, 2000), (0.15, 520, 1250, 2300), (0.4, 680, 1500, 2500), (1, 380, 1000, 2100)), 4, 1.6)
    x = x * (0.7 + 0.3 * shake) * curve(long, (0, 0), (0.08, 0.6), (0.22, 1), (0.7, 0.85), (1, 0))
    return even(level(trim(cave(x, 0.25, 1.6)), 0.9, 2.0), -13)


def yap(seed, count):
    r = rng(seed)
    out, at = [], 0.0
    for k in range(count):
        long = r.uniform(0.095, 0.125)
        top = r.uniform(780, 930) * (1.12 if k == count - 1 and count > 1 else 1)
        f = top * curve(long, (0, 0.6), (0.3, 1), (0.6, 0.92), (1, 0.55))
        x = mouth(cords(f, 0.22, seed + k, 0.03), ((0, 600, 1500, 3200), (0.35, 1150, 2200, 3900), (1, 700, 1500, 3300)), 3, 1.8)
        out.append((x * curve(long, (0, 0), (0.08, 1), (0.5, 0.8), (1, 0)), r.uniform(0.8, 1), at))
        at += long + r.uniform(0.05, 0.09)
    return even(trim(cave(mix(*out), 0.14, 1.0, 6000)), -16.5)


def whimper(seed):
    """Two of them, the second one smaller."""
    r = rng(seed)
    out, at = [], 0.0
    for k, long in enumerate((r.uniform(0.42, 0.5), r.uniform(0.3, 0.36))):
        top = (880, 698.5)[k] * r.uniform(0.98, 1.02)
        f = top * curve(long, (0, 0.8), (0.25, 1.06), (0.5, 1), (1, 0.66)) * (1 + 0.018 * np.sin(2 * np.pi * 11 * t_(long)))
        x = sine(f) + 0.35 * sine(2 * f) + 0.16 * sine(3 * f) + 0.07 * sine(4 * f) + 0.12 * band(noise(long, seed + k), 1500, 5000)
        out.append((x * curve(long, (0, 0), (0.2, 1), (0.55, 0.7), (1, 0)), (1.0, 0.6)[k], at))
        at += long + 0.09
    return even(trim(cave(mix(*out), 0.25, 1.5, 5000)), -18.5)


def mother_growl(seed):
    """Quiet, to begin with. Those are hers."""
    r = rng(seed)
    long = 1.25
    t = t_(long)
    f = r.uniform(82, 92) * curve(long, (0, 0.85), (0.6, 1), (0.8, 1.35), (1, 0.9))
    x = cords(f, 0.5, seed, 0.06)
    flutter = 0.55 + 0.45 * np.sin(2 * np.pi * np.cumsum(curve(long, (0, 21), (0.7, 27), (1, 34))) / SR)
    x = mouth(x, ((0, 300, 900, 2300), (0.65, 360, 1050, 2500), (0.8, 620, 1500, 3000), (1, 420, 1200, 2600)), 3.5)
    teeth = band(noise(long, seed + 3), 2500, 6500) * curve(long, (0, 0), (0.6, 0.1), (0.8, 1), (1, 0))
    return even(level(trim(cave(mix((x * flutter * curve(long, (0, 0), (0.12, 0.4), (0.6, 0.6), (0.78, 1), (0.88, 0.8), (1, 0)), 1.0), (teeth * flutter, 0.12)), 0.2, 1.4)), 0.9, 1.6), -15)


def bear_roar(seed):
    r = rng(seed)
    long = r.uniform(1.5, 1.7)
    f = r.uniform(92, 102) * curve(long, (0, 0.65), (0.18, 1.15), (0.5, 1.05), (0.8, 0.85), (1, 0.55))
    x = cords(f, 0.6, seed, 0.12) + 0.8 * cords(f * 0.5, 0, seed + 1, 0.1) + 0.5 * cords(f * 1.47, 0, seed + 2, 0.12)
    x = mouth(x, ((0, 280, 700, 1900), (0.2, 640, 1150, 2400), (0.55, 700, 1200, 2500), (1, 330, 750, 2000)), 2.6, 1.5)
    rattle = 0.72 + 0.28 * np.sin(2 * np.pi * np.cumsum(curve(long, (0, 36), (0.4, 31), (1, 19))) / SR)
    chest = low(noise(long, seed + 4), 170, 3) * 2.2
    return even(level(trim(cave((x + chest) * rattle * curve(long, (0, 0), (0.08, 0.5), (0.2, 1), (0.6, 0.9), (1, 0)), 0.32, 2.2)), 0.95, 2.4), -11.5)


OO, AH, EE, ER, OH = (380, 900, 2700), (900, 1500, 3100), (430, 2600, 3500), (600, 1650, 2900), (580, 1050, 2900)


def goblin_shout(seed, said):
    """It means something to another goblin. said is (consonant, vowel, pitch, seconds) for each syllable."""
    out, at = [], 0.0
    for k, (start, vowel, pitch, long) in enumerate(said):
        if start in "ktg":
            a, b = {"k": (1500, 3200), "g": (1100, 2400), "t": (3000, 7000)}[start]
            out.append((band(noise(0.035, seed + k), a, b) * fall(0.035, 0.016), 1.1, at))
            at += 0.03
        elif start == "z":
            out.append((band(noise(0.08, seed + k), 3500, 8500) * swell(0.08, 0.03, 0.02), 0.55, at))
            at += 0.065
        shut = {"n": (300, 1500, 2700), "b": (250, 700, 2300)}.get(start, tuple(0.75 * v for v in vowel))
        last = k == len(said) - 1
        f = pitch * curve(long, (0, 0.92), (0.25, 1.06), (0.6, 1), (1, 0.72 if last else 0.9))
        x = mouth(cords(f, 0.25, seed + 20 + k, 0.05), ((0,) + shut, (0.22,) + vowel, (0.8,) + vowel, (1,) + tuple(0.85 * v for v in vowel)), 5, 1.7)
        out.append((x * (0.8 + 0.2 * np.sin(2 * np.pi * 47 * t_(long)))[:len(x)] * curve(long, (0, 0), (0.12, 1), (0.7, 0.85), (1, 0)), 1.0 if last else 0.8, at))
        at += long + 0.012
    return even(level(trim(cave(mix(*out), 0.18, 1.3)), 0.9, 1.5), -15)


def snore(seed):
    """In, with a lot of loose skin in the way, and then out."""
    r = rng(seed)
    inn, out_ = r.uniform(1.15, 1.35), r.uniform(1.0, 1.2)
    f = r.uniform(36, 41) * curve(inn, (0, 0.8), (0.6, 1.1), (1, 0.95))
    flap = np.clip(np.sin(2 * np.pi * np.cumsum(f) / SR + 0.8 * np.clip(low(noise(inn, seed + 2), 9) * 12, -1, 1)), 0, 1) ** 2
    x = (band(noise(inn, seed), 140, 650) * 1.6 + 0.5 * band(noise(inn, seed + 1), 900, 2400) + 0.5 * band(cords(f * 2, 0, seed, 0.1), 150, 700)) * flap
    x = x * curve(inn, (0, 0), (0.35, 0.6), (0.85, 1), (0.95, 0.7), (1, 0))
    air = swept(noise(out_, seed + 3), 380 * curve(out_, (0, 1.3), (1, 0.7)), 1.6) * swell(out_, 0.2, 0.8)
    whistle = sine(587.3 * curve(out_, (0, 0.97), (0.3, 1.02), (1, 0.93))) * swell(out_, 0.35, 0.6)
    return even(trim(cave(mix((x, 1.0), (air, 0.55, inn + 0.12), (whistle, 0.011, inn + 0.12)), 0.2, 1.5, 2600)), -20)


def shrug():
    """Tink. Nobody has been hurt."""
    n = int(0.22 * SR)
    tink = sine(1760 * (1 + 0.06 * np.exp(-t_(0.22) * 60))) * fall(0.22, 0.13, 0.002) + 0.35 * sine(np.full(n, 4720.0)) * fall(0.22, 0.05)
    return even(trim(cave(mix((tink, 0.6), (low(noise(0.06, 641), 600) * fall(0.06, 0.03, 0.004), 0.6), (sine(880, 0.09) * fall(0.09, 0.05), 0.18, 0.09)), 0.1, 0.8)), -21)


# ---- Sixteen more of them ------------------------------------------------------------------------

def finish(x, loud, wet=0.15, seconds=1.1, dark=3500, long=1.7, drive=1.0):
    """Puts it in the cave, and does not let the cave go on about it."""
    x = trim(cave(x, wet, seconds, dark) if wet else x)[:int(long * SR)]
    k = min(int(0.2 * SR), len(x) // 3)
    x[-k:] *= (np.linspace(1, 0, k) ** 1.5)[:, None] if x.ndim == 2 else np.linspace(1, 0, k) ** 1.5
    return even(trim(level(x, 0.95, drive), 0.003), loud)


def laugh(notes, shape, gap, long, seed, breath=0.4, bright=1.4, q=5):
    """Huh huh huh. notes are the pitches, shape the vowel, and the last one is let go of."""
    out = []
    for k, note in enumerate(notes):
        last = k == len(notes) - 1
        d = long * (1.5 if last else 1)
        f = note * curve(d, (0, 1.05), (0.3, 1.02), (1, 0.8 if last else 0.9))
        x = mouth(cords(f, breath, seed + k, 0.03), ((0,) + tuple(0.8 * v for v in shape), (0.3,) + shape, (1,) + tuple(0.85 * v for v in shape)), q, bright)
        puff = band(noise(0.05, seed + 40 + k), 700, 2600) * swell(0.05, 0.02, 0.025)
        out += [(puff, 0.25, gap * k), (x * curve(d, (0, 0), (0.15, 1), (0.5, 0.75), (1, 0)), (1 - 0.07 * k), gap * k + 0.025)]
    return mix(*out)


def lid(seed, long, f0, f1):
    """The hinge of a chest: it sticks and slips, and goes up as it opens. The one with teeth has the same hinge."""
    n = int(long * SR)
    f = np.geomspace(f0, f1, n) * (1 + 0.03 * np.sin(2 * np.pi * 4 * t_(long)))
    slip = 0.3 + 0.7 * np.clip(low(np.sign(np.sin(2 * np.pi * np.cumsum(np.linspace(24, 52, n)) / SR)), 260), 0, 1)
    groan = sum(np.sin(2 * np.pi * np.cumsum(f * k) / SR + k) / k for k in range(1, 7)) * slip * swell(long, long * 0.2, long * 0.3)
    return band(groan, 200, 2800) + 0.25 * band(noise(long, seed), 500, 2400) * slip * swell(long, long * 0.2, long * 0.3)


def teeth(seed, count=9):
    """A lot of them, meeting."""
    return scatter(lambda k: ringing([(rng(k).uniform(1100, 1900), 1, 0.02), (rng(k).uniform(2300, 3300), 0.5, 0.012)], 0.05, k), 0.022, count, seed, 1.5, 0.3)


def mole_cry(seed):
    r = rng(seed)
    clod = mix((sine(np.geomspace(r.uniform(130, 150), 48, int(0.2 * SR))) * fall(0.2, 0.11, 0.004), 1.0), (low(noise(0.3, seed), 700) * fall(0.3, 0.11), 1.5),
               (scatter(grit, 0.42, 60, seed + 1, 1.6), 0.6), (scatter(pebble, 0.4, 7, seed + 2, 1.4), 0.2, 0.04))
    wheeze = swept(noise(0.13, seed + 3), np.linspace(900, 1700, int(0.13 * SR)), 3) * swell(0.13, 0.08, 0.03)
    note = (349.2, 293.7)[seed % 2]
    hup = mouth(cords(note * curve(0.15, (0, 0.8), (0.5, 1.05), (1, 1.18)), 0.7, seed + 4, 0.04), ((0, 600, 1300, 2700), (1, 800, 1350, 2900)), 5, 1.4) * curve(0.15, (0, 0), (0.2, 1), (0.8, 0.9), (1, 0))
    lips = low(noise(0.03, seed + 5), 1100) * fall(0.03, 0.012)
    return finish(mix((clod, 1.0), (wheeze, 1.6, 0.27), (hup, 0.75, 0.38), (lips, 0.7, 0.545)), -15.5, 0.12, 1.0)


def bats_cry(seed):
    """Leather first, squeaks a good way behind it: there will be a lot of these."""
    r = rng(seed)
    out, at = [], 0.0
    for k in range(9):
        d = r.uniform(0.045, 0.065)
        flap = swept(noise(d, seed + k), np.geomspace(r.uniform(900, 1300), 330, int(d * SR)), 1.3) * swell(d, 0.012, 0.03)
        out += [(flap, r.uniform(0.6, 1) * (1 - 0.05 * k), at), (sine(np.geomspace(170, 95, int(0.04 * SR))) * fall(0.04, 0.02, 0.004), 0.35 * r.uniform(0.5, 1), at)]
        at += r.uniform(0.038, 0.062)
    for k in range(3):
        f = r.choice([1760.0, 2093.0, 2349.0]) * curve(0.05, (0, 0.85), (0.3, 1.05), (1, 0.8))
        out.append(((sine(f) + 0.2 * sine(2 * f)) * swell(0.05, 0.012, 0.03), 0.10, r.uniform(0.03, 0.42)))
    return finish(mix(*out), -19.5, 0.16, 1.0, 3000, 0.9)


def mimic_cry():
    open_ = lid(1101, 0.26, 293.7, 587.3)
    bang = mix((blow(1102, 0.12, 150), 1.0), (ringing([(330, 1, 0.05), (790, 0.5, 0.03)], 0.12, 1103), 0.5))
    n = int(0.17 * SR)
    drool = swept(noise(0.17, 1104), np.geomspace(500, 2100, n), 3.5) * swell(0.17, 0.1, 0.03)
    snap = mix((teeth(1105, 14), 1.0), (blow(1106, 0.1, 210), 0.9), (swept(noise(0.16, 1107), np.geomspace(1900, 300, int(0.16 * SR)), 3) * fall(0.16, 0.06, 0.004), 1.4, 0.008))
    lick = swept(noise(0.2, 1108), 700 + 700 * np.sin(np.pi * t_(0.2) / 0.2) ** 2, 4) * swell(0.2, 0.06, 0.1)
    return finish(mix((open_, 0.55), (bang, 0.8, 0.22), (drool, 1.2, 0.29), (snap, 1.5, 0.46), (lick, 0.8, 0.60)), -13.5, 0.15, 1.1)


def chest_open():
    latch = ringing([(1174.7, 1, 0.03), (2600, 0.5, 0.02)], 0.08, 1111)
    glint = [(box(f, 0.7), a, at) for f, a, at in ((1174.7, 0.16, 0.62), (1760, 0.13, 0.70), (2349, 0.07, 0.79))]
    return finish(mix((latch, 0.35), (lid(1112, 0.55, 220, 392), 0.42, 0.05), (blow(1113, 0.13, 120), 0.8, 0.57), (ringing([(262, 1, 0.06), (620, 0.4, 0.03)], 0.12, 1114), 0.4, 0.57),
                      (coins(1115, 6, 0.3), 0.13, 0.62), *glint), -16, 0.2, 1.4, 5000)


def snatcher_cry(seed):
    r = rng(seed)
    notes = ((440, 392, 440, 392, 349.2), (392, 440, 392, 349.2))[seed % 2]
    snigger = laugh(notes, (420, 2100, 3000), 0.085, 0.058, seed, 0.5, 1.5, 6)
    d = 0.32
    hump = np.sin(np.pi * t_(d) / d)
    sack = swept(noise(d, seed + 9), 350 + 1500 * hump * r.uniform(0.9, 1.1), 1.3) * hump ** 2
    at = 0.085 * len(notes) + 0.03
    return finish(mix((snigger, 1.0), (sack, 0.7, at), (cloth(seed + 10, 0.3, 300, 2200), 0.6, at + 0.05), (low(noise(0.12, seed + 11), 420) * fall(0.12, 0.06, 0.01), 1.0, at + 0.27)), -16, 0.16, 1.1)


def doorman_cry():
    """Winded, then a refusal, then the feet go wider apart."""
    a, b = 0.24, 0.42
    oof = mouth(cords(98 * curve(a, (0, 1.2), (0.3, 1.05), (1, 0.8)), 0.5, 1121, 0.05), ((0, 620, 950, 2300), (0.5, 420, 800, 2200), (1, 300, 700, 2100)), 3.5, 1.4) * curve(a, (0, 0), (0.08, 1), (0.5, 0.7), (1, 0))
    air = band(noise(0.12, 1122), 700, 3000) * swell(0.12, 0.03, 0.08)
    nuh = mouth(cords(87.3 * curve(b, (0, 0.95), (0.25, 1.12), (0.6, 1), (1, 0.8)), 0.25, 1123, 0.04), ((0, 260, 1000, 2100), (0.25, 280, 1000, 2100), (0.45, 540, 900, 2300), (1, 380, 760, 2200)), 3.5, 1.4) * curve(b, (0, 0), (0.12, 0.5), (0.4, 1), (0.7, 0.7), (1, 0))
    boot = lambda s: mix((sine(np.geomspace(92, 46, int(0.14 * SR))) * fall(0.14, 0.08, 0.004), 1.0), (low(noise(0.1, s), 900) * fall(0.1, 0.03), 1.1), (scatter(grit, 0.12, 9, s + 1, 1.4), 0.4, 0.015))
    leather = band(cords(np.linspace(150, 210, int(0.16 * SR)), 0.6, 1126, 0.3), 500, 2200) * swell(0.16, 0.05, 0.08)
    return finish(mix((oof, 1.0), (air, 0.35, 0.17), (nuh, 1.0, 0.34), (boot(1124), 0.95, 0.80), (leather, 0.25, 0.88), (boot(1130), 0.8, 1.02)), -14.5, 0.14, 1.1, 3000, 1.6, 1.4)


def shield_clang(seed):
    """Bonk. It flexes, it goes back to how it was, and that is all."""
    r = rng(seed)
    d = 0.4
    t = t_(d)
    f = 174.6 * r.uniform(0.985, 1.015)
    flex = 1 + 0.05 * np.exp(-t * 14) * np.cos(2 * np.pi * 17 * t)
    sheet = sum(sine(f * m * flex) * a * np.exp(-t * 4 / w) for m, a, w in ((1, 0.4, 0.13), (2.52, 1, 0.12), (4.04, 0.9, 0.08), (6.7, 0.45, 0.045))) * np.minimum(1, (d - t) / 0.02)
    clack = band(noise(0.03, seed), 900, 4500) * fall(0.03, 0.007)
    handle = ringing([(880, 1, 0.03), (1530, 0.5, 0.02)], 0.06, seed + 1)
    return finish(mix((sheet, 0.8), (clack, 0.8), (low(noise(0.08, seed + 2), 700) * fall(0.08, 0.03), 0.6), (handle, 0.22, r.uniform(0.07, 0.09)), (handle, 0.12, r.uniform(0.13, 0.15))), -14.5, 0.08, 0.7, 3000)


def snow_step(seed):
    """One foot, slowly. No cave round it, because it is not across the cave: it is just there."""
    r = rng(seed)
    d = r.uniform(0.40, 0.50)
    t = t_(d) / d
    press = np.interp(t, [0, 0.12, 0.6, 0.9, 1], [0, 0.5, 1, 0.55, 0])
    # Snow gives a grain at a time, and all the grains squeak at nearly the same pitch.
    def grain(k):
        z = rng(k)
        g = 293.7 * z.choice([1.0, 1.19, 1.5, 2.0]) * z.uniform(0.96, 1.04)
        return (sine(np.geomspace(g, g * 1.25, int(0.022 * SR))) + 0.7 * band(noise(0.022, k), 600, 2600)) * fall(0.022, 0.012, 0.002)
    out = np.zeros(int((d + 0.05) * SR))
    at = 0.0
    while at < d - 0.03:
        g = grain(int(r.integers(1 << 30)))
        i = int(at * SR)
        out[i:i + len(g)] += g * press[i] * r.uniform(0.35, 1)
        at += r.uniform(0.007, 0.019)
    pack_ = band(noise(d, seed + 1), 350, 1500) * press
    foot = low(noise(d, seed + 2), 170) * press * 2.5
    settle = scatter(lambda k: band(noise(0.01, k), 1500, 4500) * fall(0.01, 0.004), 0.16, 7, seed + 3, 1.2)
    return finish(mix((out, 1.0), (pack_, 0.45), (foot, 0.8), (settle, 0.2, d)), -23, 0)


def penguin_cry(seed):
    """It was here first."""
    r = rng(seed)
    d = (0.36, 0.28, 0.44)[seed % 3]
    top = (587.3, 698.5, 523.3)[seed % 3]
    rattle = 0.6 + 0.4 * np.sin(2 * np.pi * np.cumsum(curve(d, (0, 44), (1, 30))) / SR)
    f = top * curve(d, (0, 0.6), (0.22, 1.0), (0.4, 1.06), (0.75, 0.9), (1, 0.62))
    x = mouth(cords(f, 0.3, seed, 0.07), ((0, 450, 1000, 2200), (0.25, 950, 1700, 2900), (0.7, 850, 1500, 2800), (1, 500, 1000, 2300)), 4, 1.5) * rattle * curve(d, (0, 0), (0.12, 0.9), (0.4, 1), (0.8, 0.6), (1, 0))
    b = 0.10
    wa = mouth(cords(top * 0.62 * curve(b, (0, 0.9), (1, 1.1)), 0.3, seed + 1, 0.05), ((0, 350, 800, 2200), (1, 700, 1300, 2500)), 4, 1.3) * swell(b, 0.03, 0.03)
    return finish(mix((wa, 0.7), (x, 1.0, 0.09 + r.uniform(0, 0.03))), -16, 0.16, 1.1, 4000)


def penguin_slide():
    d = 1.0
    t = t_(d) / d
    going = np.interp(t, [0, 0.06, 0.5, 1], [0, 1, 0.75, 0])
    bumps = 0.75 + 0.25 * low(noise(d, 1141), 26) / 0.04
    ice = swept(noise(d, 1142), np.geomspace(3000, 900, int(d * SR)), 1.1) * going * np.clip(bumps, 0.3, 1.5)
    belly = band(noise(d, 1143), 110, 380) * going * 1.6
    squeak = sine(880 * curve(d, (0, 1.3), (1, 0.7)) * (1 + 0.04 * np.sin(2 * np.pi * 13 * t_(d)))) * going * np.clip(low(noise(d, 1144), 9) * 20, 0, 1)
    return finish(mix((blow(1145, 0.1, 150), 0.7), (ice, 1.0), (belly, 0.9), (squeak, 0.05)), -18, 0.14, 1.1, 4500, 1.25)


def yeti_cry(seed):
    """He is so pleased to see you. That is the trouble."""
    r = rng(seed)
    d = r.uniform(1.0, 1.1)
    f = r.uniform(108, 112) * curve(d, (0, 0.72), (0.18, 1.0), (0.45, 1.34), (0.62, 1.3), (1, 0.8)) * (1 + 0.012 * np.sin(2 * np.pi * 5.5 * t_(d)))
    x = cords(f, 0.35, seed, 0.05) + 0.6 * cords(f * 0.5, 0, seed + 1, 0.06)
    x = mouth(x, ((0, 300, 700, 2100), (0.2, 400, 800, 2200), (0.45, 760, 1200, 2500), (0.7, 700, 1150, 2500), (1, 340, 720, 2100)), 3, 1.5) * curve(d, (0, 0), (0.1, 0.5), (0.35, 1), (0.7, 0.9), (1, 0))
    x = x + low(noise(d, seed + 2), 180, 3) * 1.4 * curve(d, (0, 0), (0.35, 1), (1, 0))
    huh = laugh((146.8, 130.8) if seed % 2 else (130.8, 146.8, 110), (600, 1000, 2400), 0.17, 0.10, seed + 5, 0.4, 1.3, 3)
    return finish(mix((x, 1.0), (huh, 0.9, d - 0.02)), -12.5, 0.24, 1.6, 3000, 1.78, 1.8)


def ice_crack(seed, big=1.0):
    """Ice carries the high part of a crack ahead of the low part, so it goes pyew."""
    r = rng(seed)
    d = 0.09 * big
    chirp = sine(np.geomspace(r.uniform(2300, 3000), r.uniform(420, 620), int(d * SR))) * fall(d, d * 0.6)
    return mix((chirp, 0.45), (band(noise(0.02, seed), 1200, 5500) * fall(0.02, 0.006), 1.0), (band(noise(0.05, seed + 1), 350, 1500) * fall(0.05, 0.02), 2.2))


def icicle_cry():
    """Each crack comes sooner after the last, and the last is the one to move for."""
    out = []
    for k, at in enumerate((0.0, 0.19, 0.33, 0.43, 0.50, 0.55, 0.59)):
        out.append((ice_crack(1160 + 2 * k, 0.8 + 0.08 * k), 0.55 + 0.45 * (k / 6) ** 1.3, at))
    d = 0.6
    strain = swept(noise(d, 1180), np.geomspace(500, 1500, int(d * SR)), 7) * np.linspace(0, 1, int(d * SR)) ** 1.5 * np.minimum(1, (d - t_(d)) / 0.02)
    return finish(mix(*out, (strain, 1.2), (scatter(shard, 0.6, 12, 1181, 0.6), 0.04)), -15.5, 0.14, 0.7, 6000, 0.85)


def icicle_land():
    thud = sine(np.geomspace(190, 58, int(0.2 * SR))) * fall(0.2, 0.1)
    rings = [(glass(f, 1.2, 1190 + k, 2.6), a, 0.004 * k) for k, (f, a) in enumerate(((1174.7, 0.30), (1760, 0.16), (587.3, 0.20)))]
    return finish(mix((thud, 0.9), (ice_crack(1193, 1.2), 0.9), (scatter(shard, 0.5, 26, 1194, 2.2), 0.24), *rings), -13.5, 0.22, 1.4, 7000, 1.5)


def blop(seed, f0, f1, d):
    """A bubble with something in it."""
    n = int(d * SR)
    f = np.interp(np.arange(n), [0, n * 0.35, n], [f0 * 1.25, f0, f1])
    body = (sine(f) + 0.35 * sine(2 * f)) * curve(d, (0, 0), (0.08, 0.9), (0.6, 1), (0.92, 0.5), (1, 0))
    wet = swept(noise(d, seed), np.clip(f * 4.2, 300, 2400), 5) * curve(d, (0, 1), (0.5, 0.5), (1, 0))
    return mix((body, 1.0), (wet, 0.9), (low(noise(0.05, seed + 1), 900) * fall(0.05, 0.02), 0.7))


def slime_cry(seed):
    r = rng(seed)
    after = blop(seed + 5, r.uniform(190, 230), r.uniform(480, 560), 0.09)
    return finish(mix((blop(seed, r.uniform(125, 140), r.uniform(370, 420), r.uniform(0.24, 0.28)), 1.0), (after, 0.4, 0.33)), -15.5, 0.12, 0.9, 3000)


def slime_split():
    d = 0.42
    n = int(d * SR)
    pull = np.linspace(0, 1, n)
    sticky = 0.3 + 0.7 * np.clip(low(np.sign(np.sin(2 * np.pi * np.cumsum(np.geomspace(70, 22, n)) / SR)), 350), 0, 1)
    tear = swept(noise(d, 1201), np.geomspace(380, 1900, n), 2.5) * sticky * pull ** 0.7 * np.minimum(1, (d - t_(d)) / 0.015)
    moan = sine(np.geomspace(98, 220, n)) * sticky * swell(d, 0.2, 0.03)
    drops = scatter(lambda k: sine(np.geomspace(rng(k).uniform(350, 700), rng(k).uniform(900, 1500), 882)) * swell(0.02, 0.004, 0.012), 0.4, 7, 1202, 1.0)
    return finish(mix((tear, 4.0), (moan, 0.5), (squelch(1203).mean(1), 0.35, d - 0.02), (blop(1204, 130.8, 392, 0.24), 0.9, d), (blop(1206, 174.6, 523.3, 0.2), 0.8, d + 0.21), (drops, 0.12, d + 0.1)), -13.5, 0.14, 1.0, 3500, 1.5, 1.3)


def moneyburner_cry():
    d = 0.2
    strike = band(noise(d, 1211), 1800, 6500) * (0.4 + 0.6 * np.clip(low(noise(d, 1212), 90) * 8, 0, 1)) * swell(d, 0.09, 0.03)
    flame = 0.42
    catch = swept(noise(flame, 1213), np.interp(t_(flame) / flame, [0, 0.12, 1], [900, 3000, 500]), 0.9, "low") * fall(flame, 0.26, 0.025)
    heh = laugh((220, 261.6, 233.1, 220, 174.6), (640, 1450, 2600), 0.13, 0.085, 1214, 0.35, 1.5, 5)
    return finish(mix((strike, 0.9), (catch, 1.0, 0.18), (scatter(grit, 0.3, 9, 1220), 0.25, 0.22), (heh, 0.9, 0.56)), -16, 0.15, 1.1)


def gold_burn():
    """It will be heard over and over, so it comes in and goes out gently and there is no one crack to recognise."""
    d = 0.8
    lick = band(noise(d, 1231), 180, 900) * (0.7 + 0.3 * np.clip(low(noise(d, 1232), 12) * 20, -1, 1))
    curl = band(noise(d, 1233), 1500, 5000) * np.clip(low(np.abs(noise(d, 1234)), 30) * 2 - 0.6, 0, 1)
    pops = scatter(lambda k: band(noise(0.014, k), 1200, 6000) * fall(0.014, rng(k).uniform(0.003, 0.007)), d - 0.05, 48, 1235, 1.0, 0.0)[:int(d * SR)]
    return finish(mix((lick, 1.0), (curl, 0.35), (pops, 0.55)) * swell(d, 0.10, 0.22), -20, 0.06, 0.5, 5000, 0.9)


KETTLE = 1.5


def kettle_cry():
    """Louder and higher all the way, and it stops on the very moment."""
    n = int(KETTLE * SR)
    t = t_(KETTLE) / KETTLE
    rumble = band(noise(KETTLE, 1241), 120, 650) * np.interp(t, [0, 0.05, 0.6, 1], [0, 0.42, 0.8, 0.9])
    r = rng(1242)
    bubbles = np.zeros(n + SR)
    at = 0.03
    while at < KETTLE - 0.06:
        f = r.uniform(240, 420) * (1 + 0.8 * at / KETTLE)
        d = r.uniform(0.02, 0.035)
        z = sine(np.geomspace(f, f * 1.7, int(d * SR))) * swell(d, 0.005, 0.012)
        i = int(at * SR)
        bubbles[i:i + len(z)] += z * (0.35 + 0.65 * at / KETTLE)
        at += r.uniform(0.6, 1.4) * np.interp(at, [0, KETTLE], [0.09, 0.02])
    f = np.interp(t, [0, 0.25, 0.6, 1], [440, 587.3, 1174.7, 2349.3])
    thin = sine(f * (1 + 0.006 * np.sin(2 * np.pi * 6 * t_(KETTLE)))) + 0.18 * sine(2 * f)
    steam = swept(noise(KETTLE, 1243), f * 1.02, 9) * 1.3
    whistle = (thin * 0.6 + steam) * np.interp(t, [0, 0.2, 0.42, 1], [0, 0.08, 0.38, 1.1])
    rattle = scatter(lambda k: ringing([(1180, 1, 0.02), (2210, 0.5, 0.015)], 0.04, k), KETTLE - 0.06, 34, 1244, 0.45, 0.0)[:n]
    x = mix((rumble, 0.75), (bubbles[:n], 0.3), (whistle, 0.55), (rattle * t, 0.10)) * np.minimum(1, (KETTLE - t_(KETTLE)) / 0.012)
    return even(cave(x, 0.08, 0.5, 5000)[:n] * np.minimum(1, (KETTLE - t_(KETTLE)) / 0.012)[:, None], -14.5)


def kettle_bang():
    """The kettle, then a wait, then the lid. It goes round and round for a bit."""
    d = 0.8
    n = int(d * SR)
    body = swept(noise(d, 1251), np.geomspace(4200, 140, n), 0.8, "low") * fall(d, 0.4)
    boom = sine(np.geomspace(125, 34, n)) * fall(d, 0.42)
    tin = ringing([(293.7, 1, 0.22), (698.5, 0.8, 0.18), (1330, 0.6, 0.12), (2170, 0.4, 0.07)], 0.4, 1252)
    tap = lambda s: ringing([(880, 1, 0.13), (1397, 0.8, 0.11), (2460, 0.5, 0.07), (3710, 0.25, 0.04)], 0.22, s, 0.01)
    lid_, at, gap = [(tap(1253), 0.55, 0.72)], 0.90, 0.13
    for k in range(9):
        lid_.append((tap(1254 + k), 0.36 * 0.86 ** k, at))
        at += gap
        gap *= 0.76
    return finish(mix((body, 1.5), (boom, 1.2), (tin, 0.35, 0.01), (steam_out(), 0.35, 0.05), *lid_), -11.5, 0.18, 1.3, 4500, 1.75, 1.8)


def steam_out():
    return high(noise(0.7, 1270), 1800) * fall(0.7, 0.4, 0.03)


def priest_cry():
    """All on one note, as fast as he can decently go, with his chin on his chest. Then it works, which surprises him."""
    said = (((400, 850), 146.8, 0.13), ((520, 1500), 146.8, 0.09), ((350, 1900), 146.8, 0.09), ((560, 950), 146.8, 0.12), ((420, 1300), 146.8, 0.09), ((330, 800), 130.8, 0.10), ((480, 900), 146.8, 0.26))
    out, at = [], 0.0
    for k, ((a, b), note, d) in enumerate(said):
        f = note * curve(d, (0, 0.98), (0.4, 1.0), (1, 0.97))
        for who, apart in enumerate((1.0, 0.994)):
            x = mouth(cords(f * apart, 0.2, 1281 + 2 * k + who, 0.02), ((0, 260, 1000, 2200), (0.35, a, b, 2400), (0.75, a, b, 2400), (1, 280, 1000, 2200)), 4.5, 0.9)
            out.append((x * curve(d, (0, 0.25), (0.3, 1), (0.75, 0.8), (1, 0.0 if k == 6 else 0.25)), 0.5, at))
        at += d
    warm = [(bell(f, 0.95, 0.012), a, at - 0.10 + 0.05 * k) for k, (f, a) in enumerate(((293.7, 0.22), (440, 0.18), (587.3, 0.20), (698.5, 0.13)))]
    return finish(mix(*out, *warm), -16, 0.26, 1.5, 3000, 1.78)


def meter_cry():
    """Peep, and then PEEP."""
    def peep(d, seed):
        t = t_(d)
        pea = np.cumsum(29 + 5 * np.clip(low(noise(d, seed), 12) * 20, -1, 1)) / SR
        wob = np.sin(2 * np.pi * pea)
        f = 2067 * curve(d, (0, 0.92), (0.08, 1), (0.9, 1), (1, 0.93)) * (1 + 0.022 * wob)
        x = (sine(f) + 0.6 * sine(f * 1.122) + 0.12 * sine(2 * f)) * (0.62 + 0.38 * wob)
        return (x + 0.5 * swept(noise(d, seed + 1), f, 3)) * swell(d, 0.018, 0.04)
    return finish(mix((peep(0.13, 1301), 0.8), (peep(0.42, 1303), 1.0, 0.20)), -17.5, 0.2, 1.3, 3000, 1.2)


def ticket_slap(seed):
    """Paper, on glass, with a rubber blade let go on top of it."""
    r = rng(seed)
    flutter = scatter(lambda k: band(noise(0.018, k), 1500, 5500) * swell(0.018, 0.004, 0.01), 0.07, 6, seed, 1.0, 0.1)
    slap = mix((band(noise(0.06, seed + 1), 900, 5500) * fall(0.06, 0.013), 1.2), (sine(np.geomspace(230, 120, int(0.08 * SR))) * fall(0.08, 0.035), 0.8))
    pane = ringing([(349.2 * r.uniform(0.98, 1.02), 1, 0.09), (930, 0.5, 0.05), (1720, 0.25, 0.03)], 0.18, seed + 2)
    blade = mix((band(noise(0.03, seed + 3), 500, 2600) * fall(0.03, 0.009), 0.9), (pane, 0.35))
    return finish(mix((flutter, 0.5), (slap, 1.0, 0.075), (pane, 0.5, 0.076), (blade, 0.65, 0.075 + r.uniform(0.13, 0.16))), -15.5, 0.12, 0.9, 4500)


def ghost_cry(seed):
    """Woooo. Ooo? Oh... hm."""
    r = rng(seed)
    d = 0.95
    shake = np.sin(2 * np.pi * 5.6 * t_(d)) * curve(d, (0, 0), (0.3, 1), (0.8, 0.5), (1, 0))
    f = (293.7, 261.6)[seed % 2] * curve(d, (0, 0.75), (0.45, 1.19), (0.75, 1.12), (1, 0.84)) * (1 + 0.022 * shake)
    woo = mouth(cords(f, 0.35, seed, 0.02), ((0, 300, 700, 2200), (0.5, 380, 780, 2300), (1, 420, 900, 2400)), 5, 0.6) + 0.35 * sine(f)
    out = [(woo * curve(d, (0, 0), (0.35, 1), (0.75, 0.8), (1, 0)), 1.0, 0.0), (swept(noise(d, seed + 1), f * 3, 4) * swell(d, 0.4, 0.4), 0.35, 0.0)]
    # Pockets. Other pocket.
    ask = ((0.17, 0.92, 1.15, (560, 950, 2500), 1.0), (0.26, 0.86, 1.36, (300, 1000, 2200), 1.17)) if seed % 2 else ((0.24, 1.12, 0.84, (560, 950, 2500), 1.0), (0.2, 0.84, 1.19, (300, 1000, 2200), 1.27))
    for k, (long, a, b, shape, at) in enumerate(ask):
        g = 293.7 * curve(long, (0, a), (0.4, (a + b) / 2), (1, b))
        x = mouth(cords(g, 0.25, seed + 5 + k, 0.02), ((0,) + tuple(0.85 * v for v in shape), (0.3,) + shape, (1,) + shape), 5, 1.3) + 0.15 * sine(g)
        out.append((x * swell(long, 0.04, 0.09), 0.85, at))
    pat = [(low(noise(0.06, seed + 9 + k), 600) * fall(0.06, 0.03, 0.006), 0.7, at) for k, at in enumerate((1.08 + r.uniform(0, 0.02), 1.42))]
    return finish(mix(*out, *pat), -20, 0.32, 1.6, 2600, 1.78)


def rival_cry(seed):
    """Through the nose, and in no hurry."""
    notes = ((174.6, 164.8, 146.8), (146.8, 174.6, 164.8, 146.8))[seed % 2]
    hum = laugh(notes, (300, 1050, 2300), 0.185, 0.115, seed, 0.25, 0.9, 4)
    sniff = band(noise(0.14, seed + 60), 1100, 3400) * swell(0.14, 0.09, 0.03)
    return finish(mix((hum, 1.0), (sniff, 0.22, 0.185 * len(notes) + 0.12)), -16.5, 0.14, 1.0, 3000)


def rival_dig(seed):
    """Somebody else's pickaxe, round a corner. Nothing in it is as low or as bright as yours."""
    near = dig(seed).mean(1)
    fast = np.interp(np.arange(0, len(near) - 1, 1.12), np.arange(len(near)), near)
    x = low(high(fast, 260), 2300)
    return finish(mix((x, 1.0), (x, 0.3, 0.11)), -23.5, 0.55, 1.5, 2200, 1.0)


EFFECTS = {}
for _k in range(4):
    EFFECTS["Dig_%d" % _k] = lambda k=_k: dig(10 + k)
    EFFECTS["DigIce_%d" % _k] = lambda k=_k: dig(20 + k, True)
    EFFECTS["Hit_%d" % _k] = lambda k=_k: hit(30 + k)
for _k in range(3):
    EFFECTS["DigDirt_%d" % _k] = lambda k=_k: soft_dig(330 + 4 * k)
    EFFECTS["BreakDirt_%d" % _k] = lambda k=_k: slump(350 + 4 * k)
    EFFECTS["BreakSand_%d" % _k] = lambda k=_k: slump(370 + 4 * k, True)
    EFFECTS["Break_%d" % _k] = lambda k=_k: crumble(40 + k)
    EFFECTS["BreakIce_%d" % _k] = lambda k=_k: crumble(50 + k, True)
    EFFECTS["Swing_%d" % _k] = lambda k=_k: swing(60 + k)
    EFFECTS["Bow_%d" % _k] = lambda k=_k: bow(70 + k)
    EFFECTS["Kill_%d" % _k] = lambda k=_k: squelch(80 + k)
    EFFECTS["HeroHurt_%d" % _k] = lambda k=_k: hero_hurt(90 + k)
for _k in range(3):
    EFFECTS["IceLands_%d" % _k] = lambda k=_k: ice_lands(120 + 3 * k)
    EFFECTS["Thunder_%d" % _k] = lambda k=_k: thunder(140 + 5 * k)
for _k in range(3):
    EFFECTS["GhostHit_%d" % _k] = lambda k=_k: ghost_hit(150 + k)
    EFFECTS["Punch_%d" % _k] = lambda k=_k: punch(160 + 2 * k)
    EFFECTS["Obsidian_%d" % _k] = lambda k=_k: obsidian(170 + 2 * k)
    EFFECTS["Wood_%d" % _k] = lambda k=_k: wood_hit(180 + k)
    EFFECTS["Bread_%d" % _k] = lambda k=_k: bread_hit(190 + 2 * k)
    EFFECTS["Blade_%d" % _k] = lambda k=_k: blade_hit(200 + 2 * k)
    EFFECTS["ArrowHit_%d" % _k] = lambda k=_k: arrow_hit(280 + 2 * k)
    EFFECTS["MagicHit_%d" % _k] = lambda k=_k: magic_hit(290 + 2 * k)
    EFFECTS["GateHit_%d" % _k] = lambda k=_k: gate_hit(300 + 2 * k)
    EFFECTS["StoneLands_%d" % _k] = lambda k=_k: stone_lands(320 + 3 * k)
    EFFECTS["Pan_%d" % _k] = lambda k=_k: pan_hit(210 + k)
for _k in range(2):
    EFFECTS["GhostSwing_%d" % _k] = lambda k=_k: ghost_swing(220 + k)
    EFFECTS["AlarmClock_%d" % _k] = lambda k=_k: alarm_hit(230 + 10 * k)
    EFFECTS["Paperwork_%d" % _k] = lambda k=_k: paperwork_hit(250 + k)
    EFFECTS["Twang_%d" % _k] = lambda k=_k: twang(260 + 2 * k)
    EFFECTS["BrokenWindow_%d" % _k] = lambda k=_k: twang(270 + 3 * k, True)
for _k in range(2):
    EFFECTS["SwingHeavy_%d" % _k] = lambda k=_k: swing(100 + k, True)
    EFFECTS["Staff_%d" % _k] = lambda k=_k: staff(110 + k)
EFFECTS.update({
    "Gold": gold, "Gem": gem, "Spark": spark, "Flare": flare, "Heal": heal, "Fireball": fireball, "Shatter": shatter, "Meteor": meteor,
    "Explode": explode, "Slam": slam, "Ultimate": ultimate, "HeroDown": hero_down, "Jump": jump, "Potion": potion, "LevelUp": level_up,
    "SkillLearnt": skill_learnt, "SkillGrew": skill_grew, "ItemDrop": item_drop, "ItemFound": item_found, "MapFound": map_found, "Buy": buy,
    "TooDear": too_dear, "GateSeal": gate_seal, "GateOpen": gate_open, "BossFell": boss_fell, "BossRose": boss_rose, "ChildFreed": child_freed,
    "GreaterHeal": greater_heal, "IceBolt": ice_bolt, "IceRain": ice_rain, "LightningHands": lightning_hands, "LightningStorm": lightning_storm,
    "FireArrows": fire_arrows, "FrostArrows": frost_arrows, "Blink": blink, "Haste": haste, "Shield": shield, "Blocked": blocked, "Invulnerability": invulnerability, "Leech": leech, "Tunnel": tunnel,
    "Detector": detector, "BulletTime": bullet_time, "WentHome": went_home, "BossCard": boss_card, "Tick": tick, "Pick": pick,
    "Till": lambda: till(112), "PutOn": put_on, "InBag": in_bag, "Mana": mana, "Scroll": scroll, "Book": book, "Saved": saved, "CaveIn": cave_in,
    # Muttered to nobody, from the floor of a cave; and somebody who has all the cave to himself.
    **{line + who: lambda line=line, who=who: voice(line + who, 0.22, 1.6) for line in ("Wakes", "Hangover", "Happened", "Warm") for who in ("Male", "Female")},
    **{name: lambda name=name: voice(name, 0.22, 1.6) for name in (
        "WorkMale", "BackMale", "BedMale", "AgainMale", "TrousersMale", "KebabMale", "DaveMale",
        "GravelFemale", "StarFemale", "HoleFemale", "DateFemale", "WorseFemale", "ShoeFemale", "WineFemale")},
    "Lost": lambda: voice("Lost", 0.4, 2.8, 1.05, 0.5, -14),
    # The one in charge, when he has had to watch what you did.
    **{name: lambda name=name: voice(name, 0.4, 2.8, 1.05, 0.5, -14) for name in (
        "TutorWalk", "TutorBack", "TutorRun", "TutorJump", "TutorDig", "TutorStone", "TutorGold", "TutorGary", "TutorPunch", "TutorMelee", "TutorBow", "TutorStaff",
        "TutorSpell", "TutorDrink", "TutorWarm", "TutorWear", "TutorSpend", "TutorConstitution", "TutorIntelligence", "TutorDexterity", "TutorClass", "TutorGrub", "TutorSkills", "TutorBoss", "TutorDoor",
        "AllStrength", "StrengthThinking", "StrengthWall", "AllConstitution", "ConstitutionPlans", "ConstitutionDodge", "AllIntelligence",
        "IntelligenceHelp", "IntelligenceEnds", "AllDexterity", "DexterityPockets", "DexterityPull", "SpreadBuffet", "SpreadBrave",
        "MoleGlasses", "BatsBirthday", "MimicBox", "SnatcherRent", "DoormanList", "SnowmanNose", "PenguinMate", "YetiHat", "IcicleHang", "SlimeHalf",
        "MoneyburnerBroke", "KettleTea", "PriestFlock", "MeterAppeal", "GhostTwice", "RivalUnion", "JustABox", "RivalSeen", "DaveForge", "WeldFirst", "HoneFirst", "GodMade", "GodLabel", "LateFirst", "GoldFire", "GotAway",
        "TenPunched", "CouldBrawl", "NowBrawler", "SpentIt", "UnarmedClass", "Stubborn", "SheepBarbara", "SheepCounting", "SheepJumper", "PuppySit", "PuppyBiscuit", "PuppyBall", "PuppyBowl", "MotherOrphans", "RamFamily",
        "GoblinRetired", "GoblinMortgage", "StewardUnion", "BearAsleep", "DaddyPorridge", "GrubButterfly", "GrubMum", "MobQuiet")},
    "BurnMale": lambda: voice("BurnMale", 0.22, 1.6), "BurnFemale": lambda: voice("BurnFemale", 0.22, 1.6),
    **{f"{name}_{k}": lambda make=make, s=s, k=k: make(s + 7 * k) for name, make, s in (("WetSlap", wet_slap, 400), ("PaperSlap", paper_slap, 430), ("Clonk", clonk, 460),
        ("Racket", racket, 490), ("Plunge", plunge, 520), ("Squirt", squirt, 550), ("BubblePop", bubble_pop, 580)) for k in range(2)},
    **{f"BoomerangThrow_{k}": lambda k=k: boomerang_throw(900 + 10 * k) for k in range(2)}, **{f"BoomerangWhirl_{k}": lambda k=k: boomerang_whirl(930 + 10 * k) for k in range(3)},
    **{f"BoomerangHit_{k}": lambda k=k: boomerang_hit(960 + 10 * k) for k in range(2)}, "BoomerangCatch": boomerang_catch,
    "DoorOpen": door_open, "Hatch": hatch, "MirrorBreak": mirror_break, "Robbed": robbed, "Sizzle": sizzle, **{f"Snarl_{k}": lambda k=k: snarl(340 + 10 * k) for k in range(3)},
    **{name: lambda name=name: voice(name, 0.5, 3.2, 1.05, 0.5, -14) for name in (
        "Narrator", "NarratorFiver", "NarratorLast", "NarratorPickaxe", "NarratorQuietly")}})
# The anvil, and the late.
EFFECTS.update({
    **{f"Hammer_{k}": lambda k=k: hammer(1700 + 10 * k) for k in range(3)}, "Weld": weld, "Hone": hone, "Ascend": ascend,
    **{name: lambda name=name, who=who: late(name, who) for name, who, *_ in lines()}})
# Rooms, and who lives in them.
EFFECTS.update({
    **{f"BrickHit_{k}": lambda k=k: brick_hit(500 + 20 * k) for k in range(3)},
    **{f"BrickBreak_{k}": lambda k=k: brick_break(560 + 40 * k) for k in range(2)},
    **{f"RuneHit_{k}": lambda k=k: rune_hit(650 + 3 * k, (587.3, 698.5, 880.0)[k]) for k in range(3)},
    **{f"LockPick_{k}": lambda k=k: lock_pick(660 + 10 * k) for k in range(4)},
    **{f"IronHit_{k}": lambda k=k: iron_hit(700 + 3 * k) for k in range(2)},
    **{f"Bleat_{k}": lambda k=k: bleat(710 + 10 * k, *((293.7, 0.75), (349.2, 0.6), (261.6, 0.95), (440.0, 0.5))[k]) for k in range(4)},
    **{f"RamRoar_{k}": lambda k=k: ram_roar(750 + 10 * k) for k in range(2)},
    **{f"Yap_{k}": lambda k=k: yap(770 + 10 * k, (1, 2, 3, 2)[k]) for k in range(4)},
    **{f"Whimper_{k}": lambda k=k: whimper(810 + 10 * k) for k in range(2)},
    **{f"MotherGrowl_{k}": lambda k=k: mother_growl(830 + 10 * k) for k in range(2)},
    **{f"BearRoar_{k}": lambda k=k: bear_roar(850 + 10 * k) for k in range(2)},
    **{f"GoblinShout_{k}": lambda k=k: goblin_shout(870 + 40 * k, (
        (("g", OO, 220, 0.09), ("n", AH, 262, 0.10), ("g", AH, 330, 0.26)),
        (("z", EE, 294, 0.08), ("k", OH, 262, 0.09), ("b", ER, 220, 0.09), ("t", EE, 349, 0.24)),
        (("b", OH, 233, 0.12), ("k", AH, 294, 0.30)))[k]) for k in range(3)},
    **{f"Snore_{k}": lambda k=k: snore(1000 + 10 * k) for k in range(3)},
    "RuneBreak": rune_break, "LockOpen": lock_open, "RoomIntro": room_intro, "Shrug": shrug})
# Sixteen more to meet, and what they do to you.
EFFECTS.update({
    **{f"{name}_{k}": lambda make=make, s=s, k=k: make(s + 11 * k) for name, make, s, takes in (
        ("CryMole", mole_cry, 1300, 2), ("CryBats", bats_cry, 1330, 3), ("CrySnatcher", snatcher_cry, 1370, 2), ("ShieldClang", shield_clang, 1400, 3),
        ("CrySnowman", snow_step, 1440, 3), ("CryPenguin", penguin_cry, 1480, 3), ("CryYeti", yeti_cry, 1520, 2), ("CrySlime", slime_cry, 1550, 2),
        ("TicketSlap", ticket_slap, 1580, 2), ("CryGhost", ghost_cry, 1610, 2), ("CryRival", rival_cry, 1640, 2), ("RivalDig", rival_dig, 1680, 2)) for k in range(takes)},
    "CryMimic": mimic_cry, "ChestOpen": chest_open, "CryDoorman": doorman_cry, "PenguinSlide": penguin_slide, "CryIcicle": icicle_cry, "IcicleLand": icicle_land,
    "SlimeSplit": slime_split, "CryMoneyburner": moneyburner_cry, "GoldBurn": gold_burn, "CryKettle": kettle_cry, "KettleBang": kettle_bang,
    "CryPriest": priest_cry, "CryMeter": meter_cry})
LOOPS = {"SpitRoastLoop": (spit_roast_loop, SR), "BurningLoop": (burning_loop, SR), "CaveLoop": (cave_loop, 32000), "FireLoop": (fire_loop, SR), "TellyLoop": (telly_loop, 16000), "RumbleLoop": (rumble_loop, 16000)}
