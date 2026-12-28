"""Makes every model in Content/Models. Needs numpy, scikit-image, fast-simplification and embreex, and takes a few minutes.

    python Tools/make_models.py            everything
    python Tools/make_models.py Bike       only the ones whose names start with Bike
"""
import os
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "models"))
import bike
import scenery

ALL = {**bike.ALL, **scenery.ALL}


def make(name):
    mesh = ALL[name]().save(name)
    return "%s: %d triangles" % (name, len(mesh.f))


if __name__ == "__main__":
    wanted = [n for n in ALL if len(sys.argv) < 2 or n.startswith(tuple(sys.argv[1:]))]
    with ProcessPoolExecutor() as pool:
        for done in pool.map(make, wanted):
            print(done, flush=True)
