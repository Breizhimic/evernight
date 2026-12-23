"""Son de cloche d'Evernight, fabriqué par synthèse (aucun téléchargement).

Usage :
    python tools/bell_sound.py

Écrit assets/sounds/scene/bell_1.ogg : un coup de grande cloche (la cloche
de Tutford dans les cinématiques). Il faut numpy et ffmpeg (avec libvorbis)
dans le PATH. Même sortie à chaque passe (bruit tiré avec une graine fixe).

Une cloche d'église sonne par partiels : bourdon (une octave sous la note),
fondamentale, tierce mineure, quinte, nominale (une octave au-dessus), puis
des partiels aigus. Chacun s'éteint à sa vitesse (les graves durent le plus)
et bat légèrement (deux fréquences très proches : la cloche n'est pas
parfaitement ronde). Le coup du battant est un bruit bref filtré.
Comme les effets de sound_pack.py : mono, 44,1 kHz, crête à -3 dB.
"""

import subprocess
import tempfile
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "sounds" / "scene" / "bell_1.ogg"

RATE = 44100
SECONDS = 9.0
PRIME = 98.0   # Hz : sol grave, une grande cloche

# Partiel : rapport à la fondamentale, amplitude, durée d'extinction (s,
# temps pour perdre 60 dB), battement (Hz).
PARTIALS = [
    (0.5, 0.55, 9.0, 0.35),    # bourdon
    (1.0, 0.70, 7.0, 0.6),     # fondamentale
    (1.183, 0.60, 6.0, 0.9),   # tierce mineure
    (1.506, 0.25, 4.5, 0.7),   # quinte
    (2.0, 0.50, 4.0, 1.1),     # nominale
    (2.514, 0.22, 2.6, 1.4),
    (2.662, 0.18, 2.2, 1.6),
    (3.011, 0.16, 1.8, 1.9),
    (4.166, 0.10, 1.1, 2.3),
    (5.433, 0.06, 0.7, 2.9),
]


def bell():
    t = np.arange(int(RATE * SECONDS)) / RATE
    out = np.zeros_like(t)
    for ratio, amp, t60, beat in PARTIALS:
        f = PRIME * ratio
        decay = np.exp(-6.91 * t / t60)
        tone = np.sin(2 * np.pi * (f - beat / 2) * t) + np.sin(2 * np.pi * (f + beat / 2) * t + 0.4)
        out += amp * 0.5 * tone * decay
    # Coup du battant : bruit bref, adouci par une moyenne glissante.
    rng = np.random.default_rng(2026)
    n = int(RATE * 0.06)
    hit = rng.standard_normal(n) * np.exp(-np.arange(n) / (RATE * 0.012))
    hit = np.convolve(hit, np.ones(6) / 6, mode="same")
    out[:n] += 0.35 * hit
    # Attaque de 3 ms (pas de clic), fin en fondu sur la dernière seconde.
    out[: int(RATE * 0.003)] *= np.linspace(0, 1, int(RATE * 0.003))
    out[-RATE:] *= np.linspace(1, 0, RATE)
    return out * (10 ** (-3 / 20) / np.max(np.abs(out)))


def main():
    samples = (bell() * 32767).astype(np.int16)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / "bell.wav"
        with wave.open(str(wav), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(samples.tobytes())
        subprocess.run(["ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y", "-i", str(wav),
                        "-c:a", "libvorbis", "-q:a", "5", "-fflags", "+bitexact", "-flags:a", "+bitexact", str(OUT)],
                       check=True)
    print("écrit", OUT.relative_to(ROOT))


if __name__ == "__main__":
    main()
