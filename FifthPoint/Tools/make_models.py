"""Makes every ship in Content/Models. Needs numpy, Pillow and embreex, and takes a few minutes.

    python Tools/make_models.py              everything
    python Tools/make_models.py Warthog     only the ones whose names start with Warthog
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "models"))
import capitals
import carriers
import fighters
import gear
import passage
import targets
import ships
import small
import warthog
import works
import wreck

if __name__ == "__main__":
    for name, make in {**warthog.ALL, **ships.ALL, **fighters.ALL, **gear.ALL, **capitals.ALL, **carriers.ALL, **passage.ALL, **targets.ALL, **works.ALL, **small.ALL, **wreck.ALL}.items():
        if len(sys.argv) < 2 or name.startswith(tuple(sys.argv[1:])):
            print(make(), flush=True)
