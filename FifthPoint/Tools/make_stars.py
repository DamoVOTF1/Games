"""Makes the lists of real stars in Content/Stars, from the HYG catalogue and the Open Exoplanet Catalogue.

    python Tools/make_stars.py hygdata_v41.csv open_exoplanet_catalogue.txt

Systems.csv  every system in the catalogue within 50 light years of the Sun, for the star map. Light years, in the plane of the
          galaxy: x towards the middle of the galaxy, y the way it turns, z towards its north
Links.csv which systems can be crossed between. A ship crosses from one Lagrange point to another, so a system needs two heavy things
          going round each other: two stars, or a star and a giant planet. And it needs a line of sight: no crossing is longer than
          RANGE, or passes within CLEAR of any other star. Of those that are left, the shortest are kept: enough to join
          everything up, then up to FEW for most systems, and more than that, but never more than MANY, for the ones that can see the most others
Sky.csv   every star bright enough to see from the Sun without a telescope, for the sky: which way, how bright, and its colour

The catalogue is HYG 4.1 by David Nash (https://github.com/astronexus/HYG-Database), CC BY-SA 4.0. So are these files.
Giant planets are from the Open Exoplanet Catalogue (https://github.com/OpenExoplanetCatalogue/oec_tables), MIT, and from LATER below.
"""
import csv
import os
import re
import sys

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Stars")
LIGHT_YEARS = 3.261564       # in a parsec
REACH = 50.0
TOGETHER = 0.35              # closer than this is one system: enough to keep Proxima with Alpha Centauri
RANGE, CLEAR = 17.0, 1.0
FEW, MANY, HUBS = 3, 7, 0.13  # HUBS is how many of them can have more than FEW
GIANT = 0.15                 # Jupiters. Saturn is 0.3, and half of that still counts
# What each planet goes round is matched by where it is in the sky. These were found after the catalogue was last changed.
LATER = [("Epsilon Indi Ab", "Eps", "Ind"), ("Epsilon Eridani b", "Eps", "Eri")]
# From the Earth's axis and equinox of 2000 to the galaxy's plane
GALAXY = np.array([[-0.0548755604, -0.8734370902, -0.4838350155], [0.4941094279, -0.4448296300, 0.7469822445], [-0.8676661490, -0.1980763734, 0.4559837762]])
GREEK = dict(zip("Alp Bet Gam Del Eps Zet Eta The Iot Kap Lam Mu Nu Xi Omi Pi Rho Sig Tau Ups Phi Chi Psi Ome".split(),
                 "Alpha Beta Gamma Delta Epsilon Zeta Eta Theta Iota Kappa Lambda Mu Nu Xi Omicron Pi Rho Sigma Tau Upsilon Phi Chi Psi Omega".split()))
OF = dict(a.split(":") for a in """And:Andromedae|Ant:Antliae|Aps:Apodis|Aqr:Aquarii|Aql:Aquilae|Ara:Arae|Ari:Arietis|Aur:Aurigae|Boo:Bootis|Cae:Caeli|Cam:Camelopardalis|Cnc:Cancri|CVn:Canum Venaticorum|CMa:Canis Majoris|CMi:Canis Minoris|Cap:Capricorni|Car:Carinae|Cas:Cassiopeiae|Cen:Centauri|Cep:Cephei|Cet:Ceti|Cha:Chamaeleontis|Cir:Circini|Col:Columbae|Com:Comae Berenices|CrA:Coronae Australis|CrB:Coronae Borealis|Crv:Corvi|Crt:Crateris|Cru:Crucis|Cyg:Cygni|Del:Delphini|Dor:Doradus|Dra:Draconis|Equ:Equulei|Eri:Eridani|For:Fornacis|Gem:Geminorum|Gru:Gruis|Her:Herculis|Hor:Horologii|Hya:Hydrae|Hyi:Hydri|Ind:Indi|Lac:Lacertae|Leo:Leonis|LMi:Leonis Minoris|Lep:Leporis|Lib:Librae|Lup:Lupi|Lyn:Lyncis|Lyr:Lyrae|Men:Mensae|Mic:Microscopii|Mon:Monocerotis|Mus:Muscae|Nor:Normae|Oct:Octantis|Oph:Ophiuchi|Ori:Orionis|Pav:Pavonis|Peg:Pegasi|Per:Persei|Phe:Phoenicis|Pic:Pictoris|Psc:Piscium|PsA:Piscis Austrini|Pup:Puppis|Pyx:Pyxidis|Ret:Reticuli|Sge:Sagittae|Sgr:Sagittarii|Sco:Scorpii|Scl:Sculptoris|Sct:Scuti|Ser:Serpentis|Sex:Sextantis|Tau:Tauri|Tel:Telescopii|Tri:Trianguli|TrA:Trianguli Australis|Tuc:Tucanae|UMa:Ursae Majoris|UMi:Ursae Minoris|Vel:Velorum|Vir:Virginis|Vol:Volantis|Vul:Vulpeculae""".split("|"))


