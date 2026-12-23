"""Icônes des objets de l'inventaire, tirées du pack « 496 pixel art icons
for medieval/fantasy RPG » de Henrique Lazarini (7Soul1), domaine public
(CC0) : https://opengameart.org/content/496-pixel-art-icons-for-medievalfantasy-rpg
(archive 496_RPG_icons.zip, 1 541 171 octets, SHA256
82167B463D20FDC2C0CB641E061503BB77816558087270E50EB66AD34CF75658).

Écrit assets/icons/items/<id>.png (34 x 34 px, id = celui de items.ini) :
une icône du pack par objet, certaines teintées (le pack n'a pas de cape
rouge, de gants bruns ni d'anneau de cuivre).

Usage :
  python tools/item_icons.py <dossier de l'archive décompressée>
"""

import os
import sys

from PIL import Image

# id de l'objet -> (fichier du pack, teinte r g b ou None)
ICONS = {
    "longsword": ("W_Sword001", None),
    "dagger": ("W_Dagger005", None),
    "axe": ("W_Axe001", None),
    "shield": ("E_Wood02", None),
    "helmet": ("C_Elm03", None),
    "hood": ("C_Elm01", None),
    "cape": ("I_Fabric", (205, 52, 44)),
    "mail": ("A_Armour02", None),
    "leather": ("A_Armour01", None),
    "gloves": ("W_Fist001", (150, 100, 62)),
    "boots": ("A_Shoes01", None),
    "amulet": ("Ac_Necklace04", None),
    "ring": ("Ac_Ring01", (214, 132, 70)),
    "potion": ("P_Red01", None),
    "bread": ("I_C_Bread", None),
    "herb": ("I_Leaf", None),
    "torch": ("I_Torch02", None),
    "map": ("I_Map", None),
    "key": ("I_Key01", None),
    "pelt": ("I_WolfFur", None),
    "bear_pelt": ("I_WolfFur", (146, 98, 60)),
    "panther_pelt": ("I_WolfFur", (232, 176, 92)),
    "silk": ("I_Fabric", (214, 214, 226)),
}


def tint(image, color):
    """Garde la luminosité de chaque pixel, remplace sa teinte par `color`
    (les contours sombres restent sombres, les reflets clairs)."""
    image = image.convert("RGBA")
    out = Image.new("RGBA", image.size)
    src, dst = image.load(), out.load()
    for y in range(image.height):
        for x in range(image.width):
            r, g, b, a = src[x, y]
            lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0
            # Un peu de contraste : ombres plus sombres, clairs vers le blanc.
            k = lum * 1.35
            rgb = [min(255, int(c * k + max(0.0, k - 1.0) * 120)) for c in color]
            dst[x, y] = (rgb[0], rgb[1], rgb[2], a)
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    source = sys.argv[1]
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = os.path.join(root, "assets", "icons", "items")
    os.makedirs(out_dir, exist_ok=True)
    for item, (name, color) in ICONS.items():
        path = os.path.join(source, name + ".png")
        if not os.path.exists(path):
            sys.exit("icône introuvable : " + path)
        image = Image.open(path).convert("RGBA")
        if color is not None:
            image = tint(image, color)
        image.save(os.path.join(out_dir, item + ".png"))
    print("%d icônes -> %s" % (len(ICONS), out_dir))


if __name__ == "__main__":
    main()
