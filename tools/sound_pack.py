"""Sons d'Evernight : choisis dans des packs libres (CC0, domaine public),
convertis et normalisés en .ogg dans assets/sounds/ (voir assets/sounds/SOURCE.md).

Usage :
    python -I tools/sound_pack.py <dossier des téléchargements> [début du nom ...]

Le dossier doit contenir les fichiers téléchargés tels quels (noms et
empreintes SHA256 de SOURCES ci-dessous ; un fichier différent est refusé).
Avec des débuts de nom (« voice/hero »), ces sons-là seulement, et seuls leurs
téléchargements sont nécessaires. Il faut ffmpeg (avec libvorbis) dans le PATH.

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
    "yelling sounds.zip": "E9100A4E3B9DCD146993089970DC6097DCF9935FA4683B196040012BAD65D67A",
    "yell-YELLWolves20160111T20ms2.mp3": "6B31A44A0781CC8A4F8A86A7878754D44093383AA880279AC075C4A45A2B9AA3",
    "yell-Coyotes.mp3": "4B309096C3F9EF89CF92A27232E106AD4D4BB5200EEA663F2D82BA303B2147C9",
    "yell-YELLCoyotes150315.mp3": "03431AAD9E97DA5520176BDFB09E48D0C179A260826C56A52F7AF14EC82B0F1F",
    "yell-YELLGrizzlyBearVocalizations20160520Android1.mp3": "1EC17F7A35DE22B2A65A78C187B25E4D5E74262BAB58892C60397F60D38CCA29",
    "yell-YELLgrizzlyC20160626SM303143.mp3": "0EC94DD0C9442B9EB1890E6B004BDABF542273CF9375C04C3CD422F0CB887050",
    "nri-BearwithCubsDENA.mp3": "D28010A16461C62C733A6A60C137F67AA732B0A85CAD7BAA7C43A5DB7CE21A47",
    "P65's_Den.webm": "ADD0313BD0D57C5E7BAF8E9BAB44F6AF33EDFC555A09FDDAE5F2C427DC6B860C",
    "ANMLMisc-FIGHT_Panther and wild boar fight_CS_USC.wav": "6D98F9F904488AF1570049F10AE581570E38D05802B68940EF7BD03E24F38BA5",
    "R01-70-Adult Pigs Grunting.wav": "DB2F1141BC165210A999FF87DCF8062D6044F030E056E3BC8B6F6735D597D658",
    "R01-40-Pigs Snorting and Squealing.wav": "7D7B379E064FE3E590936EE591859EE2C8AA5BCBF077F307E5711402B60ACC87",
    "G12-16-Cows Mooing.wav": "BB3650B718D1CBB73CD99A35D420AD6D59637DE7B2942D375198A30AA1C1D07C",
    "R19-13-Bear Roaring.wav": "B38D3CA990C3DB580E8BE00F9A78FADFB0DFADA1272AA6A44EA5E31362183638",
    "R11-45-Growling Dog.wav": "D9850F103416DFC6826C0C76989AF94C1B6A709415877824B5F02C40ACAE6481",
    "R01-63-Dog Snarling and Attacking.wav": "4D84B525778178FEF2FCAFC84A021C592843D689F3C5B56F35A031A0A483EF41",
    "G12-45-Tiger Hiss and Growl.wav": "ECE17897465D75B5753233A3945A67EE40D48437076952781C03DFC026B071EA",
    "ANMLWcat_Lion growls close up_CS_USC.wav": "924E3FA66436E770740E40F68105511AE4A67A242825A4A219E1CDFE398DBEBB",
    "ANMLWcat_Lion snarls & roars 3_CS_USC.wav": "945E95174AEE8AF6419949F7D6CCC11060CFBEAA774E1E29E12D9FA1AB06B412",
    "ANMLWcat_Lion growl & snarl_CS_USC.wav": "98C5DD8C8EE8058B70B644AAEA309E10C77FDBB7169B88E6FD8772762852EA38",
    "sounds_bear_01.flac": "892069341B0D6392112811F3BE0F24E834D5089060D860CBBB778A8EB2C3D146",
    "sounds_bear_02.flac": "FD0BBF205B1E18E4CE612C39417019B8F06AADF7DC7886EC84EA1D765792EECA",
    "Corner_of_a_sheep_field_in_summer.ogg": "D3BB6392E810DF954034B4981783BA5192FCAD94AE07AEEF9FEC6EEC99AEB491",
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

# Combat, squelettes, bêtes (étape 2). Lames, bouclier et os : tools/combat_sounds.py.
CREATURE, CREATURE2, RPG = "80-CC0-creature-SFX_0.zip", "80-CC0-creature-sfx-2.zip", "80-CC0-RPG-SFX_0.zip"
IMPACT = "kenney_impact-sounds.zip"


def group(folder, name, source, members):
    for i, m in enumerate(members):
        SOUNDS[f"{folder}/{name}_{i + 1}.ogg"] = (source, m, EFFECT)


group("combat", "punch", IMPACT, [f"Audio/impactPunch_medium_00{i}.ogg" for i in range(5)])
group("skeleton", "rattle", "bones_rattle.zip", [f"{i}.ogg" for i in range(10)])
group("wolf", "bite", CREATURE, ["barking_01.ogg", "barking_02.ogg"])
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

# Morceaux de prises, par sortie : filtres ffmpeg appliqués avant la normalisation.
CUTS = {}


def cut(out, source, member, start, end, gain, speed=1.0, dull=None, rumble=None, fade=0.06):
    """Un morceau de prise, de start à end (s), avec gain dB en plus ou en moins.

    Ces dB ramènent toutes les prises d'une sorte à la même force à l'oreille
    (dBA) : à crête égale, un cri tenu couvre un grognement. speed < 1 : plus
    grave et plus lent (> 1 : l'inverse) ; dull : aigus coupés au-dessus (Hz) ;
    rumble : graves coupés au-dessous (vent) ; fade : fondu de fin (s).
    """
    last = (end - start) / speed
    SOUNDS[out] = (source, member, EFFECT)
    CUTS[out] = (f"atrim={start}:{end},asetpts=PTS-STARTPTS,aresample=44100,asetrate={round(44100 * speed)},aresample=44100,"
                 + (f"highpass=f={rumble}," if rumble else "")
                 + f"afade=t=in:d=0.004,afade=t=out:st={last - fade:.3f}:d={fade}" + (f",lowpass=f={dull}" if dull else ""))
    # Au-delà de la marge laissée par la crête à -3 dB, un limiteur retient les pointes.
    FILTERS[out] = f"volume={gain}dB" + (",alimiter=limit=0.84:level=false" if gain > 2 else "")


def voice(name, takes, **how):
    """Prises d'un homme : (fichier de l'archive, début, fin, dB)."""
    for i, (member, *take) in enumerate(takes):
        cut(f"voice/{name}_{i + 1}.ogg", "yelling sounds.zip", f"yelling sounds/{member}.wav", *take, **how)


def cry(name, takes, **how):
    """Cris d'une bête : (téléchargement, début, fin, dB, vitesse)."""
    for i, (source, *take) in enumerate(takes):
        cut(f"{name}_{i + 1}.ogg", source, None, *take, **how)


