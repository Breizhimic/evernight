"""Sifflement pour appeler son cheval, fabriqué par synthèse (aucun téléchargement).

Usage :
    python tools/whistle_sound.py

Écrit assets/sounds/scene/whistle_1.ogg : deux notes sifflées, la seconde
plus longue et qui monte puis retombe. Il faut numpy et ffmpeg (avec
libvorbis) dans le PATH. Même sortie à chaque passe (graine fixe).

Un sifflement est presque un son pur dont la hauteur glisse, avec un peu de
souffle autour de la note et un léger tremblement. Trois échos assourdis
donnent le plein air. Comme bell_sound.py : mono, 44,1 kHz, crête à -3 dB.
"""

import subprocess
import tempfile
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "sounds" / "scene" / "whistle_1.ogg"

RATE = 44100
SECONDS = 1.9

# Note : début (s), durée (s), hauteurs (Hz) réparties sur la durée.
NOTES = [
    (0.02, 0.22, [1350, 1750, 1800]),
    (0.30, 0.55, [1500, 2350, 2450, 2300, 1700]),
]
ECHOES = [(0.13, 0.22), (0.29, 0.12), (0.47, 0.06)]   # retard (s), force


def whistle():
    rng = np.random.default_rng(2026)
    out = np.zeros(int(RATE * SECONDS))
    for start, length, pitches in NOTES:
        n = int(RATE * length)
        u = np.linspace(0, 1, n)
        freq = np.interp(u, np.linspace(0, 1, len(pitches)), pitches)
        freq = np.convolve(np.pad(freq, 1500, mode="edge"), np.ones(3001) / 3001, mode="valid")   # glissés sans angle
        freq *= 1 + 0.006 * np.sin(2 * np.pi * 6.5 * u * length)
        phase = 2 * np.pi * np.cumsum(freq) / RATE
        # Souffle : un bruit lent qui fait trembler l'amplitude et la phase de
        # la note, donc serré autour d'elle.
        breath = np.convolve(rng.standard_normal(n + 80), np.ones(81) / 9, mode="valid")
        tone = np.sin(phase) * (1 + 0.10 * breath) + 0.10 * breath * np.cos(phase) + 0.05 * np.sin(2 * phase)
        envelope = np.clip(u * length / 0.035, 0, 1) * np.clip((1 - u) * length / 0.09, 0, 1)
        i = int(RATE * start)
        out[i : i + n] += tone * envelope**1.5
    dull = np.convolve(out, np.hanning(14) / np.hanning(14).sum(), mode="same")
    wet = out.copy()
    for delay, gain in ECHOES:
        d = int(RATE * delay)
        wet[d:] += gain * dull[:-d]
    wet[-RATE // 5 :] *= np.linspace(1, 0, RATE // 5)
    return wet * (10 ** (-3 / 20) / np.max(np.abs(wet)))


def main():
    samples = (whistle() * 32767).astype(np.int16)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / "whistle.wav"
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
