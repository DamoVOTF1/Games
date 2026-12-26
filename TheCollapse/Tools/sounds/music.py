"""The music, written out as notes and played on instruments made in synth.py."""
from effects import *

NOTES = {"C": 0, "Db": 1, "D": 2, "Eb": 3, "E": 4, "F": 5, "Gb": 6, "F#": 6, "G": 7, "Ab": 8, "A": 9, "Bb": 10, "B": 11}


def hz(note):
    """D2, Bb3 and so on."""
    return 440.0 * 2 ** ((NOTES[note[:-1]] + 12 * (int(note[-1]) + 1) - 69) / 12)


_kept = {}


def kept(make, *how):
    """Each note is only worked out once."""
    if (make, how) not in _kept:
        _kept[(make, how)] = make(*how)
    return _kept[(make, how)]


def strings(note, long, bite):
    """A section of low strings. bite is how hard the bow digs in."""
    f = hz(note)
    x = sum(saw(f * (1 + d), long, 0.17 * k) for k, d in enumerate((-0.007, -0.003, 0.001, 0.004, 0.008))) / 5
    n = len(x)
    top = 900 + 2600 * bite
    x = swept(x, np.interp(np.arange(n), [0, 0.02 * SR, 0.12 * SR, n], [500, top, top * 0.55, 500]), 0.9, "low")
    return (x + 0.10 * bite * band(noise(long, int(f)), 1500, 5000)) * swell(long, 0.008 if bite > 0.3 else 0.25, min(0.08, long * 0.4))


def brass(note, long, bright):
    f = hz(note)
    t = t_(long)
    bend = f * (1 + 0.004 * np.sin(2 * np.pi * 5.2 * t) * np.minimum(1, t / 0.5))
    x = sum((((np.cumsum(bend * (1 + d)) / SR + 0.31 * k) % 1) * 2 - 1) for k, d in enumerate((-0.005, 0.0, 0.006))) / 3
    n = len(x)
    return swept(x, np.interp(np.arange(n), [0, 0.07 * SR, 0.3 * SR, n], [250, bright, bright * 0.7, bright * 0.45]), 0.9, "low") * swell(long, 0.035, 0.10)


def choir(note, long):
    f = hz(note)
    t = t_(long)
    x = sum((((np.cumsum(f * (1 + d + 0.006 * np.sin(2 * np.pi * (4.6 + 0.4 * k) * t + k))) / SR + 0.23 * k) % 1) * 2 - 1) for k, d in enumerate((-0.006, -0.002, 0.003, 0.007))) / 4
    ah = band(x, 560, 860) + 0.6 * band(x, 980, 1320) + 0.22 * band(x, 2300, 2900)
    return ah * swell(long, 0.35, 0.45)


def bass(note, long):
    f = hz(note)
    return low(saw(f, long) + 0.8 * sine(f, long), 380) * swell(long, 0.006, 0.06)


def anvil():
    return ringing([(1210, 1, 0.5), (2874, 0.7, 0.4), (3921, 0.6, 0.3), (6033, 0.4, 0.2)], 0.7, 8) + high(noise(0.7, 3), 4000) * fall(0.7, 0.03)


def rattle():
    return band(noise(0.16, 12), 900, 5200) * fall(0.16, 0.06) + drum(2, 190, 0.16) * 0.5


def crash():
    return high(noise(2.4, 13), 3200) * fall(2.4, 1.6, 0.002) + band(noise(2.4, 14), 5000, 9000) * fall(2.4, 1.0, 0.002)


class Score:
    """A page of notes. Times are in beats."""

    def __init__(self, tempo, beats):
        self.beat, self.beats = 60.0 / tempo, beats
        self.out = np.zeros((int((beats * self.beat + 5) * SR), 2))

    def put(self, x, at, loud, where=0.0):
        i = int(at * self.beat * SR)
        s = pan(x, where) if x.ndim == 1 else x
        s = s[:max(0, len(self.out) - i)]
        self.out[i:i + len(s)] += s * loud

    def done(self, wet, seconds, dark, peak, drive):
        x = cave(high(self.out, 28), wet, seconds, dark)
        return level(loop(x, self.beats * self.beat), peak, drive)


