"""Sons d'Evernight : choisis dans des packs libres (CC0), convertis et
normalisés en .ogg dans assets/sounds/ (voir assets/sounds/SOURCE.md).

Usage :
    python -I tools/sound_pack.py <dossier des téléchargements>

Le dossier doit contenir les fichiers téléchargés tels quels (noms et
empreintes SHA256 de SOURCES ci-dessous ; un fichier différent est refusé).
Il faut ffmpeg (avec libvorbis) dans le PATH.

Effets (pas...) : mono, 44,1 kHz, crête ramenée à -3 dB (même force pour
tous ; le jeu règle ensuite le volume de chaque groupe).
Ambiances (boucles) : stéréo, 44,1 kHz, niveau moyen ramené à -24 dB, crête
au plus -1 dB.
Musiques : stéréo, 44,1 kHz, niveau moyen ramené à -20 dB, crête au plus
-1 dB (Vorbis un peu moins fin : fichiers plus légers).
"""

import hashlib
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "sounds"

# Fichiers téléchargés : nom -> SHA256.
SOURCES = {
    "kenney_impact-sounds.zip": "029D734AF1582474EDF3A694D1B0CEBC97C1C152F2F39FA34D4C2BAFC5DE77F8",
    "kenney_rpg-audio.zip": "6DBEAF8544DA958D8F2ADCB4A4A4B76C1ADE34A05F8AB9EDCCD327DA7375F38B",
    "water-splash-slime-sfx.zip": "7CD39ABB49D4362A37BA18DC0E454C7DC1D08029D4E5B683149046BC237B2EBA",
    "crickets_1.mp3": "5B5BD1F744087888C5623543C3FF80BE9C2CE106093993E7C8A8492B0280B2C0",
    "wind woosh loop.ogg": "0CFDBD3F21ED449689A9024264EDF267D0037A6495813A7010827672EC191DAC",
    "80-CC0-creature-SFX_0.zip": "5D4002EEA42F278E76543BB36E8DDD2CB978588A13271984191D8228F5D26768",
    "80-CC0-creature-sfx-2.zip": "6D251AEAAAA9C2FFFED8FC2F64BAB3104725CEABF9259A8441994E7A20CFE22F",
    "80-CC0-RPG-SFX_0.zip": "1C2F06FF4E8563B5B8B745B23CF213C1474142A69BB82BD8F5E10D9B3F7A7BBD",
    "swishes.zip": "7980215241B739A787DCF26F660CE510BB237900968789395A86911619795693",
    "bones_rattle.zip": "0D1A045D6CCB45FB7C448EC1CDCB83DF93A4B477C196929EAF9A942B3EC64F87",
    "Trot.ogg": "0FD1A787F3EBB2C0213DE8A807566A4879B659BDF2643C8720D6E1720BB436B9",
    "kenney_interface-sounds.zip": "F2193D072726D6758A5F7871B2DCC54DCCE0D5C35C6F0A62F92549B327C81232",
    "Rising_Moon_0.mp3": "0E56E864D19EA50CF78851BAA2EDBEAB319FC75527140C7BE7ADE6ECB4C8F4D2",
    "The_Bards_Tale.mp3": "6E93E8E8215BEA17A209C321C182111058E024C53E3AD775CE1481CA1D1FCFC2",
    "Lament_for_a_Warriors_Soul_REUPLOAD.mp3": "A754242196B16C9FC21F9C2D108D7022B56867E5503FE1C99CF85CC752D4176E",
    "GameMusic_ForestTheme_24_0.mp3": "C9E83D01741E97A462C44963AFF81645A9C2AA3A7A33E5849114A1399D1B0914",
    "The_Old_Tower_Inn.mp3": "3FE4070015B880B591C79A7FCA31156A0083A8768D88A39DA39AB6C54F2F014D",
    "battleThemeA.mp3": "6042399782E581D753D616BC703E66483D5ECCB5FB687A20C9A552D68C49E620",
    "crowd_shouting_0.ogg": "A2C23A64C127C77717CBE4ABB21F138BAC9D9AA6CB3CC89D62BAB5D0D96DD7CA",
}

# Filtres ffmpeg en plus, par sortie : la foule (des cris) devient un
# murmure lointain (graves seulement, plus bas).
FILTERS = {
    "ambience/crowd.ogg": "lowpass=f=900,lowpass=f=900,volume=-6dB",
}

