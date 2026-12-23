"""Import d'une carte Azgaar's Fantasy Map Generator dans le moteur.

Entrée : l'export JSON complet d'Azgaar (Tools > Export > JSON « Full »).
Sortie (dossier de carte, par ex. assets/maps/tivia) :

  terrain.bin        grilles régulières lues par le moteur (voir FORMAT)
  map.json           métadonnées : taille, biomes, lacs, rivières, routes
  places.seed.json   tous les lieux d'Azgaar (villes, lieux remarquables)
  places.json        lieux retenus pour le jeu, modifiable à la main ; créé
                     seulement s'il n'existe pas (jamais écrasé)
  preview_*.png      aperçus pour comparer avec la carte d'Azgaar

Azgaar découpe la carte en cellules (polygones d'environ 170 m pour Tivia).
Le script les « peint » dans des grilles régulières (8 m par case par défaut),
lisse les hauteurs et la côte, et convertit les coordonnées : le moteur
travaille en mètres, x vers l'est, z vers le sud, origine au centre de la
carte. Tout le détail plus fin (collines, falaises, bord des biomes) est
ajouté par le moteur.

Dépendances : numpy, Pillow.

Usage :
  python tools/azgaar_import.py "map/Tivia Full 2026-11-27-16-32.json" assets/maps/tivia
puis, pour le royaume et la foi de chaque lieu (codex, rumeurs) :
  python tools/place_realms.py "map/Tivia Full 2026-11-27-16-32.json" assets/maps/tivia

FORMAT de terrain.bin (petit-boutiste) :
  char[4]  "GMAP"
  uint32   version (2 ; la version 1 n'a pas la table des lacs)
  uint32   largeur, hauteur (cases)
  float32  taille d'une case (m)
  float32  x, z du coin nord-ouest de la grille (m)
  uint16[largeur * hauteur]  hauteur Azgaar x 600 (0..60000 = 0..100 ;
                              la terre commence à 20)
  uint8[largeur * hauteur]   eau : 0 terre, 1 océan, 2 + k lac n° k (map.json)
  uint8[largeur * hauteur]   biome (numéro Azgaar, voir map.json)
  uint32   nombre de lacs, puis float32 par lac : niveau de sa surface
           (hauteur Azgaar, 20 = niveau de la mer), dans l'ordre des lacs
  Les cases sont rangées ligne par ligne, du nord au sud, d'ouest en est.

FORMAT de routes.bin (petit-boutiste) : grandes routes et chemins
  char[4]  "GRTE"
  uint32   version (1), nombre de routes
  puis par route : uint32 sorte (1 grande route, 2 chemin), uint32 nombre
  de points, float32 x, z de chaque point (m, mêmes coordonnées que la grille)

FORMAT de rivers.bin (petit-boutiste) : rivières, de la source à l'embouchure
  char[4]  "GRIV"
  uint32   version (1), nombre de rivières
  puis par rivière : float32 largeur à la source et à l'embouchure (unités
  de dessin d'Azgaar, converties par le moteur), uint32 nombre de points,
  float32 x, z de chaque point (centres des cellules traversées, m)
"""

import argparse
import json
import math
import os
import struct
import sys
import time

import numpy as np
from PIL import Image, ImageDraw

LAND_HEIGHT = 20          # Azgaar : la terre commence à 20
HEIGHT_FACTOR = 600       # hauteur stockée = h x 600 (uint16)


def box_blur(a, radius):
    """Flou boîte séparable (sommes cumulées), bords recopiés."""
    if radius < 1:
        return a
    out = a
    for axis in (0, 1):
        pad = [(0, 0), (0, 0)]
        pad[axis] = (radius + 1, radius)
        p = np.pad(out, pad, mode="edge")
        c = np.cumsum(p, axis=axis, dtype=np.float64)
        n = 2 * radius + 1
        if axis == 0:
            out = (c[n:, :] - c[:-n, :]) / n
        else:
            out = (c[:, n:] - c[:, :-n]) / n
    return out.astype(np.float32)


def gaussian(a, sigma_cells):
    """Approximation d'un flou gaussien : trois flous boîte."""
    r = max(int(round(sigma_cells)), 0)
    for _ in range(3):
        a = box_blur(a, r)
    return a


