"""What is left of a small ship when there is no ship left. Each is about a metre across, and the game makes them the size that it wants.

ShardA    a piece of the skin with its ribs still on it
ShardB    part of a frame, with pipes hanging out of it
ShardC    a lump of engine
"""
import numpy as np
from shipkit import Paint, Ship, V, spin

SKIN = [Paint(c, 0.35, 0.55, vary=0.08) for c in ("8d9290", "6c7272", "565c5d")]
BURNT = [Paint(c, 0.6, 0.75, vary=0.10) for c in ("2b2a29", "3a3633", "1f1f20")]
STRIPE = Paint("b4501c", 0.2, 0.6, vary=0.06)
HOT = Paint("ff6a1e", 0.0, 0.6, glow=0.35)


def skin():
    s = Ship(5, tile=3.0)
    rng = np.random.default_rng(21)
    # A bent sheet, torn along every edge
    n = 9
    top = [[None] * (n + 1) for _ in range(n + 1)]
    for i in range(n + 1):
        for j in range(n + 1):
            x, y = i / n * 2 - 1, j / n * 1.3 - 0.65
            torn = 1 - 0.28 * rng.random() * (i in (0, n) or j in (0, n))
            top[i][j] = V(x * torn, y * torn, 0.30 * x * x - 0.18 * y + 0.10 * np.sin(4 * x + 2 * y))
    for i in range(n):
        for j in range(n):
            if rng.random() < 0.10:
                continue
            q = [top[i][j], top[i + 1][j], top[i + 1][j + 1], top[i][j + 1]]
            edge = i in (0, n - 1) or j in (0, n - 1)
            s.quad(*q, BURNT[rng.integers(3)] if edge else STRIPE if j == 5 else SKIN[rng.integers(2)], out=V(0, 0, 1))
            s.quad(*[p - V(0, 0, 0.035) for p in q], BURNT[rng.integers(3)], out=V(0, 0, -1))
    for x in (-0.55, 0.0, 0.5):
        s.tube([V(x, -0.6, 0.30 * x * x + 0.04), V(x, 0.0, 0.30 * x * x - 0.10), V(x + 0.05, 0.72, 0.30 * x * x - 0.24)], 0.045, BURNT[1], sides=6)
    s.tube([V(0.95, -0.5, 0.25), V(0.98, 0.1, 0.18)], 0.02, HOT, sides=5)
    return s


def frame():
    s = Ship(6, tile=3.0)
    rng = np.random.default_rng(22)
    for side in (-1, 1):
        s.tube([V(-1, side * 0.28, 0), V(-0.2, side * 0.34, 0.06), V(0.8 + 0.2 * side, side * 0.25, -0.10)], 0.055, BURNT[1], sides=7)
    for x in np.linspace(-0.85, 0.7, 6):
        s.block(V(x, 0, 0.02), (0.05, 0.32, 0.07), SKIN[2], spin((1, 0.2, 0), rng.uniform(-25, 25)))
    s.block(V(-0.35, 0.05, 0.16), (0.24, 0.18, 0.13), SKIN[1], spin((0.3, 1, 0), 14), taper=(0.8, 0.7))
    for _ in range(5):
        a = V(rng.uniform(-0.8, 0.6), rng.uniform(-0.2, 0.2), 0.05)
        s.tube([a, a + V(0.1, rng.uniform(-0.3, 0.3), -0.3), a + V(rng.uniform(0.1, 0.4), rng.uniform(-0.5, 0.5), -0.55)], 0.022, BURNT[2], sides=5)
    s.block(V(0.82, 0.1, -0.02), (0.05, 0.05, 0.05), HOT, spin((1, 1, 0), 30))
    return s


def engine():
    s = Ship(7, tile=3.0)
    s.turned((0, 0, 0), (1, 0, 0), [(-0.8, 0.36), (-0.7, 0.44), (-0.1, 0.40), (0.3, 0.46), (0.62, 0.33), (0.62, 0.20), (0.1, 0.16)], [BURNT[0], SKIN[2], BURNT[1], SKIN[1], BURNT[2], HOT], sides=18)
    s.turned((0, 0, 0), (-1, 0, 0), [(0.8, 0.36), (0.8, 0.01)], BURNT[2], sides=18)
    rng = np.random.default_rng(23)
    for _ in range(6):
        a = rng.uniform(0, 2 * np.pi)
        s.tube([V(-0.6, np.cos(a) * 0.45, np.sin(a) * 0.45), V(0.1, np.cos(a) * 0.52, np.sin(a) * 0.52), V(0.5 + 0.3 * rng.random(), np.cos(a + 0.5) * 0.62, np.sin(a + 0.5) * 0.62)], 0.032, BURNT[1], sides=5)
    s.block(V(-0.2, 0.55, 0.1), (0.35, 0.16, 0.03), SKIN[0], spin((1, 0.4, 0), 40), taper=(0.6, 0.5))
    return s


ALL = {"ShardA": lambda: skin().save("ShardA", reach=1, rays=40), "ShardB": lambda: frame().save("ShardB", reach=1, rays=40), "ShardC": lambda: engine().save("ShardC", reach=1, rays=40)}
