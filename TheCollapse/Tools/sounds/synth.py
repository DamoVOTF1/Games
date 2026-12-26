"""Makes sound out of nothing but sums: noise, filters, ringing metal, plucked strings and a cave to put them in.

A sound is a numpy array, one row for each sample, one column (mono) or two (stereo), at 44100 a second.
"""
import os
import struct

import numpy as np
from scipy.signal import butter, fftconvolve, lfilter, sosfilt, sosfiltfilt

SR = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "Sounds")


def t_(seconds):
    return np.arange(int(seconds * SR)) / SR


def rng(seed):
    return np.random.default_rng(seed)


def noise(seconds, seed=0):
    return rng(seed).uniform(-1, 1, int(seconds * SR))


def low(x, f, order=2):
    return sosfilt(butter(order, min(f, SR * 0.45), "low", fs=SR, output="sos"), x, axis=0)


def high(x, f, order=2):
    return sosfilt(butter(order, f, "high", fs=SR, output="sos"), x, axis=0)


def band(x, a, b, order=2):
    return sosfilt(butter(order, [a, min(b, SR * 0.45)], "band", fs=SR, output="sos"), x, axis=0)


def swept(x, cutoffs, q=0.8, kind="band", block=256):
    """A filter whose frequency moves: cutoffs is one value for each sample."""
    out = np.zeros(len(x))
    z = np.zeros(2)
    for i in range(0, len(x), block):
        w = 2 * np.pi * min(cutoffs[min(i, len(cutoffs) - 1)], SR * 0.45) / SR
        a = np.sin(w) / (2 * q)
        c = np.cos(w)
        if kind == "band":
            b = [a, 0, -a]
        elif kind == "low":
            b = [(1 - c) / 2, 1 - c, (1 - c) / 2]
        else:
            b = [(1 + c) / 2, -(1 + c), (1 + c) / 2]
        d = [1 + a, -2 * c, 1 - a]
        out[i:i + block], z = lfilter(np.array(b) / d[0], np.array(d) / d[0], x[i:i + block], zi=z)
    return out


def fall(seconds, decay, attack=0.001):
    """Up fast, then dying away. decay is the time to lose most of it."""
    t = t_(seconds)
    return np.minimum(1, t / max(attack, 1e-5)) * np.exp(-t * 4.0 / decay) * np.minimum(1, (seconds - t) / 0.01)


def swell(seconds, up, down):
    t = t_(seconds)
    return np.minimum(1, t / up) ** 1.5 * np.minimum(1, (seconds - t) / down) ** 1.5


def sine(freqs, seconds=None):
    """freqs is one number, or one for each sample."""
    f = np.full(int(seconds * SR), float(freqs)) if seconds else np.asarray(freqs, float)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def saw(f, seconds, phase=0.0):
    p = (f * t_(seconds) + phase) % 1
    y = 2 * p - 1
    # Rounds the corner off, or it would whistle.
    d = f / SR
    y[p < d] -= (2 * (p[p < d] / d) - (p[p < d] / d) ** 2 - 1)
    q = (p[p > 1 - d] - 1) / d
    y[p > 1 - d] -= q * q + 2 * q + 1
    return y


def ringing(partials, seconds, seed=0, spread=0.0):
    """Something hard that has been struck: (frequency, loudness, decay) for each way it can ring."""
    t = t_(seconds)
    r = rng(seed)
    out = np.zeros(len(t))
    for f, a, d in partials:
        out += a * np.sin(2 * np.pi * f * (1 + spread * r.uniform(-1, 1)) * t + r.uniform(0, 6.28)) * np.exp(-t * 4.0 / d)
    return out * np.minimum(1, (seconds - t) / 0.01)


def pluck(f, seconds, bright=0.5, damp=0.996, seed=0):
    n = max(2, int(SR / f - 0.5))
    # A string can only be a whole number of samples long, so play it a little fast or slow to be in tune.
    fast = f * (n + 0.5) / SR
    x = np.zeros(int(seconds * SR * max(fast, 1)) + 2)
    x[:n] = low(rng(seed).uniform(-1, 1, n), 1200 + 9000 * bright, 1)
    x[:n] -= x[:n].mean()
    a = np.zeros(n + 2)
    a[0], a[n], a[n + 1] = 1, -0.5 * damp, -0.5 * damp
    y = lfilter([1], a, x)
    y = np.interp(t_(seconds) * SR * fast, np.arange(len(y)), y)
    return y / max(np.abs(y).max(), 1e-9) * np.minimum(1, (seconds - t_(seconds)) / 0.05)


def scatter(make, seconds, count, seed=0, early=1.0, quieter=0.7):
    """Many small sounds strewn over a while. early > 1 bunches them at the start."""
    r = rng(seed)
    out = np.zeros(int(seconds * SR) + SR)
    for k in range(count):
        s = make(int(r.integers(1 << 30)))
        at = r.uniform(0, 1) ** early
        i = int(at * seconds * SR)
        out[i:i + len(s)] += s * r.uniform(0.3, 1) * (1 - quieter * at)
    return out


def mix(*layers):
    """Lays sounds over each other: arrays, or (array, loudness, start)."""
    parts = [(p, 1.0, 0.0) if isinstance(p, np.ndarray) else (p + (0.0,))[:3] for p in layers]
    wide = any(p[0].ndim == 2 for p in parts)
    long = max(len(p[0]) + int(p[2] * SR) for p in parts)
    out = np.zeros((long, 2) if wide else long)
    for x, a, at in parts:
        i = int(at * SR)
        x = np.stack([x, x], 1) if wide and x.ndim == 1 else x
        out[i:i + len(x)] += x * a
    return out


