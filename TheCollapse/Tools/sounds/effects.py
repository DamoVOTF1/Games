"""Every short sound in the game, and the loops of the cave, the fire and the telly."""
from synth import *


def grit(seed):
    r = rng(seed)
    return band(noise(0.03, seed), r.uniform(1200, 3000), r.uniform(4000, 9000)) * fall(0.03, r.uniform(0.006, 0.02))


def pebble(seed):
    r = rng(seed)
    f = r.uniform(500, 1900)
    return ringing([(f, 1, 0.03), (f * 2.7, 0.5, 0.02)], 0.07, seed) + band(noise(0.07, seed), 400, 3000) * fall(0.07, 0.02)


def dig(seed, ice=False):
    r = rng(seed)
    top = r.uniform(0.9, 1.12)
    metal = ringing([(f * top, a, d) for f, a, d in ((2140, 0.5, 0.09), (3310, 0.7, 0.07), (4870, 0.5, 0.05), (6920, 0.3, 0.035))], 0.3, seed)
    knock = mix((band(noise(0.25, seed + 1), 180, 900) * fall(0.25, 0.05), 2.2), (sine(np.linspace(210, 90, int(0.12 * SR))) * fall(0.12, 0.05), 0.9))
    crack = high(noise(0.05, seed + 2), 2500) * fall(0.05, 0.012)
    x = mix((metal, 0.32), (knock, 1.0), (crack, 0.5), (scatter(pebble if not ice else shard, 0.22, 7, seed + 3), 0.30, 0.02))
    return level(trim(cave(x, 0.10, 0.9)), 0.8)


def shard(seed):
    r = rng(seed)
    f = r.uniform(2600, 7600)
    return ringing([(f, 1, 0.08), (f * 1.51, 0.6, 0.06), (f * 2.23, 0.3, 0.04)], 0.14, seed)


def crumble(seed, ice=False):
    x = mix((low(noise(0.7, seed), 900) * fall(0.7, 0.28), 1.6), (sine(np.linspace(120, 45, int(0.35 * SR))) * fall(0.35, 0.2), 0.9),
            (scatter(shard if ice else pebble, 0.55, 42, seed + 1, 1.6), 0.5), (scatter(grit, 0.6, 60, seed + 2, 1.5), 0.45))
    return level(trim(cave(x, 0.16, 1.1)), 0.9, 1.6)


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
    return level(trim(cave(mix((scatter(shard, 0.2, 16, seed, 2.2), 0.7), (high(noise(0.08, seed), 2500) * fall(0.08, 0.02), 0.6), (sine(np.geomspace(240, 90, int(0.12 * SR))) * fall(0.12, 0.06), 0.6)), 0.2, 1.2, 8000)), 0.6)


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
    roll = swept(noise(long, seed + 1), np.geomspace(1500, 90, n), 0.7, "low") * fall(long, 0.9, 0.01)
    return level(trim(cave(mix((crack, 1.5), (crackle(0.12, 12, seed + 2), 0.8), (roll, 1.5, 0.02), (sine(np.geomspace(80, 34, n)) * fall(long, 0.7), 0.7)), 0.3, 2.2)), 0.9, 1.9)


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
    air = swept(noise(long, 290), np.geomspace(6500, 220, n), 1.1) * fall(long, 1.5, 0.03)
    beat = [(sine(np.geomspace(74, 42, int(0.2 * SR))) * fall(0.2, 0.1), a, at) for at, a in ((0.9, 1.0), (1.12, 0.6), (1.9, 0.9), (2.12, 0.5))]
    return level(trim(cave(mix((drop, 0.7), (air, 0.7), *beat), 0.45, 3.0, 4500)), 0.8)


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


EFFECTS = {}
for _k in range(4):
    EFFECTS["Dig_%d" % _k] = lambda k=_k: dig(10 + k)
    EFFECTS["DigIce_%d" % _k] = lambda k=_k: dig(20 + k, True)
    EFFECTS["Hit_%d" % _k] = lambda k=_k: hit(30 + k)
for _k in range(3):
    EFFECTS["Break_%d" % _k] = lambda k=_k: crumble(40 + k)
    EFFECTS["BreakIce_%d" % _k] = lambda k=_k: crumble(50 + k, True)
    EFFECTS["Swing_%d" % _k] = lambda k=_k: swing(60 + k)
    EFFECTS["Bow_%d" % _k] = lambda k=_k: bow(70 + k)
    EFFECTS["Kill_%d" % _k] = lambda k=_k: squelch(80 + k)
    EFFECTS["HeroHurt_%d" % _k] = lambda k=_k: hero_hurt(90 + k)
for _k in range(3):
    EFFECTS["IceLands_%d" % _k] = lambda k=_k: ice_lands(120 + 3 * k)
    EFFECTS["Thunder_%d" % _k] = lambda k=_k: thunder(140 + 5 * k)
for _k in range(2):
    EFFECTS["SwingHeavy_%d" % _k] = lambda k=_k: swing(100 + k, True)
    EFFECTS["Staff_%d" % _k] = lambda k=_k: staff(110 + k)
EFFECTS.update({
    "Gold": gold, "Gem": gem, "Spark": spark, "Flare": flare, "Heal": heal, "Fireball": fireball, "Shatter": shatter, "Meteor": meteor,
    "Explode": explode, "Slam": slam, "Ultimate": ultimate, "HeroDown": hero_down, "Jump": jump, "Potion": potion, "LevelUp": level_up,
    "SkillLearnt": skill_learnt, "SkillGrew": skill_grew, "ItemDrop": item_drop, "ItemFound": item_found, "MapFound": map_found, "Buy": buy,
    "TooDear": too_dear, "GateSeal": gate_seal, "GateOpen": gate_open, "BossFell": boss_fell, "BossRose": boss_rose, "ChildFreed": child_freed,
    "GreaterHeal": greater_heal, "IceBolt": ice_bolt, "IceRain": ice_rain, "LightningHands": lightning_hands, "LightningStorm": lightning_storm,
    "Blink": blink, "Haste": haste, "Shield": shield, "Blocked": blocked, "Invulnerability": invulnerability, "Leech": leech, "Tunnel": tunnel,
    "Detector": detector, "BulletTime": bullet_time, "WentHome": went_home, "BossCard": boss_card, "Tick": tick, "Pick": pick})
LOOPS = {"CaveLoop": (cave_loop, 32000), "FireLoop": (fire_loop, SR), "TellyLoop": (telly_loop, 16000), "RumbleLoop": (rumble_loop, 16000)}