# Sortie (relative à assets/sounds) -> (source, membre de l'archive ou None, sorte).
EFFECT, LOOP, MUSIC = "effect", "loop", "music"
SOUNDS = {}
for i in range(5):
    SOUNDS[f"steps/grass_{i + 1}.ogg"] = ("kenney_impact-sounds.zip", f"Audio/footstep_grass_00{i}.ogg", EFFECT)
    SOUNDS[f"steps/stone_{i + 1}.ogg"] = ("kenney_impact-sounds.zip", f"Audio/footstep_concrete_00{i}.ogg", EFFECT)
    SOUNDS[f"steps/snow_{i + 1}.ogg"] = ("kenney_impact-sounds.zip", f"Audio/footstep_snow_00{i}.ogg", EFFECT)
    SOUNDS[f"steps/wood_{i + 1}.ogg"] = ("kenney_impact-sounds.zip", f"Audio/footstep_wood_00{i}.ogg", EFFECT)
for i in range(10):
    SOUNDS[f"steps/dirt_{i + 1}.ogg"] = ("kenney_rpg-audio.zip", f"Audio/footstep0{i}.ogg", EFFECT)
for i, n in enumerate(["09", "10", "14", "15", "06"]):   # les éclaboussures les plus courtes
    SOUNDS[f"steps/water_{i + 1}.ogg"] = ("water-splash-slime-sfx.zip", f"splash_{n}.ogg", EFFECT)
SOUNDS["ambience/crickets.ogg"] = ("crickets_1.mp3", None, LOOP)
SOUNDS["ambience/wind.ogg"] = ("wind woosh loop.ogg", None, LOOP)
SOUNDS["ambience/water.ogg"] = ("water-splash-slime-sfx.zip", "loop_water_02.ogg", LOOP)
SOUNDS["ambience/rain.ogg"] = ("water-splash-slime-sfx.zip", "loop_rain.ogg", LOOP)
SOUNDS["ambience/hooves.ogg"] = ("Trot.ogg", None, LOOP)

# Combat, squelettes, bêtes (étape 2).
CREATURE, CREATURE2, RPG = "80-CC0-creature-SFX_0.zip", "80-CC0-creature-sfx-2.zip", "80-CC0-RPG-SFX_0.zip"
IMPACT = "kenney_impact-sounds.zip"


def group(folder, name, source, members):
    for i, m in enumerate(members):
        SOUNDS[f"{folder}/{name}_{i + 1}.ogg"] = (source, m, EFFECT)


group("combat", "swing", "swishes.zip", [f"swish-{n}.wav" for n in range(5, 10)])   # les « lourds »
group("combat", "hit_bone", IMPACT, [f"Audio/impactWood_light_00{i}.ogg" for i in range(5)])
group("combat", "hit_flesh", IMPACT, [f"Audio/impactPunch_medium_00{i}.ogg" for i in range(5)])
group("combat", "armor", IMPACT, [f"Audio/impactPlate_light_00{i}.ogg" for i in range(5)])
group("combat", "hurt", CREATURE2, [f"human_0{i}.ogg" for i in range(1, 6)])
group("combat", "death", CREATURE2, ["human_08.ogg"])
group("skeleton", "rattle", "bones_rattle.zip", [f"{i}.ogg" for i in range(10)])
group("skeleton", "collapse", IMPACT, [f"Audio/impactWood_heavy_00{i}.ogg" for i in range(5)])
group("wolf", "growl", CREATURE, [f"grunt_0{i}.ogg" for i in range(1, 6)])
group("wolf", "bite", CREATURE, ["barking_01.ogg", "barking_02.ogg"])
group("wolf", "hurt", CREATURE, [f"hurt_0{i}.ogg" for i in range(1, 6)])
group("wolf", "howl", CREATURE, ["howl.ogg"])
group("wolf", "die", CREATURE2, [f"die_0{i}.ogg" for i in range(1, 5)])
group("spider", "hiss", CREATURE, [f"bug_0{i}.ogg" for i in range(1, 5)])
group("spider", "hurt", CREATURE2, [f"bug_0{i}.ogg" for i in range(5, 10)])
group("spider", "leap", CREATURE, [f"spit_0{i}.ogg" for i in range(1, 4)])
group("spider", "bite", CREATURE2, [f"slime_0{i}.ogg" for i in range(1, 5)])
group("spider", "die", RPG, [f"creature_slime_0{i}.ogg" for i in range(1, 5)])