# Quatre hommes : le troisième (« 3grunt », « 3yell ») est le héros, les autres
# les fidèles, plus grands et assourdis par leur cagoule.
voice("hero_hurt", [("3grunt1", 0.53, 0.90, -3), ("3grunt5", 0.14, 0.50, 2), ("3yell4", 0.24, 0.66, -1), ("3yell3", 0.23, 0.60, -1.5),
                    ("3yell5", 0.53, 1.22, -4)])
voice("hero_pain", [("3yell7", 0.12, 1.00, 2), ("3yell8", 0.17, 1.00, 1.5), ("3yell12", 0.08, 1.00, -2), ("3yell11", 0.48, 1.47, 0)])
voice("hero_effort", [("3grunt4", 0.24, 0.50, 0), ("3grunt6", 0.38, 0.95, 1), ("3grunt2", 0.55, 0.95, 2)])
voice("hero_death", [("3yell15", 0.08, 1.00, 1), ("3yell10", 0.20, 1.50, 2)])
HOOD = {"speed": 0.9, "dull": 7000}
voice("cultist_hurt", [("1yell13", 0.00, 0.40, 1), ("2yell10", 0.06, 0.75, -1.5), ("yell7", 0.18, 0.86, -1), ("1yell6", 0.48, 1.00, 1.5),
                       ("2yell7", 0.58, 1.20, -1), ("yell8", 0.38, 1.20, 1)], **HOOD)
