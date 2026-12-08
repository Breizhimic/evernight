"""Icône d'Evernight : un croissant de lune doré sur un ciel de nuit, quelques
étoiles et une colline sombre, dans un carré aux coins arrondis.

Dessinée en 1024 px puis réduite (bords lisses), écrite en :
  assets/icons/evernight.png  (256 px : icône de la fenêtre)
  assets/icons/evernight.ico  (16 à 256 px : icône de l'exécutable)

Usage : python tools/app_icon.py
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "icons"

S = 1024                      # taille de travail
NIGHT_TOP = (14, 20, 38)      # ciel : bleu nuit en haut...
NIGHT_LOW = (34, 40, 66)      # ... un peu plus clair vers l'horizon
GOLD = (240, 216, 160)        # or pâli (celui du menu)
GOLD_EDGE = (200, 176, 120)
HILL = (8, 12, 18)


def rounded_mask(size, radius):
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=255)
    return mask


def draw_icon():
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sky = Image.new("RGBA", (S, S))
    px = sky.load()
    for y in range(S):
        t = y / (S - 1)
        c = tuple(int(NIGHT_TOP[i] + (NIGHT_LOW[i] - NIGHT_TOP[i]) * t) for i in range(3))
        for x in range(S):
            px[x, y] = c + (255,)
    d = ImageDraw.Draw(sky)

    # Halo de la lune (flou), puis le croissant : un disque d'or moins un
    # disque décalé (couleur du ciel).
    cx, cy, r = 600, 400, 250
    halo = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(halo).ellipse((cx - r - 70, cy - r - 70, cx + r + 70, cy + r + 70), fill=GOLD + (70,))
    sky.alpha_composite(halo.filter(ImageFilter.GaussianBlur(60)))
    moon = Image.new("L", (S, S), 0)
    md = ImageDraw.Draw(moon)
    md.ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    md.ellipse((cx - r + 150, cy - r - 70, cx + r + 150, cy + r - 70), fill=0)
    gold = Image.new("RGBA", (S, S), GOLD + (255,))
    sky.paste(gold, (0, 0), moon)
    # Liseré plus sombre sur le bord intérieur du croissant.
    edge = moon.filter(ImageFilter.FIND_EDGES).filter(ImageFilter.MaxFilter(5))
    sky.paste(Image.new("RGBA", (S, S), GOLD_EDGE + (255,)), (0, 0), edge)

    # Étoiles : petites croix d'or.
    for (x, y, s) in [(220, 230, 22), (330, 470, 14), (180, 560, 12), (860, 190, 16), (900, 560, 12), (430, 160, 10)]:
        d.polygon([(x, y - s), (x + s // 4, y - s // 4), (x + s, y), (x + s // 4, y + s // 4),
                   (x, y + s), (x - s // 4, y + s // 4), (x - s, y), (x - s // 4, y - s // 4)], fill=GOLD)

    # Colline au premier plan.
    d.ellipse((-260, 760, 1300, 1600), fill=HILL)
    d.ellipse((-500, 820, 560, 1500), fill=(12, 18, 26))

    img.paste(sky, (0, 0), rounded_mask(S, 180))
    # Cadre d'or fin.
    ImageDraw.Draw(img).rounded_rectangle((10, 10, S - 11, S - 11), radius=172, outline=GOLD_EDGE + (255,), width=14)
    return img


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    big = draw_icon()
    png = big.resize((256, 256), Image.LANCZOS)
    png.save(OUT / "evernight.png")
    big.resize((256, 256), Image.LANCZOS).save(
        OUT / "evernight.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    print("icône écrite :", OUT / "evernight.png", OUT / "evernight.ico")


if __name__ == "__main__":
    main()
