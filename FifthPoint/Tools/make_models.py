"""Makes every ship in Content/Models. Needs numpy, Pillow and embreex, and takes a few minutes.

    python Tools/make_models.py              everything
    python Tools/make_models.py Wharthog     only the ones whose names start with Wharthog
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "models"))
import capitals
import ships
import wharthog

if __name__ == "__main__":
    for name, make in {**wharthog.ALL, **ships.ALL, **capitals.ALL}.items():
        if len(sys.argv) < 2 or name.startswith(tuple(sys.argv[1:])):
            print(make(), flush=True)