def name(s):
    """What people call it: its own name, or its letter, or its number in a list."""
    if s["proper"]:
        return s["proper"]
    if s["bayer"] and s["con"] in OF:
        letter, _, which = s["bayer"].partition("-")
        return (GREEK.get(letter, letter) + (" " + which if which else "") + " " + OF[s["con"]])
    if s["flam"] and s["con"] in OF:
        return s["flam"] + " " + OF[s["con"]]
    if s["gl"]:
        return re.sub(r"\s+", " ", re.sub(r"^(Gl|GJ|NN|Wo)\s*", lambda m: {"Gl": "Gliese ", "GJ": "GJ ", "NN": "NN ", "Wo": "Wo "}[m.group(1)], s["gl"])).strip()
    return "HD " + s["hd"] if s["hd"] else "HIP " + s["hip"]




def angle(text, hours):
    a = [float(x) for x in text.replace("+", "").replace("-", "").split()]
    v = sum(x / 60 ** k for k, x in enumerate(a)) * (15 if hours else 1)
    return -v if text.startswith("-") else v


def giants(path):
    """Name, which way in the sky and how far off, for every giant planet that is known."""
    out = []
    for p in csv.DictReader(open(path, encoding="utf-8")):
        try:
            mass, far = float(p["mass"]), float(p["system_distance"]) * LIGHT_YEARS
            ra, dec = np.radians(angle(p["system_rightascension"], True)), np.radians(angle(p["system_declination"], False))
        except (ValueError, KeyError):
            continue
        # Thirteen Jupiters is a brown dwarf, which will do as a second star, so there is no upper limit
        if mass >= GIANT and far < REACH * 1.15 and "Controversial" not in p["list"] and "Retracted" not in p["list"]:
            out.append((p["name"], mass, GALAXY @ np.array([np.cos(dec) * np.cos(ra), np.cos(dec) * np.sin(ra), np.sin(dec)]), far))
    return out


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    HYG = "; Stars: HYG 4.1 by David Nash, CC BY-SA 4.0. "
    near, seen = [], []
    for s in csv.DictReader(open(sys.argv[1], encoding="utf-8")):
        far, mag = float(s["dist"]), float(s["mag"])
        ci = float(s["ci"]) if s["ci"] else None
        at = GALAXY @ np.array([float(s[k]) for k in "xyz"])
        if far * LIGHT_YEARS <= REACH:
            kind = s["spect"].strip().replace(",", " ")
            if ci is None:
                first = (kind.upper().lstrip("SD") or "M")[0]
                ci = dict(O=-0.3, B=-0.15, A=0.1, F=0.42, G=0.66, K=1.05, M=1.55, D=0.15, L=2.0, T=2.0).get(first, 1.4)
            near.append(dict(far=far * LIGHT_YEARS, name=name(s).replace(",", " "), at=at * LIGHT_YEARS, bright=float(s["absmag"]), ci=ci, kind=kind, own=bool(s["proper"]), first=s["comp_primary"], id=s["id"], bayer=s["bayer"], con=s["con"]))
        if mag <= 6.6 and s["proper"] != "Sol":
            seen.append((mag, *(at / max(np.linalg.norm(at), 1e-9)), ci if ci is not None else 0.6))
    seen.sort()
    with open(os.path.join(OUT, "Sky.csv"), "w", encoding="utf-8", newline="\n") as f:
        f.write(HYG + "Made by Tools/make_stars.py\n; magnitude, x, y, z, colour index\n")
        for a in seen:
            f.write("%.2f,%.5f,%.5f,%.5f,%.2f\n" % a)

    # ---- Stars that belong together
    root = list(range(len(near)))

    def top(i):
        while root[i] != i:
            i = root[i]
        return i
    where = {s["id"]: i for i, s in enumerate(near)}
    for i, s in enumerate(near):
        if s["first"] in where:
            root[top(i)] = top(where[s["first"]])
        for j in range(i):
            # Along the line of sight a distance is only known to a few parts in a hundred, so that counts for less than across it
            d = s["at"] - near[j]["at"]
            way = s["at"] / max(s["far"], 1e-9)
            along = abs(d @ way)
            across = np.linalg.norm(d - way * (d @ way))
            if s["far"] > 1 and near[j]["far"] > 1 and across < 0.05 and along < 0.04 * s["far"] or np.linalg.norm(d) < TOGETHER:
                root[top(i)] = top(j)
    groups = {}
    for i, s in enumerate(near):
        groups.setdefault(top(i), []).append(s)
    planets = giants(sys.argv[2])
    systems = []
    for g in groups.values():
        g.sort(key=lambda s: (s["bright"], s["name"]))
        # The same star, listed twice under two names
        g = [s for k, s in enumerate(g) if k == 0 or s["name"][-1] in "BCD" or s["own"] or not any(abs(s["bright"] - t["bright"]) < 0.35 and abs(s["ci"] - t["ci"]) < 0.12 and s["name"][:-1] != t["name"][:-1] for t in g[:k])]
        main = g[0]
        words = " ".join(dict.fromkeys(s["name"] for s in g))
        title = "Alpha Centauri" if "Rigil Kentaurus" in words else main["name"]
        title = re.sub(r"(?<=\d)[AB]$| A$", "", title)
        found = [p for p in planets if any(np.linalg.norm(p[2] - s["at"] / max(np.linalg.norm(s["at"]), 1e-9)) < 0.002 and abs(p[3] - s["far"]) < 0.12 * s["far"] + 0.5 for s in g)]
        found = [max(found, key=lambda p: p[1])[0]] if found else [n for n, b, c in LATER if any(s["bayer"].startswith(b) and s["con"] == c for s in g)]
        kind, what = ("Two stars", title + " A and B") if len(g) > 1 else ("Star and giant", found[0]) if found else ("None", "")
        if title == "Alpha Centauri":
            what = "Rigil Kentaurus and Toliman"
        if main["name"] == "Sol":
            kind, what = "Star and giant", "Saturn"
        systems.append(dict(name=title, at=main["at"], far=main["far"], bright=main["bright"], ci=main["ci"], kind=main["kind"], stars=len(g), gate=kind, what=what, own=main["own"] or len(g) > 1 and any(s["own"] for s in g)))
    systems.sort(key=lambda s: s["far"])

    # ---- What can be crossed between
    at = np.array([s["at"] for s in systems])
    gates = [i for i, s in enumerate(systems) if s["gate"] != "None"]
    links = []
    for n, i in enumerate(gates):
        for j in gates[n + 1:]:
            line = at[j] - at[i]
            long = np.linalg.norm(line)
            if long > RANGE:
                continue
            t = np.clip((at - at[i]) @ line / long ** 2, 0, 1)
            off = np.linalg.norm(at - at[i] - t[:, None] * line, axis=1)
            off[[i, j]] = 1e9
            if off.min() > CLEAR:
                links.append((i, j, long))
    # ---- And which of those are used
    links.sort(key=lambda a: a[2])
    view = np.bincount([x for a in links for x in a[:2]], minlength=len(systems))
    order = sorted(gates[1:], key=lambda i: (-view[i], systems[i]["far"]))[:round(HUBS * len(gates))]
    most = {i: FEW for i in gates} | {i: MANY - (MANY - FEW) * k // len(order) for k, i in enumerate(order)} | {0: MANY}
    busy = {i for i in gates if most[i] > FEW}
    count, root, kept = np.zeros(len(systems), int), list(range(len(systems))), []
    for a in links:
        if top(a[0]) != top(a[1]) and max(count[a[0]], count[a[1]]) < MANY:
            root[top(a[0])] = top(a[1])
            kept.append(a)
            count[list(a[:2])] += 1
    for a in links:
        if a not in kept and all(count[i] < most[i] for i in a[:2]) and a[2] < (RANGE if set(a[:2]) & busy else 0.62 * RANGE):
            kept.append(a)
            count[list(a[:2])] += 1
    links = sorted(kept)
    # How many crossings from Sol
    jumps, todo = {0: 0}, [0]
    for i in todo:
        for a, b, _ in links:
            for p, q in ((a, b), (b, a)):
                if p == i and q not in jumps:
                    jumps[q] = jumps[i] + 1
                    todo.append(q)
    with open(os.path.join(OUT, "Systems.csv"), "w", encoding="utf-8", newline="\n") as f:
        f.write(HYG + "Planets: Open Exoplanet Catalogue, MIT. Made by Tools/make_stars.py\n; name, x, y, z, light years, absolute magnitude, colour index, spectrum, how many stars, whether anybody calls it by name, what makes its Lagrange point, between what, crossings from Sol\n")
        for i, s in enumerate(systems):
            f.write("%s,%.3f,%.3f,%.3f,%.2f,%.2f,%.2f,%s,%d,%d,%s,%s,%d\n" % (s["name"], *s["at"], s["far"], s["bright"], s["ci"], s["kind"], s["stars"], s["own"], s["gate"], s["what"], jumps.get(i, -1)))
    with open(os.path.join(OUT, "Links.csv"), "w", encoding="utf-8", newline="\n") as f:
        f.write("; from, to (counting systems from 0), light years. Made by Tools/make_stars.py\n")
        for a in links:
            f.write("%d,%d,%.2f\n" % a)
    degree = np.bincount([x for a in links for x in a[:2]], minlength=len(systems))[gates]
    print(len(near), "stars in", len(systems), "systems,", len(seen), "in the sky")
    print(len(gates), "with a Lagrange point,", sum(systems[i]["gate"] == "Star and giant" for i in gates), "of them from a giant planet;", len(links), "links,", len(jumps), "reached from Sol, at most", max(jumps.values()), "away;", "links each:", dict(enumerate(np.bincount(degree).tolist())))
    print("From Sol:", [(systems[b if a == 0 else a]["name"], round(d, 1)) for a, b, d in links if 0 in (a, b)])
    print([(s["name"], s["what"], jumps.get(i)) for i, s in enumerate(systems) if s["gate"] == "Star and giant"])
    print([(s["name"], s["what"], s["stars"], jumps.get(i)) for i, s in enumerate(systems) if s["gate"] == "Two stars"][:45])
