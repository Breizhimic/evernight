"""Royaume et foi de chaque lieu, d'après l'export Azgaar.

Ajoute à chaque lieu de places.json et places.seed.json les clés « realm »
(nom court du royaume d'Azgaar : Salnerland, Fiverfordia...) et « faith »
(religion de la cellule : Bolested Religion...), sans rien changer d'autre :
places.json reste modifiable à la main. Le jeu s'en sert pour le codex (un
royaume, une foi s'ajoutent quand on visite le lieu) et les rumeurs des
habitants (assets/data/lore.ini). Un lieu est retrouvé par son nom et sa
position (le plus proche de ce nom ; renommé à la main : le plus proche tout
court) ; un lieu sans royaume (terres neutres) ou sans foi n'a pas la clé.

Usage :
  python tools/place_realms.py "map/Tivia Full 2026-11-27-16-32.json" assets/maps/tivia
"""

import json
import math
import os
import sys


def main():
    source, folder = sys.argv[1], sys.argv[2]
    with open(source, encoding="utf-8") as f:
        data = json.load(f)
    pack, info = data["pack"], data["info"]
    meters_per_px = data["settings"]["distanceScale"] * 1000.0
    origin_x, origin_z = -info["width"] * meters_per_px / 2.0, -info["height"] * meters_per_px / 2.0
    cells = pack["cells"]
    states = {s["i"]: s["name"] for s in pack["states"] if isinstance(s, dict) and s.get("i", 0) > 0 and not s.get("removed")}
    faiths = {r["i"]: r["name"] for r in pack["religions"] if isinstance(r, dict) and r.get("i", 0) > 0 and not r.get("removed")}

    # Lieux d'Azgaar (villes, puis marqueurs), comme dans azgaar_import.py.
    sources = {}
    for item in pack.get("burgs", []) + pack.get("markers", []):
        if not isinstance(item, dict) or item.get("removed") or "cell" not in item:
            continue
        x = item["x"] * meters_per_px + origin_x
        z = item["y"] * meters_per_px + origin_z
        sources.setdefault(item.get("name", ""), []).append((x, z, item["cell"]))

    def describe(place):
        candidates = sources.get(place["name"]) or [c for named in sources.values() for c in named]
        x, z, cell = min(candidates, key=lambda c: math.hypot(c[0] - place["x"], c[1] - place["z"]))
        c = cells[cell]
        return states.get(c.get("state", 0)), faiths.get(c.get("religion", 0))

    for name in ("places.seed.json", "places.json"):
        path = os.path.join(folder, name)
        if not os.path.exists(path):
            continue
        with open(path, encoding="utf-8") as f:
            places = json.load(f)["places"]
        for p in places:
            p.pop("realm", None)
            p.pop("faith", None)
            realm, faith = describe(p)
            if realm:
                p["realm"] = realm
            if faith:
                p["faith"] = faith
        # Même écriture que azgaar_import.py : un lieu par ligne.
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write('{"version": 1, "places": [\n')
            for k, p in enumerate(places):
                f.write("  " + json.dumps(p, ensure_ascii=False) + ("," if k + 1 < len(places) else "") + "\n")
            f.write("]}\n")
        print("  %s : %d lieux" % (name, len(places)))


if __name__ == "__main__":
    main()
