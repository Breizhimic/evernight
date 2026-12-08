#include "world/roads.h"

#include "world/noise.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace world {

namespace {

struct Point {
    float x, z;
};

// Courbe de Catmull-Rom entre p1 et p2 (t de 0 à 1) : passe par les points
// d'Azgaar, sans angle.
Point catmullRom(Point p0, Point p1, Point p2, Point p3, float t) {
    const float t2 = t * t, t3 = t2 * t;
    auto f = [&](float a, float b, float c, float d) {
        return 0.5f * (2.0f * b + (-a + c) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t2 + (-a + 3.0f * b - 3.0f * c + d) * t3);
    };
    return Point{f(p0.x, p1.x, p2.x, p3.x), f(p0.z, p1.z, p2.z, p3.z)};
}

float smooth01(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

bool RoadNetwork::load(const std::string& file, const RoadSettings& settings, std::uint32_t seed) {
    segments_.clear();
    cellStart_.clear();
    cellItems_.clear();
    routeLines_.clear();
    routes_ = 0;
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    char magic[4] = {};
    std::uint32_t version = 0, count = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&version), 4);
    in.read(reinterpret_cast<char*>(&count), 4);
    if (!in || std::memcmp(magic, "GRTE", 4) != 0 || version != 1 || count > 100000) return false;

    constexpr float kStep = 6.0f;      // m entre deux points du tracé lissé
    constexpr float kEndFade = 40.0f;  // m : pas de méandre au départ et à l'arrivée (jonctions)
    for (std::uint32_t r = 0; r < count; ++r) {
        std::uint32_t kind = 0, n = 0;
        in.read(reinterpret_cast<char*>(&kind), 4);
        in.read(reinterpret_cast<char*>(&n), 4);
        if (!in || n > 100000) return false;
        std::vector<Point> points(n);
        in.read(reinterpret_cast<char*>(points.data()), static_cast<std::streamsize>(n * sizeof(Point)));
        if (!in) return false;
        if (n < 2) continue;
        const float half = 0.5f * (kind == 1 ? settings.roadWidth : settings.trailWidth);

        // Tracé lissé : un point tous les ~6 m.
        std::vector<Point> curve;
        for (std::uint32_t i = 0; i + 1 < n; ++i) {
            const Point p0 = points[i == 0 ? 0 : i - 1], p1 = points[i], p2 = points[i + 1];
            const Point p3 = points[std::min(i + 2, n - 1)];
            const float length = std::hypot(p2.x - p1.x, p2.z - p1.z);
            const int steps = std::max(1, static_cast<int>(std::ceil(length / kStep)));
            for (int s = 0; s < steps; ++s) curve.push_back(catmullRom(p0, p1, p2, p3, static_cast<float>(s) / steps));
        }
        curve.push_back(points[n - 1]);

        // Méandres : chaque point glisse de côté selon un bruit lu à sa
        // place (deux routes qui se croisent glissent pareil), nul aux bouts.
        std::vector<float> along(curve.size(), 0.0f);
        for (size_t i = 1; i < curve.size(); ++i) {
            along[i] = along[i - 1] + std::hypot(curve[i].x - curve[i - 1].x, curve[i].z - curve[i - 1].z);
        }
        const float total = along.back();
        std::vector<Point> moved(curve.size());
        for (size_t i = 0; i < curve.size(); ++i) {
            const Point a = curve[i == 0 ? 0 : i - 1], b = curve[std::min(i + 1, curve.size() - 1)];
            float tx = b.x - a.x, tz = b.z - a.z;
            const float len = std::max(std::hypot(tx, tz), 1e-4f);
            tx /= len;
            tz /= len;
            const float fade = smooth01(std::min(along[i], total - along[i]) / kEndFade);
            const float side = (fbm(curve[i].x * 0.012f, curve[i].z * 0.012f, seed + 77U, 2) - 0.5f) * 3.0f *
                               settings.wiggle * fade;
            moved[i] = Point{curve[i].x - tz * side, curve[i].z + tx * side};
        }
        for (size_t i = 0; i + 1 < moved.size(); ++i) {
            segments_.push_back(Segment{moved[i].x, moved[i].z, moved[i + 1].x, moved[i + 1].z, half});
        }
        Route line;
        line.halfWidth = half;
        line.kind = static_cast<int>(kind);
        for (const Point& p : moved) {
            line.x.push_back(p.x);
            line.z.push_back(p.z);
        }
        routeLines_.push_back(std::move(line));
        ++routes_;
    }
    if (segments_.empty()) return false;