def close_cut_land(water, height, biome, seed=2026):
    """Terre coupée par le bord de la carte d'Azgaar (Tivia : la péninsule de
    Leigh touche le bord sud) : la grille est prolongée au-delà de ce bord et
    chaque tronçon de terre qui le touche s'y referme en pointe arrondie
    (demi-ellipse un peu irrégulière), suivie de mer. Sans cela, le monde
    s'arrêterait net sur une ligne droite.

    Renvoie les grilles agrandies et le nombre de cases ajoutées de chaque
    côté ({"top", "bottom", "left", "right"})."""
    rng = np.random.default_rng(seed)
    added = {}
    # Chaque côté est ramené en bas par rotation, prolongé, puis remis en place.
    for side, k in (("bottom", 0), ("top", 2), ("left", 1), ("right", 3)):
        w_, h_, b_ = np.rot90(water, k), np.rot90(height, k), np.rot90(biome, k)
        edge_land = w_[-1] == 0
        added[side] = 0
        if not edge_land.any():
            continue
        n = w_.shape[1]
        # Tronçons de terre consécutifs sur la dernière ligne : centre, demi-largeur, profondeur de la pointe.
        idx = np.flatnonzero(edge_land)
        cut = np.flatnonzero(np.diff(idx) > 1)
        starts, ends = np.r_[idx[0], idx[cut + 1]], np.r_[idx[cut], idx[-1]]
        x = np.arange(n, dtype=np.float32)
        ctrl = rng.uniform(-1.0, 1.0, n // 24 + 3)
        wobble = gaussian(np.interp(x / 24.0, np.arange(len(ctrl)), ctrl)[None, :].astype(np.float32), 6)[0]
        cap = np.zeros(n, dtype=np.float32)   # profondeur de terre par colonne (cases)
        for a, e in zip(starts, ends):
            c, r = 0.5 * (a + e), 0.5 * (e - a + 1) + 0.5
            depth = float(np.clip(0.75 * r, 4.0, 80.0))
            t = np.clip(1.0 - ((x - c) / r) ** 2, 0.0, 1.0)
            cap = np.maximum(cap, depth * np.sqrt(t) * (1.0 + 0.3 * wobble))
        rows = int(math.ceil(cap.max())) + 32   # puis ~250 m de mer
        d = np.arange(1, rows + 1, dtype=np.float32)[:, None]   # distance au bord (cases)
        land = d < cap[None, :]
        # Hauteur : celle du bord, qui descend jusqu'à la côte de la pointe ;
        # la mer s'approfondit en s'éloignant.
        edge_h = h_[-1].astype(np.float32)
        frac = np.clip(d / np.maximum(cap[None, :], 1e-3), 0.0, 1.0)
        top = np.maximum(edge_h, LAND_HEIGHT + 0.05)[None, :]
        land_h = LAND_HEIGHT + 0.05 + (top - LAND_HEIGHT - 0.05) * (1.0 - frac ** 1.5)
        # Fond de la mer au bord : celui des colonnes d'eau voisines, lissé
        # (sinon des bandes verticales prolongent chaque colonne).
        sea_mask = (~edge_land).astype(np.float32)[None, :]
        num = gaussian(np.where(edge_land, 0.0, edge_h)[None, :].astype(np.float32), 24)[0]
        den = gaussian(sea_mask, 24)[0]
        shore = np.where(den > 1e-3, num / np.maximum(den, 1e-3), LAND_HEIGHT - 2.0)
        shore = np.minimum(shore, LAND_HEIGHT - 0.05)[None, :]
        sea_h = shore - np.minimum(np.maximum(d - cap[None, :], 0.0) * 0.15, 6.0)
        new_w = np.where(land, 0, 1).astype(np.uint8)
        new_h = np.where(land, land_h, sea_h).astype(height.dtype)
        new_b = np.where(land, b_[-1][None, :], 0).astype(np.uint8)
        water = np.ascontiguousarray(np.rot90(np.vstack([w_, new_w]), -k))
        height = np.ascontiguousarray(np.rot90(np.vstack([h_, new_h]), -k))
        biome = np.ascontiguousarray(np.rot90(np.vstack([b_, new_b]), -k))
        added[side] = rows
    return water, height, biome, added


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("input", help="export JSON complet d'Azgaar")
    parser.add_argument("output", help="dossier de sortie (ex. assets/maps/tivia)")
    parser.add_argument("--cell", type=float, default=8.0, help="taille d'une case de grille (m), défaut 8")
    parser.add_argument("--smooth", type=float, default=0.45,
                        help="lissage des hauteurs, en fraction de cellule Azgaar (défaut 0,45)")
    parser.add_argument("--coast-smooth", type=float, default=0.25,
                        help="lissage de la côte et des lacs, en fraction de cellule (défaut 0,25)")
    args = parser.parse_args()
    start = time.time()

    with open(args.input, encoding="utf-8") as f:
        data = json.load(f)
    info = data["info"]
    pack = data["pack"]
    meters_per_px = data["settings"]["distanceScale"] * 1000.0   # km/px -> m/px
    width_px, height_px = info["width"], info["height"]
    width_m, height_m = width_px * meters_per_px, height_px * meters_per_px
    origin_x, origin_z = -width_m / 2.0, -height_m / 2.0
    cell = args.cell
    gw = int(math.ceil(width_m / cell))
    gh = int(math.ceil(height_m / cell))
    px_to_grid = meters_per_px / cell

    def to_world(x, y):
        return round(x * meters_per_px + origin_x, 2), round(y * meters_per_px + origin_z, 2)

    cells = pack["cells"]
    vertices = pack["vertices"]
    features = pack["features"]
    land_cells = sum(1 for c in cells if c["h"] >= LAND_HEIGHT)
    cell_size_m = math.sqrt(width_m * height_m / len(cells))
    print("%s : %.1f x %.1f km, %d cellules (%d de terre, ~%.0f m), grille %d x %d de %.0f m"
          % (info.get("mapName", "?"), width_m / 1000, height_m / 1000, len(cells), land_cells,
             cell_size_m, gw, gh, cell))

    # 1. Numéro de cellule de chaque case : chaque polygone est peint avec
    #    son numéro + 1 (0 = hors carte).
    ids_img = Image.new("I", (gw, gh), 0)
    draw = ImageDraw.Draw(ids_img)
    for c in cells:
        poly = [(vertices[v]["p"][0] * px_to_grid, vertices[v]["p"][1] * px_to_grid) for v in c["v"]]
        if len(poly) >= 3:
            draw.polygon(poly, fill=c["i"] + 1)
    ids = np.array(ids_img, dtype=np.int64) - 1
    missing = ids < 0
    if missing.any():
        # Cases non couvertes (pleine mer, absente de l'export) : cellule 0,
        # de l'océan sur Tivia.
        ids[missing] = 0
    print("  polygones peints (%.1f s)" % (time.time() - start))

    cell_h = np.array([c["h"] for c in cells], dtype=np.float32)
    cell_biome = np.array([c.get("biome", 0) for c in cells], dtype=np.uint8)
    cell_feature = np.array([c.get("f", 0) for c in cells], dtype=np.int64)

    # 2. Eau : océan et lacs. Chaque catégorie (terre, océan, chaque lac) est
    #    lissée à part, puis chaque case prend la plus forte : côte et rives
    #    arrondies, sans perdre les petites îles.
    lakes = []
    feature_to_water = {}
    for feat in features:
        if not isinstance(feat, dict):
            continue
        if feat.get("type") == "ocean":
            feature_to_water[feat["i"]] = 1
        elif feat.get("type") == "lake":
            feature_to_water[feat["i"]] = 2 + len(lakes)
            lakes.append({"index": len(lakes), "name": feat.get("name", ""), "group": feat.get("group", ""),
                          "surface": float(feat.get("height", 20)), "cells": int(feat.get("cells", 0))})
    if len(lakes) > 253:
        sys.exit("trop de lacs (%d)" % len(lakes))
    cell_water = np.array([0 if c["h"] >= LAND_HEIGHT else feature_to_water.get(c.get("f", 0), 1)
                           for c in cells], dtype=np.uint8)
    raw_water = cell_water[ids]
    sigma_coast = args.coast_smooth * cell_size_m / cell
    best = gaussian((raw_water == 0).astype(np.float32), sigma_coast)
    water = np.zeros((gh, gw), dtype=np.uint8)
    for wid in sorted(set(int(v) for v in np.unique(raw_water)) - {0}):
        score = gaussian((raw_water == wid).astype(np.float32), sigma_coast)
        take = score > best
        water[take] = wid
        best = np.maximum(best, score)
    print("  eau : %d lacs, %.1f %% de terre (%.1f s)"
          % (len(lakes), 100.0 * (water == 0).mean(), time.time() - start))

    # 3. Hauteurs : valeur de la cellule, lissée (les cellules sont des
    #    marches) ; la terre reste au-dessus de 20, l'eau en dessous. Pour le
    #    lissage, une cellule de lac compte à la hauteur de sa surface : sinon
    #    le flou tirerait les rives vers le fond du lac, sous le niveau de l'eau.
    surface_of = np.zeros(256, dtype=np.float32)
    for lake in lakes:
        surface_of[2 + lake["index"]] = lake["surface"]
    smooth_h = np.where(cell_water >= 2, np.maximum(cell_h, surface_of[cell_water]), cell_h)
    height = gaussian(smooth_h[ids], args.smooth * cell_size_m / cell)
    land = water == 0
    height = np.where(land, np.maximum(height, LAND_HEIGHT + 0.05), np.minimum(height, LAND_HEIGHT - 0.05))
    height = np.clip(height, 0.0, 100.0)

    # 4. Biomes : celui de la cellule (le moteur adoucit les frontières).
    biome = cell_biome[ids]
    biome[~land] = 0

    # 4b. Terre coupée par le bord de la carte : refermée au-delà (la grille
    #     grandit de ce côté ; les coordonnées du monde ne changent pas).
    water, height, biome, added = close_cut_land(water, height, biome)
    side_names = {"top": "nord", "bottom": "sud", "left": "ouest", "right": "est"}
    for side, rows in added.items():
        if rows:
            print("  bord %s : terre coupée, refermée en pointe (+%.0f m de grille)" % (side_names[side], rows * cell))
    grid_x0, grid_z0 = origin_x - added["left"] * cell, origin_z - added["top"] * cell
    gh, gw = water.shape
    land = water == 0
    height_u16 = np.round(height * HEIGHT_FACTOR).astype(np.uint16)

    os.makedirs(args.output, exist_ok=True)
    with open(os.path.join(args.output, "terrain.bin"), "wb") as f:
        f.write(b"GMAP")
        f.write(struct.pack("<IIIfff", 2, gw, gh, cell, grid_x0, grid_z0))
        f.write(height_u16.astype("<u2").tobytes())
        f.write(water.tobytes())
        f.write(biome.tobytes())
        f.write(struct.pack("<I", len(lakes)))
        f.write(np.array([lake["surface"] for lake in lakes], dtype="<f4").tobytes())

    # 5. Métadonnées : biomes, lacs, rivières, routes (polylignes en mètres).
    def cell_point(i):
        return list(to_world(*cells[i]["p"]))

    rivers = []
    for r in pack.get("rivers", []):
        if not isinstance(r, dict) or not r.get("cells"):
            continue
        pts = [cell_point(i) for i in r["cells"] if 0 <= i < len(cells)]
        if len(pts) >= 2:
            # Largeur : valeur brute d'Azgaar (unités de dessin, pas des
            # mètres) ; le moteur choisira la largeur réelle des rivières.
            rivers.append({"name": r.get("name", ""), "type": r.get("type", ""),
                           "azgaarWidth": r.get("width", 0), "azgaarSourceWidth": r.get("sourceWidth", 0),
                           "points": pts})
    routes = []
    for r in pack.get("routes", []):
        pts = r.get("points") or []
        if isinstance(pts, str):
            pts = json.loads(pts)
        pts = [list(to_world(p[0], p[1])) for p in pts]
        if len(pts) >= 2:
            routes.append({"name": r.get("name", ""), "group": r.get("group", ""), "points": pts})
    biomes = [{"id": b["i"], "name": b["name"], "color": b["color"]} for b in pack["biomes"]]
    meta = {
        "name": info.get("mapName", ""),
        "source": os.path.basename(args.input),
        "widthMeters": round(width_m, 1), "heightMeters": round(height_m, 1),
        "cell": cell, "grid": [gw, gh], "origin": [round(grid_x0, 2), round(grid_z0, 2)],
        "landHeight": LAND_HEIGHT, "heightFactor": HEIGHT_FACTOR,
        "biomes": biomes, "lakes": lakes, "rivers": rivers, "routes": routes,
    }
    with open(os.path.join(args.output, "map.json"), "w", encoding="utf-8") as f:
        json.dump(meta, f, ensure_ascii=False, separators=(",", ":"))

    # Routes pour le moteur (routes.bin) : grandes routes et chemins (les
    # routes maritimes restent dans map.json). Format décrit en tête.
    kinds = {"roads": 1, "trails": 2}
    land_routes = [r for r in routes if r["group"] in kinds]
    with open(os.path.join(args.output, "routes.bin"), "wb") as f:
        f.write(b"GRTE")
        f.write(struct.pack("<II", 1, len(land_routes)))
        for r in land_routes:
            f.write(struct.pack("<II", kinds[r["group"]], len(r["points"])))
            f.write(np.array(r["points"], dtype="<f4").tobytes())

    # Rivières pour le moteur (rivers.bin) : de la source à l'embouchure.
    with open(os.path.join(args.output, "rivers.bin"), "wb") as f:
        f.write(b"GRIV")
        f.write(struct.pack("<II", 1, len(rivers)))
        for r in rivers:
            f.write(struct.pack("<ffI", float(r["azgaarSourceWidth"] or 0), float(r["azgaarWidth"] or 0),
                                len(r["points"])))
            f.write(np.array(r["points"], dtype="<f4").tobytes())

    # 6. Lieux. Tous dans places.seed.json ; places.json (modifiable) reçoit
    #    les capitales, villes, forts et lieux remarquables, s'il n'existe pas.
    places = []
    for b in pack.get("burgs", []):
        if not isinstance(b, dict) or not b.get("name") or b.get("removed"):
            continue
        x, z = to_world(b["x"], b["y"])
        places.append({"name": b["name"], "kind": b.get("group", "town"), "x": x, "z": z,
                       "population": round(b.get("population", 0) * 1000), "port": bool(b.get("port")),
                       "walls": bool(b.get("walls")), "type": b.get("type", ""),
                       "active": b.get("group") in ("capital", "city", "fort")})
    for m in pack.get("markers", []):
        if not isinstance(m, dict):
            continue
        x, z = to_world(m["x"], m["y"])
        places.append({"name": m.get("name", ""), "kind": m.get("type", "marker"), "x": x, "z": z,
                       "note": m.get("note", ""), "active": True})

    def write_places(path, items):
        # Un lieu par ligne : facile à lire et à modifier à la main.
        with open(path, "w", encoding="utf-8") as f:
            f.write('{"version": 1, "places": [\n')
            for k, p in enumerate(items):
                f.write("  " + json.dumps(p, ensure_ascii=False) + ("," if k + 1 < len(items) else "") + "\n")
            f.write("]}\n")

    write_places(os.path.join(args.output, "places.seed.json"), places)
    places_path = os.path.join(args.output, "places.json")
    active = [dict((k, v) for k, v in p.items() if k != "active") for p in places if p["active"]]
    if os.path.exists(places_path):
        print("  places.json existe déjà : conservé (liste complète dans places.seed.json)")
    else:
        write_places(places_path, active)
        print("  places.json créé : %d lieux sur %d" % (len(active), len(places)))

    # 7. Aperçus : biomes ombrés par le relief, eau, routes, rivières, lieux.
    colors = np.zeros((256, 3), dtype=np.float32)
    for b in pack["biomes"]:
        c = b["color"].lstrip("#")
        colors[b["i"]] = [int(c[k:k + 2], 16) for k in (0, 2, 4)]
    gy, gx = np.gradient(height.astype(np.float32))
    shade = np.clip(1.0 + (gx * -0.7 + gy * -0.7) * 0.6, 0.55, 1.35)[..., None]
    rgb = colors[biome] * shade
    depth = np.clip((LAND_HEIGHT - height) / LAND_HEIGHT, 0, 1)[..., None]
    sea = np.array([70, 110, 171], dtype=np.float32) * (1.0 - 0.5 * depth)
    lake = np.array([120, 160, 220], dtype=np.float32) * np.ones_like(depth)
    rgb = np.where((water == 1)[..., None], sea, np.where((water >= 2)[..., None], lake, rgb))
    overview = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB")
    d = ImageDraw.Draw(overview)

    def grid_xy(p):
        return ((p[0] - grid_x0) / cell, (p[1] - grid_z0) / cell)

    for r in rivers:
        d.line([grid_xy(p) for p in r["points"]], fill=(60, 110, 200), width=2 if r["azgaarWidth"] > 0.15 else 1)
    for r in routes:
        if r["group"] == "searoutes":
            continue
        d.line([grid_xy(p) for p in r["points"]], fill=(110, 80, 50) if r["group"] == "roads" else (150, 120, 90),
               width=2 if r["group"] == "roads" else 1)
    for p in places:
        if not p["active"]:
            continue
        x, y = grid_xy((p["x"], p["z"]))
        big = p["kind"] in ("capital", "city", "fort")
        rad = 5 if p["kind"] == "capital" else 3
        d.ellipse([x - rad, y - rad, x + rad, y + rad], fill=(200, 40, 40) if big else (240, 200, 60),
                  outline=(0, 0, 0))
    overview.save(os.path.join(args.output, "preview_overview.png"))
    Image.fromarray((height / 100.0 * 255).astype(np.uint8), "L").save(os.path.join(args.output, "preview_height.png"))
    print("  terminé en %.1f s -> %s" % (time.time() - start, args.output))


if __name__ == "__main__":
    main()