voice("cultist_shout", [("yell12", 0.23, 0.70, -1), ("1yell4", 0.13, 0.75, 0), ("2yell9", 0.28, 0.98, 1.5), ("1yell5", 0.38, 0.97, 1),
                        ("1yell3", 0.75, 1.50, -1)], **HOOD)
voice("cultist_death", [("2yell4", 0.65, 1.95, 2), ("yell1", 1.45, 2.65, -2.5), ("yell2", 0.38, 1.65, 0), ("yell4", 0.46, 1.50, -2.5)], **HOOD)

# Bêtes : de vraies prises, ralenties ou un peu accélérées quand la bête du jeu n'a
# pas la taille de celle du micro. Une meute de loups, des chiens qui grondent et
# des coyotes qui se plaignent pour le loup ; des porcs et un sanglier ; des ours ; un
# tigre et des lions, plus aigus, puis des petits du puma, plus graves, pour la
# panthère ; des vaches et une brebis.
WOLVES, COYOTES, COYOTES2 = "yell-YELLWolves20160111T20ms2.mp3", "yell-Coyotes.mp3", "yell-YELLCoyotes150315.mp3"
DOG, DOG2 = "R11-45-Growling Dog.wav", "R01-63-Dog Snarling and Attacking.wav"
BOAR, PIGS, PIGS2 = "ANMLMisc-FIGHT_Panther and wild boar fight_CS_USC.wav", "R01-70-Adult Pigs Grunting.wav", "R01-40-Pigs Snorting and Squealing.wav"
GRIZZLY, GRIZZLIES, CUBS = "yell-YELLGrizzlyBearVocalizations20160520Android1.mp3", "yell-YELLgrizzlyC20160626SM303143.mp3", "nri-BearwithCubsDENA.mp3"
BEAR, BEAR2, BEAR3 = "sounds_bear_01.flac", "sounds_bear_02.flac", "R19-13-Bear Roaring.wav"
TIGER, LION = "G12-45-Tiger Hiss and Growl.wav", "ANMLWcat_Lion growls close up_CS_USC.wav"
LION2, LION3 = "ANMLWcat_Lion snarls & roars 3_CS_USC.wav", "ANMLWcat_Lion growl & snarl_CS_USC.wav"
PUMA, EWE = "P65's_Den.webm", "Corner_of_a_sheep_field_in_summer.ogg"
COWS = "G12-16-Cows Mooing.wav"
cry("wolf/growl", [(DOG2, 14.35, 15.28, -3.5, 1), (DOG, 27.62, 28.56, -5, 1), (DOG, 9.82, 10.66, -1, 1), (DOG2, 19.62, 20.66, -3, 1),
                   (DOG2, 13.00, 13.76, -1.5, 1)], rumble=60, fade=0.12)
cry("wolf/howl", [(WOLVES, 63.85, 71.90, -3, 1), (WOLVES, 21.20, 29.15, 1.5, 1), (WOLVES, 75.00, 82.30, 4, 1)], rumble=200, fade=0.6)
cry("wolf/hurt", [(COYOTES, 27.53, 28.16, 2, 0.9), (COYOTES, 20.84, 21.22, 1, 0.75), (COYOTES2, 28.58, 28.89, -1, 0.7),
                  (COYOTES, 21.25, 21.62, 1.5, 0.75), (COYOTES, 21.60, 21.98, 0, 0.8)], rumble=250, fade=0.08)
cry("wolf/die", [(COYOTES2, 28.17, 28.91, -0.5, 0.6), (COYOTES, 27.54, 28.17, 2.5, 0.58), (COYOTES, 21.27, 22.10, 0, 0.7),
                 (COYOTES, 20.65, 21.23, 1, 0.62)], rumble=250, fade=0.25)
