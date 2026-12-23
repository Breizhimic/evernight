"""Chocs des combats, fabriqués par synthèse (aucun téléchargement).

Usage :
    python tools/combat_sounds.py [début du nom ...]

Écrit dans assets/sounds/ les coups d'arme, le bouclier et les os (combat/,
skeleton/collapse) et les cercles de feu des chefs. Avec des arguments
(« combat/swing »), ces fichiers-là seulement. Les voix des hommes et les cris
des bêtes sont de vraies prises : tools/sound_pack.py.
Il faut numpy, scipy et ffmpeg (avec libvorbis) dans le PATH. Même sortie à
chaque passe (graines fixes).

Un choc, c'est quelques modes amortis (os, bois, plaques de fer) et du bruit
filtré. Comme bell_sound.py : mono, 44,1 kHz, crête à -3 dB.
"""

import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np
from scipy.signal import butter, lfilter, sosfilt

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "sounds"
RATE = 44100


def noise(seconds, low, high, rng, order=2):
    return sosfilt(butter(order, [low, high], "bandpass", fs=RATE, output="sos"), rng.standard_normal(int(RATE * seconds)))


def ring(seconds, modes):
    """Somme de modes (Hz, force, durée en s jusqu'à -60 dB)."""
    t = np.arange(int(RATE * seconds)) / RATE
    return sum(g * np.sin(2 * np.pi * f * t) * 10 ** (-3 * t / d) for f, g, d in modes)


def mix(seconds, *layers):
    """Couches (instant en s, force, son)."""
    out = np.zeros(int(RATE * seconds))
    for start, gain, x in layers:
        i = int(RATE * start)
        x = x[: len(out) - i]
        out[i : i + len(x)] += gain * x
    return out


def punch(x, drive=3.0):
    """Choc plus plein : la pointe s'écrase, le corps remonte."""
    return np.tanh(drive * x / np.max(np.abs(x)))


def decay(x, seconds, attack=0.001):
    t = np.arange(len(x)) / RATE
    return x * np.clip(t / attack, 0, 1) * 10 ** (-3 * t / seconds)


def thump(low, high, seconds, rng):
    """Choc sourd dont la hauteur tombe de high à low (Hz)."""
    t = np.arange(int(RATE * seconds)) / RATE
    f = low + (high - low) * np.exp(-t / (0.12 * seconds))
    return decay(np.sin(2 * np.pi * np.cumsum(f) / RATE), seconds) + 0.25 * decay(noise(seconds, 60, 400, rng), 0.4 * seconds)


# --- Chocs --------------------------------------------------------------

def swing(i):
    """Une lame longue fend l'air : un souffle dont la hauteur monte puis redescend."""
    rng = np.random.default_rng(3000 + i)
    d = 0.24 + 0.02 * ((i * 2) % 5)
    n = int(RATE * d)
    u = np.linspace(0, 1, n)
    bell = np.sin(np.pi * u**0.8) ** 2
    air, state, x = np.zeros(n), np.zeros(2), rng.standard_normal(n)
    for j in range(0, n, 32):
        f, w = 380 + (1500 + 120 * i) * bell[j], 260 + 500 * bell[j]
        c, r = -np.exp(-2 * np.pi * w / RATE), np.exp(-np.pi * w / RATE)
        air[j : j + 32], state = lfilter([(1 + c) * 0.5, 0, -(1 + c) * 0.5], [1, -2 * r * np.cos(2 * np.pi * f / RATE), -c], x[j : j + 32], zi=state)
    edge = noise(d, 4500, 9500, rng)
    return air / np.abs(air).max() * bell + 0.10 * edge / np.abs(edge).max() * bell**2


def flesh(i):
    """Une lame qui entaille : le claquement, le corps, le tissu qui se déchire."""
    rng = np.random.default_rng(3100 + i)
    k = 1 + 0.06 * (i - 2)
    slash = decay(noise(0.16, 1400, 6500, rng), 0.10, 0.002)
    wet = np.zeros(int(RATE * 0.2))
    for _ in range(9):
        j, g = int(RATE * rng.uniform(0.01, 0.13)), decay(noise(0.03, 700, 3200, rng), 0.022)
        wet[j : j + len(g)] += rng.uniform(0.3, 1) * g[: len(wet) - j]
    return punch(mix(0.36, (0, 1.0, thump(62 * k, 190 * k, 0.17, rng)), (0, 0.85, slash), (0.012, 0.75, wet),
                     (0, 0.10, ring(0.14, [(2140 * k, 1, 0.09), (3420 * k, 0.8, 0.07), (5210 * k, 0.6, 0.05)]))))


def knock(rng, k=1.0, seconds=0.12):
    """Un os frappé."""
    modes = [(610, 1, 0.085), (1190, 0.75, 0.06), (1960, 0.6, 0.045), (2830, 0.45, 0.032), (4100, 0.3, 0.022)]
    return mix(seconds, (0, 1, ring(seconds, [(f * k * rng.uniform(0.96, 1.04), g, d) for f, g, d in modes])),
               (0, 0.5, decay(noise(0.02, 1800, 8000, rng), 0.010, 0.0003)))


def bone(i):
    """Une lame sur un os : il craque, des éclats retombent."""
    rng = np.random.default_rng(3200 + i)
    k = 0.85 + 0.08 * i
    chips = [(rng.uniform(0.05, 0.24), rng.uniform(0.08, 0.25), knock(rng, rng.uniform(1.5, 2.6), 0.05)) for _ in range(5)]
    return punch(mix(0.36, (0, 0.8, knock(rng, k)), (0.006, 0.6, knock(rng, 1.37 * k)), (0, 0.7, thump(75, 210, 0.10, rng)), *chips), 2.5)


