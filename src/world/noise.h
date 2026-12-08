#pragma once

// Hasards déterministes et bruit 2D : même graine = même monde, à chaque
// lancement et sur chaque machine.

#include <cmath>
#include <cstdint>

namespace world {

// Mélange les bits d'un entier : sortie d'apparence aléatoire, mais stable.
inline std::uint32_t hash32(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline std::uint32_t hash2(int x, int y, std::uint32_t seed) {
    return hash32(static_cast<std::uint32_t>(x) * 0x8da6b343U ^
                  static_cast<std::uint32_t>(y) * 0xd8163841U ^
                  hash32(seed));
}

// Hash -> nombre dans [0, 1).
inline float unitFloat(std::uint32_t h) {
    return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}

// Bruit de valeur : un hasard par point entier de la grille, interpolé en
// douceur entre les points. Résultat dans [0, 1].
inline float valueNoise(float x, float y, std::uint32_t seed) {
    const float fx = std::floor(x);
    const float fy = std::floor(y);
    const int ix = static_cast<int>(fx);
    const int iy = static_cast<int>(fy);
    float tx = x - fx;
    float ty = y - fy;
    tx = tx * tx * (3.0f - 2.0f * tx);   // courbe en S : pas de cassure
    ty = ty * ty * (3.0f - 2.0f * ty);

    const float a = unitFloat(hash2(ix, iy, seed));
    const float b = unitFloat(hash2(ix + 1, iy, seed));
    const float c = unitFloat(hash2(ix, iy + 1, seed));
    const float d = unitFloat(hash2(ix + 1, iy + 1, seed));
    const float top = a + (b - a) * tx;
    const float bottom = c + (d - c) * tx;
    return top + (bottom - top) * ty;
}

// Bruit de valeur 3D (même principe, sur une grille de cubes). Dans [0, 1].
inline float valueNoise3(float x, float y, float z, std::uint32_t seed) {
    const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy), iz = static_cast<int>(fz);
    float tx = x - fx, ty = y - fy, tz = z - fz;
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);
    tz = tz * tz * (3.0f - 2.0f * tz);
    auto corner = [&](int dx, int dy, int dz) {
        return unitFloat(hash2(ix + dx, iy + dy, seed ^ hash32(static_cast<std::uint32_t>(iz + dz) * 0x27d4eb2fU)));
    };
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const float x00 = lerp(corner(0, 0, 0), corner(1, 0, 0), tx);
    const float x10 = lerp(corner(0, 1, 0), corner(1, 1, 0), tx);
    const float x01 = lerp(corner(0, 0, 1), corner(1, 0, 1), tx);
    const float x11 = lerp(corner(0, 1, 1), corner(1, 1, 1), tx);
    return lerp(lerp(x00, x10, ty), lerp(x01, x11, ty), tz);
}

inline float fbm3(float x, float y, float z, std::uint32_t seed, int octaves = 4) {
    float sum = 0.0f, amplitude = 0.5f, total = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amplitude * valueNoise3(x, y, z, seed + static_cast<std::uint32_t>(i) * 131U);
        total += amplitude;
        x *= 2.0f;
        y *= 2.0f;
        z *= 2.0f;
        amplitude *= 0.5f;
    }
    return sum / total;
}

// Somme d'octaves (fBm) : grandes formes + détails plus fins. Dans [0, 1].
inline float fbm(float x, float y, std::uint32_t seed, int octaves = 4) {
    float sum = 0.0f;
    float amplitude = 0.5f;
    float total = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amplitude * valueNoise(x, y, seed + static_cast<std::uint32_t>(i) * 101U);
        total += amplitude;
        x *= 2.0f;
        y *= 2.0f;
        amplitude *= 0.5f;
    }
    return sum / total;
}

}  // namespace world