cry("beast/grunt", [(PIGS, 7.02, 7.45, -1.5, 0.72), (BOAR, 5.42, 5.78, 0, 0.72), (BOAR, 11.20, 11.58, -3, 0.85), (PIGS, 7.78, 8.34, -0.5, 0.85),
                    (PIGS, 6.30, 6.90, -1.5, 0.72)], rumble=40, fade=0.08)
cry("beast/squeal", [(BOAR, 37.82, 38.48, -1, 0.85), (PIGS, 11.12, 11.92, -4, 0.85), (PIGS2, 17.90, 18.50, -6, 0.72), (BOAR, 36.96, 37.66, -1.5, 0.85)],
    rumble=150, fade=0.15)
cry("beast/roar", [(GRIZZLIES, 12.56, 14.20, 13, 0.72), (BEAR2, 0.00, 1.16, -2, 1), (BEAR3, 6.88, 8.40, -4.5, 1), (BEAR3, 3.24, 4.50, -3.5, 0.85)],
    rumble=40, fade=0.3)
cry("beast/groan", [(CUBS, 3.16, 3.92, 10, 0.5), (BEAR, 0.00, 1.06, -1, 0.72), (GRIZZLY, 84.12, 85.00, 1, 0.85)], rumble=150, fade=0.15)
cry("beast/snarl", [(TIGER, 31.72, 32.54, 1.5, 1.2), (LION, 0.40, 1.25, 0.5, 1.2), (LION2, 4.64, 5.38, 1.5, 1.2), (LION3, 5.84, 6.95, 6.5, 1.2)],
    rumble=120, fade=0.15)
cry("beast/cry", [(PUMA, 35.44, 35.95, -2, 0.62), (PUMA, 26.45, 27.00, -1, 0.62), (PUMA, 24.94, 25.50, -1.5, 0.62)], rumble=80, fade=0.2)
cry("farm/bleat", [(EWE, 0.05, 0.99, 2.5, 1), (EWE, 4.97, 6.10, 0, 1), (EWE, 10.03, 11.43, 1.5, 1), (EWE, 19.03, 20.20, 1, 1), (EWE, 24.08, 25.70, 0, 1)],
    rumble=220, fade=0.1)
cry("farm/moo", [(COWS, 4.55, 5.76, 1.5, 1), (COWS, 8.30, 9.40, 0, 1), (COWS, 10.78, 12.06, 0, 1), (COWS, 13.85, 15.25, -0.5, 1),
                 (COWS, 2.17, 3.14, -0.5, 1)], rumble=70, fade=0.2)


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
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    downloads, wanted = Path(sys.argv[1]), tuple(sys.argv[2:])
    sounds = {out: s for out, s in SOUNDS.items() if out.startswith(wanted or "")}
    for name, digest in SOURCES.items():
        if name not in {source for source, _, _ in sounds.values()}:
            continue
        path = downloads / name
        if not path.is_file():
            sys.exit(f"manquant : {path}")
        if sha256(path) != digest:
            sys.exit(f"empreinte différente : {path}")
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for out, (source, member, kind) in sounds.items():
            if member is None:
                src = downloads / source
            else:
                # On ne lit que le membre voulu de l'archive (pas d'extraction complète).
                with zipfile.ZipFile(downloads / source) as z:
                    # Nom exact (ou dernier segment du chemin) : « ._0.ogg » (fichier
                    # caché de macOS) ne doit pas passer pour « 0.ogg ».
                    candidates = [n for n in z.namelist()
                                  if n.replace("\\", "/") == member or n.replace("\\", "/").endswith("/" + member)]
                    if not candidates:
                        sys.exit(f"{member} absent de {source}")
                    src = tmp / Path(member).name
                    with z.open(candidates[0]) as fin, open(src, "wb") as fout:
                        shutil.copyfileobj(fin, fout)
            if out in CUTS:
                whole, src = src, tmp / "cut.wav"
                subprocess.run(["ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y", "-i", str(whole), "-af", CUTS[out],
                                "-ac", "1", str(src)], check=True)
            gain = convert(src, OUT / out, kind, FILTERS.get(out))
            print(f"{out:28s} <- {source} {member or ''} ({gain:+.1f} dB)")
    print(f"{len(sounds)} sons écrits dans {OUT}")


if __name__ == "__main__":
    main()