def armor(i):
    """Un coup sur la cotte : les plaques sonnent sec, les mailles tintent."""
    rng = np.random.default_rng(3300 + i)
    k = 1 + 0.07 * (i - 2)
    plate = [(f * k * rng.uniform(0.98, 1.02), g, d) for f, g, d in
             [(520, 0.8, 0.10), (910, 1, 0.13), (1480, 0.8, 0.12), (2260, 0.7, 0.10), (3170, 0.55, 0.08), (4460, 0.4, 0.06), (6150, 0.3, 0.05)]]
    mail = [(rng.uniform(0.01, 0.16), rng.uniform(0.06, 0.2), ring(0.06, [(rng.uniform(3200, 7600), 1, 0.05), (rng.uniform(3200, 7600), 0.7, 0.04)])) for _ in range(9)]
    return punch(mix(0.4, (0, 0.7, ring(0.3, plate)), (0, 0.8, thump(80, 200, 0.12, rng)),
                     (0, 0.5, decay(noise(0.05, 1500, 9000, rng), 0.02, 0.0004)), *mail))


def block(i):
    """Le bouclier tient : la planche tonne, l'umbo de fer répond."""
    rng = np.random.default_rng(3400 + i)
    k = 1 + 0.06 * (i - 1.5)
    wood = [(148 * k, 1, 0.20), (236 * k, 0.8, 0.15), (418 * k, 0.6, 0.10), (690 * k, 0.45, 0.07), (1040 * k, 0.3, 0.05)]
    iron = [(1510 * k, 0.7, 0.22), (2330 * k, 0.6, 0.18), (3620 * k, 0.4, 0.14), (5080 * k, 0.25, 0.10)]
    return punch(mix(0.45, (0, 0.7, thump(70, 170, 0.16, rng)), (0, 0.8, ring(0.3, wood)), (0, 0.4, ring(0.35, iron)),
                     (0, 0.6, decay(noise(0.05, 900, 7000, rng), 0.03, 0.0004))))


def parry(i):
    """Parade juste à temps : le fer chante, clair et long."""
    rng = np.random.default_rng(3500 + i)
    k = 1 + 0.05 * (i - 1)
    modes = []
    for f, g, d in [(1180, 0.55, 0.9), (2060, 1, 1.1), (3110, 0.8, 0.85), (4370, 0.6, 0.6), (5720, 0.45, 0.45), (7480, 0.3, 0.3)]:
        modes += [(f * k, g, d), (f * k + rng.uniform(3, 7), 0.7 * g, 0.9 * d)]   # deux modes voisins : le son bat
    scrape = decay(noise(0.22, 4200, 10000, rng), 0.16, 0.004)
    return punch(mix(1.1, (0, 0.6, ring(1.1, modes)), (0, 0.5, decay(noise(0.03, 2000, 11000, rng), 0.012, 0.0003)), (0, 0.5, scrape),
                     (0, 0.6, thump(90, 220, 0.09, rng))), 2.0)


def collapse(i):
    """Un squelette s'écroule : ses os tombent les uns après les autres."""
    rng = np.random.default_rng(3600 + i)
    bones = [(0.0, 0.9, knock(rng, 0.7)), (0.0, 0.8, thump(55, 140, 0.2, rng))]
    t = 0.0
    for j in range(17):
        t += rng.exponential(0.028 + 0.004 * j)
        bones.append((min(t, 0.95), rng.uniform(0.25, 0.75) * 0.95**j, knock(rng, rng.uniform(0.75, 1.9), 0.1)))
    return punch(mix(1.1, *bones), 2.5)


def burst(i):
    """Un cercle de feu éclate : un coup de tonnerre bref, la flamme qui monte, des crépitements."""
    rng = np.random.default_rng(3700 + i)
    flame = noise(0.9, 180, 2600, rng) * np.sin(np.pi * np.linspace(0, 1, int(RATE * 0.9)) ** 0.35) ** 2
    crackle = [(rng.uniform(0.1, 0.8), rng.uniform(0.1, 0.4), decay(noise(0.02, 1500, 9000, rng), 0.012, 0.0003)) for _ in range(16)]
    return punch(mix(1.0, (0, 1, thump(38, 130, 0.55, rng)), (0.0, 0.8, flame / np.abs(flame).max()), *crackle), 2.0)


SOUNDS = {}
for name, count, make in [
    ("combat/swing", 5, swing), ("combat/hit_flesh", 5, flesh), ("combat/hit_bone", 5, bone), ("combat/armor", 5, armor),
    ("combat/block", 4, block), ("combat/parry", 3, parry), ("combat/burst", 2, burst), ("skeleton/collapse", 5, collapse),
]:
    for i in range(count):
        SOUNDS[f"{name}_{i + 1}.ogg"] = (make, i)


def main():
    wanted = sys.argv[1:]
    with tempfile.TemporaryDirectory() as tmp:
        for name, (make, i) in SOUNDS.items():
            if wanted and not name.startswith(tuple(wanted)):
                continue
            x = make(i)
            samples = (x * (10 ** (-3 / 20) / np.max(np.abs(x))) * 32767).astype(np.int16)
            wav, out = Path(tmp) / "sound.wav", OUT / name
            out.parent.mkdir(parents=True, exist_ok=True)
            with wave.open(str(wav), "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(RATE)
                w.writeframes(samples.tobytes())
            subprocess.run(["ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y", "-i", str(wav),
                            "-c:a", "libvorbis", "-q:a", "6", "-fflags", "+bitexact", "-flags:a", "+bitexact", str(out)], check=True)
            print("écrit", out.relative_to(ROOT))


if __name__ == "__main__":
    main()