# Objets, interface, musique (étape 3).
RPGAUDIO, UI = "kenney_rpg-audio.zip", "kenney_interface-sounds.zip"
group("items", "chest_lock", RPG, [f"lock_0{i}.ogg" for i in range(1, 4)])
group("items", "chest_open", RPGAUDIO, [f"Audio/creak{i}.ogg" for i in range(1, 4)])
group("items", "coins", RPG, [f"item_coins_0{i}.ogg" for i in range(1, 5)])
group("items", "pickup", RPGAUDIO, ["Audio/handleSmallLeather.ogg", "Audio/handleSmallLeather2.ogg", "Audio/dropLeather.ogg"])
group("items", "herb", RPGAUDIO, [f"Audio/cloth{i}.ogg" for i in range(1, 5)])
group("items", "drink", CREATURE, ["burble_01.ogg", "burble_02.ogg"])
group("items", "eat", CREATURE, [f"eat_0{i}.ogg" for i in range(1, 5)])
group("items", "equip_weapon", RPGAUDIO, [f"Audio/drawKnife{i}.ogg" for i in range(1, 4)])
group("items", "equip_armor", RPGAUDIO, ["Audio/clothBelt.ogg", "Audio/clothBelt2.ogg", "Audio/beltHandle1.ogg", "Audio/beltHandle2.ogg"])
group("ui", "move", UI, ["Audio/tick_001.ogg", "Audio/tick_002.ogg", "Audio/tick_004.ogg"])
group("ui", "select", UI, [f"Audio/select_00{i}.ogg" for i in range(1, 5)])
group("ui", "back", UI, [f"Audio/back_00{i}.ogg" for i in range(1, 5)])
group("ui", "open", UI, [f"Audio/open_00{i}.ogg" for i in range(1, 5)])
group("ui", "close", UI, [f"Audio/close_00{i}.ogg" for i in range(1, 5)])
group("ui", "error", UI, [f"Audio/error_00{i}.ogg" for i in range(1, 5)])
SOUNDS["music/title.ogg"] = ("Rising_Moon_0.mp3", None, MUSIC)
SOUNDS["music/explore_1.ogg"] = ("The_Bards_Tale.mp3", None, MUSIC)
SOUNDS["music/explore_2.ogg"] = ("Lament_for_a_Warriors_Soul_REUPLOAD.mp3", None, MUSIC)
SOUNDS["music/explore_3.ogg"] = ("GameMusic_ForestTheme_24_0.mp3", None, MUSIC)
SOUNDS["music/town.ogg"] = ("The_Old_Tower_Inn.mp3", None, MUSIC)
SOUNDS["music/combat.ogg"] = ("battleThemeA.mp3", None, MUSIC)
SOUNDS["ambience/crowd.ogg"] = ("crowd_shouting_0.ogg", None, LOOP)   # PNJ (3) : brouhaha des villes


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 16), b""):
            h.update(block)
    return h.hexdigest().upper()


def levels(path):
    """Niveaux moyen et crête (dB) mesurés par ffmpeg."""
    run = subprocess.run(["ffmpeg", "-hide_banner", "-nostdin", "-i", str(path), "-af", "volumedetect", "-f", "null", "-"],
                         capture_output=True, text=True, check=True)
    mean = float(re.search(r"mean_volume: (-?[\d.]+) dB", run.stderr).group(1))
    peak = float(re.search(r"max_volume: (-?[\d.]+) dB", run.stderr).group(1))
    return mean, peak


def convert(src, dst, kind, extra=None):
    mean, peak = levels(src)
    if kind == EFFECT:
        gain = -3.0 - peak
    else:
        gain = min((-24.0 if kind == LOOP else -20.0) - mean, -1.0 - peak)
    channels = "1" if kind == EFFECT else "2"
    quality = "3" if kind == MUSIC else "4"
    dst.parent.mkdir(parents=True, exist_ok=True)
    chain = f"volume={gain:.2f}dB" + ("," + extra if extra else "")
    subprocess.run(["ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y", "-i", str(src), "-af", chain,
                    "-ac", channels, "-ar", "44100", "-c:a", "libvorbis", "-q:a", quality,
                    # Sortie identique d'une passe à l'autre (pas de numéro de flux au hasard ni de métadonnées).
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", "-map_metadata", "-1", str(dst)], check=True)
    return gain


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    downloads = Path(sys.argv[1])
    for name, digest in SOURCES.items():
        path = downloads / name
        if not path.is_file():
            sys.exit(f"manquant : {path}")
        if sha256(path) != digest:
            sys.exit(f"empreinte différente : {path}")
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for out, (source, member, kind) in SOUNDS.items():
            if member is None:
                src = downloads / source
            else:
                # On ne lit que le membre voulu de l'archive (pas d'extraction complète).
                with zipfile.ZipFile(downloads / source) as z:
                    # Nom exact (ou dernier segment du chemin) : « ._swish-5.wav »
                    # (fichier caché de macOS) ne doit pas passer pour « swish-5.wav ».
                    candidates = [n for n in z.namelist()
                                  if n.replace("\\", "/") == member or n.replace("\\", "/").endswith("/" + member)]
                    if not candidates:
                        sys.exit(f"{member} absent de {source}")
                    src = tmp / Path(member).name
                    with z.open(candidates[0]) as fin, open(src, "wb") as fout:
                        shutil.copyfileobj(fin, fout)
            gain = convert(src, OUT / out, kind, FILTERS.get(out))
            print(f"{out:28s} <- {source} {member or ''} ({gain:+.1f} dB)")
    print(f"{len(SOUNDS)} sons écrits dans {OUT}")


if __name__ == "__main__":
    main()