def pan(x, where):
    """-1 is left, 1 is right."""
    a = (where + 1) * np.pi / 4
    return np.stack([x * np.cos(a), x * np.sin(a)], 1) * 1.2


_rooms = {}


def room(seconds=2.0, dark=3500, seed=1):
    if (seconds, dark, seed) not in _rooms:
        n = int(seconds * SR)
        t = np.arange(n) / SR
        ir = rng(seed).normal(size=(n, 2)) * np.exp(-t * 6.9 / seconds)[:, None]
        ir = low(ir, dark, 1) * np.minimum(1, t / 0.012)[:, None]
        _rooms[(seconds, dark, seed)] = ir / np.sqrt((ir ** 2).sum(0))
    return _rooms[(seconds, dark, seed)]


def cave(x, wet=0.3, seconds=2.0, dark=3500):
    """The same sound in a big stone room."""
    s = np.stack([x, x], 1) if x.ndim == 1 else x
    ir = room(seconds, dark)
    back = np.stack([fftconvolve(s[:, c], ir[:, c]) for c in (0, 1)], 1)
    out = back * wet
    out[:len(s)] += s
    return out


def loop(x, seconds):
    """Cuts to length, with whatever runs over the end laid on the beginning, so that it goes round without a join."""
    n = int(seconds * SR)
    out = x[:n].copy()
    rest = x[n:]
    while len(rest):
        out[:len(rest)] += rest[:n]
        rest = rest[n:]
    return out


def level(x, peak=0.85, drive=1.0):
    x = x / max(np.abs(x).max(), 1e-9)
    if drive > 1:
        x = np.tanh(x * drive) / np.tanh(drive)
    return x * peak


def loudness(x):
    """How loud it is to an ear rather than to a meter: the loudest 0.4 seconds, in decibels, with the bass counting for less."""
    s = np.stack([x, x], 1) if x.ndim == 1 else x
    s = lfilter([1.53512485958697, -2.69169619938640, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], s, axis=0)
    s = high(s, 38)
    total = np.cumsum(np.concatenate([np.zeros(1), (s ** 2).sum(1), np.zeros(int(0.4 * SR))]))
    n = int(0.4 * SR)
    return 10 * np.log10(max((total[n:] - total[:-n]).max() / n, 1e-9)) - 0.7


def even(x, loud, peak=0.95):
    """As loud as asked, so that several takes come out alike. Something with a sharp front has it squashed to get there."""
    x = x / max(np.abs(x).max(), 1e-9)
    for drive in (0, 1, 1.5, 2, 2.5, 3, 3.5, 4):
        y = np.tanh(x * drive) / np.tanh(drive) if drive else x
        gain = 10 ** ((loud - loudness(y)) / 20)
        if gain <= peak:
            break
    return y * min(gain, peak)


def trim(x, floor=0.0015):
    loud = np.abs(x).max(1) if x.ndim == 2 else np.abs(x)
    end = np.nonzero(loud > floor)[0]
    end = min(len(x), (end[-1] if len(end) else 0) + 400)
    x = x[:end].copy()
    k = min(400, len(x))
    ramp = np.linspace(1, 0, k)
    x[-k:] *= ramp[:, None] if x.ndim == 2 else ramp
    return x


# ---- Files --------------------------------------------------------------------------------

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173,
        190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
        2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
        18500, 20350, 22385, 24623, 27086, 29794, 32767]
MOVE = [-1, -1, -1, -1, 2, 4, 6, 8]


def pack(x):
    """Four bits a sample (IMA ADPCM), a quarter of the size. Sound/Clip.cpp unpacks it."""
    guess, step, codes = 0, 0, np.zeros(len(x) + len(x) % 2, np.uint8)
    for i, v in enumerate(x.tolist()):
        size = STEP[step]
        gap = v - guess
        code = 8 if gap < 0 else 0
        gap = abs(gap)
        change = size >> 3
        if gap >= size:
            code |= 4
            gap -= size
            change += size
        if gap >= size >> 1:
            code |= 2
            gap -= size >> 1
            change += size >> 1
        if gap >= size >> 2:
            code |= 1
            change += size >> 2
        guess = max(-32768, min(32767, guess - change if code & 8 else guess + change))
        step = max(0, min(88, step + MOVE[code & 7]))
        codes[i] = code
    return (codes[0::2] | (codes[1::2] << 4)).astype(np.uint8).tobytes()


def save(name, x, rate=SR):
    """Content/Sounds/name.snd: CSND, sample rate, channels, samples in each channel, then the channels one after another."""
    os.makedirs(OUT, exist_ok=True)
    if rate != SR:
        x = sosfiltfilt(butter(8, rate * 0.46, "low", fs=SR, output="sos"), x, axis=0)
        old = np.arange(len(x)) / SR
        new = np.arange(int(len(x) * rate / SR)) / rate
        x = np.stack([np.interp(new, old, x[:, c]) for c in range(x.shape[1])], 1) if x.ndim == 2 else np.interp(new, old, x)
    whole = np.round(np.clip(x, -1, 1) * 32700).astype(int)
    sides = [whole[:, 0], whole[:, 1]] if whole.ndim == 2 else [whole]
    with open(os.path.join(OUT, name + ".snd"), "wb") as f:
        f.write(b"CSND" + struct.pack("<III", rate, len(sides), len(sides[0])))
        for side in sides:
            f.write(pack(side))