def boss():
    """140 to the minute in D minor. Thirty-two bars: it gathers, attacks, holds its breath, and comes back worse."""
    s = Score(140, 128)
    roots = {"D": ("D2", "D3", "F3", "A3"), "Bb": ("Bb1", "Bb2", "D3", "F3"), "G": ("G1", "G2", "Bb2", "D3"), "A": ("A1", "A2", "C#3".replace("C#", "Db"), "E3"), "Eb": ("Eb2", "Eb3", "G3", "Bb3")}
    plan = ["D", "D", "Bb", "A", "D", "D", "Eb", "A", "D", "D", "Bb", "A", "G", "D", "Eb", "A", "D", "D", "Bb", "Bb", "G", "G", "A", "A", "D", "Eb", "D", "Bb", "G", "D", "Eb", "A"]
    # How each bar moves round its root, in half steps, eight to the bar.
    figure = (0, 0, 3, 0, 1, 0, -2, 0)
    names = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]

    def step(note, by):
        n = NOTES[note[:-1]] + 12 * int(note[-1]) + by
        return names[n % 12] + str(n // 12)

    for bar, chord in enumerate(plan):
        at = bar * 4.0
        root, up, third, fifth = roots[chord]
        quiet = 16 <= bar < 24
        full = bar >= 24
        # Low strings, never stopping.
        for k in range(8):
            hard = k in (0, 3, 6)
            loud = (0.34 if hard else 0.21) * (0.55 if quiet else 1.0)
            for note, side in ((step(up, figure[k]), -0.45), (step(root, figure[k]), 0.35)):
                s.put(kept(strings, note, 0.20, 0.9 if hard else 0.5), at + k * 0.5, loud, side)
            if full or (8 <= bar < 16 and k % 2):
                s.put(kept(strings, step(up, 12 + figure[k]), 0.10, 0.7), at + k * 0.5 + 0.25, 0.12, 0.6)
        for k in ((0, 1.5, 3) if not quiet else (0,)):
            s.put(kept(bass, root, 0.42 if not quiet else 1.5), at + k, 0.42)
        # Drums.
        if quiet:
            beats = [(0, 1.0, 74), (2.5, 0.5, 92)] + ([(3 + 0.25 * k, 0.3 + 0.12 * k, 110) for k in range(4)] if bar % 4 == 3 else [])
        elif bar < 8:
            beats = [(0, 1.0, 74), (1.5, 0.6, 88), (2, 0.8, 78), (3, 0.5, 98), (3.5, 0.6, 98)]
        else:
            beats = [(0, 1.1, 72), (0.75, 0.5, 98), (1.5, 0.8, 84), (2, 1.0, 74), (2.75, 0.5, 98), (3, 0.7, 88), (3.5, 0.8, 98)]
        for k, loud, f in beats:
            s.put(kept(drum, int(f), float(f), 0.8), at + k, 0.62 * loud, -0.15 if f < 90 else 0.25)
        if bar >= 8 and not quiet:
            for k in (1, 3):
                s.put(kept(rattle), at + k, 0.30, 0.1)
            for k in range(8):
                s.put(kept(rattle), at + k * 0.5 + 0.25, 0.06, -0.4)
        if full:
            for k in (0, 1.5, 2.5):
                s.put(kept(anvil), at + k, 0.13, 0.5)
        if bar in (0, 8, 16, 24, 28):
            s.put(kept(crash), at, 0.30, 0.2)
        # Voices.
        if quiet or full:
            for note, side in ((up, -0.6), (third, 0.0), (fifth, 0.6), (step(up, 12), 0.2)):
                s.put(kept(choir, note, 4 * s.beat + 0.35), at, 0.55 if quiet else 0.42, side)
        elif bar % 4 == 3:
            for note in (up, third, fifth):
                s.put(kept(brass, note, 2 * s.beat, 1500), at + 2, 0.20, 0.3)
    # The tune: a horn line that climbs, sinks, and climbs higher.
    tune = [(0, "D4", 1.5), (1.5, "E4", 0.5), (2, "F4", 2), (4, "E4", 1), (5, "D4", 1), (6, "A3", 2), (8, "Bb3", 1.5), (9.5, "D4", 0.5), (10, "F4", 2), (12, "E4", 3), (15, "Db4", 1),
            (16, "G4", 1.5), (17.5, "F4", 0.5), (18, "D4", 2), (20, "F4", 1), (21, "E4", 1), (22, "D4", 2), (24, "Eb4", 1.5), (25.5, "G4", 0.5), (26, "Bb4", 2), (28, "A4", 4)]
    for at, note, long in tune:
        s.put(kept(brass, note, long * s.beat * 0.96, 2600), 32 + at, 0.40, -0.2)
        s.put(kept(brass, step(note, -12), long * s.beat * 0.96, 1500), 32 + at, 0.28, 0.3)
        s.put(kept(brass, note, long * s.beat * 0.96, 3400), 96 + at, 0.42, -0.25)
        s.put(kept(brass, step(note, 12), long * s.beat * 0.96, 3000), 96 + at, 0.20, 0.25)
        s.put(kept(brass, step(note, -12), long * s.beat * 0.96, 1700), 96 + at, 0.30, 0.35)
    for bar in range(0, 8, 2):
        # Stabs while it gathers.
        for note in roots[plan[bar]][1:]:
            s.put(kept(brass, note, 0.3, 2000), bar * 4, 0.22, 0.2)
            s.put(kept(brass, note, 0.3, 2000), bar * 4 + 1.5, 0.16, 0.2)
    return s.done(0.22, 2.0, 4200, 0.92, 2.0)


def rest():
    """A tune by the fire, on something with strings."""
    s = Score(72, 64)
    chords = [("D3", "A3", "D4", "F#4"), ("G2", "D3", "B3", "G4"), ("E3", "B3", "E4", "G4"), ("A2", "E3", "A3", "Db4"),
              ("B2", "F#3", "B3", "D4"), ("G2", "D3", "G3", "B3"), ("D3", "A3", "D4", "F#4"), ("A2", "E3", "A3", "D4")] * 2
    for bar, notes in enumerate(chords):
        for k, which in enumerate((0, 2, 1, 3, 2, 1, 3, 1)):
            f = hz(notes[which])
            s.put(kept(pluck, f, 2.6, 0.35, 0.997, 5 + which), bar * 4 + k * 0.5 + (0.02 if k % 2 else 0), 0.30 if k == 0 else 0.19, -0.3 + 0.2 * which)
        for note in notes[1:3]:
            s.put(kept(warm, note, 4 * s.beat + 0.6), bar * 4, 0.045, 0.4)
    tune = [(0, "F#5", 1.5), (1.5, "E5", 0.5), (2, "D5", 2), (4, "B4", 1), (5, "D5", 1), (6, "G5", 2), (8, "F#5", 1), (9, "E5", 1), (10, "B4", 2), (12, "Db5", 1), (13, "D5", 1), (14, "E5", 2),
            (16, "D5", 1.5), (17.5, "Db5", 0.5), (18, "B4", 2), (20, "D5", 1), (21, "B4", 1), (22, "G4", 2), (24, "A4", 1), (25, "D5", 1), (26, "F#5", 1), (27, "E5", 1), (28, "D5", 4)]
    for at, note, long in tune:
        s.put(kept(pluck, hz(note), 2.2, 0.6, 0.996, 21), 32 + at, 0.34, 0.15)
        if at >= 16:
            s.put(kept(box, hz(note) * 2, 1.4), 32 + at, 0.05, 0.4)
    return s.done(0.32, 2.4, 5000, 0.7, 1.2)


def warm(note, long):
    f = hz(note)
    return low(sum(saw(f * (1 + d), long, k * 0.3) for k, d in enumerate((-0.004, 0.003))), 700) * swell(long, 0.9, 1.0)


def title():
    """Slow, low and a long way down."""
    s = Score(54, 48)
    chords = [("D2", "A2", "D3", "F3"), ("D2", "A2", "D3", "E3"), ("Bb1", "F2", "D3", "F3"), ("G1", "D2", "Bb2", "D3"), ("D2", "A2", "D3", "F3"), ("F2", "C3", "F3", "A3"),
              ("Eb2", "Bb2", "Eb3", "G3"), ("A1", "E2", "A2", "Db3"), ("D2", "A2", "D3", "F3"), ("Bb1", "F2", "D3", "F3"), ("Eb2", "Bb2", "Eb3", "G3"), ("A1", "E2", "A2", "E3")]
    for bar, notes in enumerate(chords):
        for note, side in zip(notes, (0, -0.4, 0.4, 0.1)):
            s.put(kept(choir, note, 4 * s.beat + 1.2), bar * 4, 0.36, side)
            s.put(kept(strings, note, 4 * s.beat + 0.8, 0.12), bar * 4, 0.16, -side)
        s.put(kept(drum, 66, 60.0, 1.6), bar * 4, 0.55)
        if bar % 2:
            s.put(kept(drum, 66, 60.0, 1.6), bar * 4 + 3.5, 0.25)
    tune = [(8, "A4", 3), (11, "F4", 1), (12, "G4", 2), (14, "D4", 2), (16, "F4", 3), (19, "E4", 1), (20, "C4", 4), (24, "G4", 2), (26, "Bb4", 2), (28, "A4", 4), (36, "D5", 3), (39, "A4", 1), (40, "Bb4", 2), (42, "G4", 2), (44, "E4", 3.6)]
    for at, note, long in tune:
        s.put(kept(brass, note, long * s.beat, 1100), at, 0.22, -0.1)
    return s.done(0.45, 3.4, 3200, 0.7, 1.2)


MUSIC = {"BossMusic": boss, "RestMusic": rest, "TitleMusic": title}