    // Grille : chaque segment est inscrit dans les cases que couvre sa
    // boîte, élargie de sa demi-largeur.
    float minX = segments_[0].ax, maxX = minX, minZ = segments_[0].az, maxZ = minZ;
    for (const Segment& s : segments_) {
        minX = std::min({minX, s.ax, s.bx});
        maxX = std::max({maxX, s.ax, s.bx});
        minZ = std::min({minZ, s.az, s.bz});
        maxZ = std::max({maxZ, s.az, s.bz});
    }
    x0_ = minX - kCell;
    z0_ = minZ - kCell;
    columns_ = static_cast<int>(std::ceil((maxX - x0_) / kCell)) + 2;
    rows_ = static_cast<int>(std::ceil((maxZ - z0_) / kCell)) + 2;
    const size_t cells = static_cast<size_t>(columns_) * rows_;
    auto range = [&](const Segment& s, int& i0, int& i1, int& j0, int& j1) {
        const float m = s.half + 1.0f;
        i0 = std::clamp(static_cast<int>((std::min(s.ax, s.bx) - m - x0_) / kCell), 0, columns_ - 1);
        i1 = std::clamp(static_cast<int>((std::max(s.ax, s.bx) + m - x0_) / kCell), 0, columns_ - 1);
        j0 = std::clamp(static_cast<int>((std::min(s.az, s.bz) - m - z0_) / kCell), 0, rows_ - 1);
        j1 = std::clamp(static_cast<int>((std::max(s.az, s.bz) + m - z0_) / kCell), 0, rows_ - 1);
    };
    std::vector<std::uint32_t> counts(cells + 1, 0);
    for (const Segment& s : segments_) {
        int i0, i1, j0, j1;
        range(s, i0, i1, j0, j1);
        for (int j = j0; j <= j1; ++j) {
            for (int i = i0; i <= i1; ++i) ++counts[static_cast<size_t>(j) * columns_ + i];
        }
    }
    cellStart_.assign(cells + 1, 0);
    for (size_t c = 0; c < cells; ++c) cellStart_[c + 1] = cellStart_[c] + counts[c];
    cellItems_.resize(cellStart_[cells]);
    std::vector<std::uint32_t> fill(cellStart_.begin(), cellStart_.end() - 1);
    for (size_t k = 0; k < segments_.size(); ++k) {
        int i0, i1, j0, j1;
        range(segments_[k], i0, i1, j0, j1);
        for (int j = j0; j <= j1; ++j) {
            for (int i = i0; i <= i1; ++i) cellItems_[fill[static_cast<size_t>(j) * columns_ + i]++] = static_cast<std::uint32_t>(k);
        }
    }
    return true;
}

float RoadNetwork::at(float x, float z) const {
    if (segments_.empty()) return 0.0f;
    const int i = static_cast<int>(std::floor((x - x0_) / kCell));
    const int j = static_cast<int>(std::floor((z - z0_) / kCell));
    if (i < 0 || j < 0 || i >= columns_ || j >= rows_) return 0.0f;
    const size_t c = static_cast<size_t>(j) * columns_ + i;
    float best = 0.0f;
    for (std::uint32_t k = cellStart_[c]; k < cellStart_[c + 1]; ++k) {
        const Segment& s = segments_[cellItems_[k]];
        const float dx = s.bx - s.ax, dz = s.bz - s.az;
        const float len2 = dx * dx + dz * dz;
        const float t = len2 > 0.0f ? std::clamp(((x - s.ax) * dx + (z - s.az) * dz) / len2, 0.0f, 1.0f) : 0.0f;
        const float d = std::hypot(x - (s.ax + dx * t), z - (s.az + dz * t));
        // Même profil que les sentiers : plein au milieu, bord progressif.
        best = std::max(best, 1.0f - smooth01((d - s.half * 0.6f) / (s.half * 0.8f)));
    }
    return best;
}

}  // namespace world
