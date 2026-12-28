"""Sculpts every model in Content/Models and draws the icons in Content/Textures.

Needs numpy, scikit-image, fast-simplification, embreex and Pillow, and takes a few minutes. It only
has to run again if you change something in Tools/models:
    python Tools/make_models.py            everything
    python Tools/make_models.py Grub       only the models whose names start with Grub
"""
import os
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "models"))
import beasts
import camp  # adds to den
import critters
import den
import folk  # adds to monsters
import magic
import icons
import monsters
import outfits
import relics
import soil
import stuff
import things
import walls
import weapons
import world
import worn


def make(job):
    kind, name = job
    if kind == "weapon":
        weapons.make(name).save("Weapon_" + name)
    elif kind == "thing":
        things.make(name).save("Item_" + name)
    elif kind == "stuff":
        stuff.make(name).save(("Weapon_" if name in stuff.WEAPONS_FOUND else "Item_") + name)
    elif kind == "beast":
        for part, (mesh, _) in beasts.build(name).items():
            mesh.save(name + "_" + part)
    elif kind == "critter":
        critters.make(name)
    elif kind == "person":
        sex, sculpt = {**outfits.HEROES, **monsters.MONSTERS}[name][:2]
        for bone, mesh in sculpt(sex).build(1.5 if name == "Golem" else 1.0).items():
            mesh.save(name + "_" + bone)
    elif kind == "worn":
        worn.make(name)
    elif kind == "bare":
        worn.make_bare(name)
    elif kind == "magic":
        magic.make(name)
    elif kind == "scenery":
        den.SCENERY[name]().save(name)
    elif kind == "world":
        world.build_all()
    elif kind == "soil":
        soil.build_all()
    elif kind == "walls":
        walls.build_all()
    elif kind == "relics":
        relics.build_all()
    elif kind == "rooms":
        relics.build_rooms()
    else:
        icons.draw_all()
    return name


if __name__ == "__main__":
    jobs = [("weapon", n) for n in weapons.WEAPONS] + [("thing", n) for n in things.THINGS] + [("stuff", n) for n in [*stuff.WEAPONS_FOUND, *stuff.STUFF]] + [("beast", n) for n in beasts.BEASTS]
    jobs += [("critter", n) for n in critters.NAMES]
    jobs += [("scenery", n) for n in den.SCENERY] + [("magic", n) for n in magic.MADE]
    jobs += [("person", n) for n in list(outfits.HEROES) + list(monsters.MONSTERS)] + [("world", "World"), ("soil", "Soil"), ("walls", "Walls"), ("relics", "Relics"), ("rooms", "Rooms"), ("icons", "Icons")]
    jobs += [("worn", n) for n in worn.NAMES] + [("bare", n) for n in outfits.HEROES]
    if len(sys.argv) > 1:
        jobs = [j for j in jobs if j[1].startswith(sys.argv[1])]
    with ProcessPoolExecutor() as pool:
        for done in pool.map(make, jobs):
            print(done, flush=True)
