#include "world/rivers.h"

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

bool RiverNetwork::load(const std::string& file, const RiverSettings& settings, std::uint32_t seed,
                        const std::function<float(float, float)>& height,
                        const std::function<bool(float, float)>& inWater) {
    settings_ = settings;
    rivers_.clear();
    segments_.clear();
    cellStart_.clear();
    cellItems_.clear();
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    char magic[4] = {};
    std::uint32_t version = 0, count = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&version), 4);
    in.read(reinterpret_cast<char*>(&count), 4);
    if (!in || std::memcmp(magic, "GRIV", 4) != 0 || version != 1 || count > 100000) return false;

    constexpr float kStep = 6.0f;       // m entre deux points du tracé lissé
    constexpr float kEndFade = 60.0f;   // m : pas de méandre aux extrémités
    constexpr float kSpring = 70.0f;    // m : la source s'élargit depuis un filet d'eau
    for (std::uint32_t r = 0; r < count; ++r) {
        float sourceWidth = 0.0f, mouthWidth = 0.0f;
        std::uint32_t n = 0;
        in.read(reinterpret_cast<char*>(&sourceWidth), 4);
        in.read(reinterpret_cast<char*>(&mouthWidth), 4);
        in.read(reinterpret_cast<char*>(&n), 4);
        if (!in || n > 100000) return false;
        std::vector<Point> points(n);
        in.read(reinterpret_cast<char*>(points.data()), static_cast<std::streamsize>(n * sizeof(Point)));
        if (!in) return false;
        if (n < 2) continue;
        const float source = std::min(settings.sourceMin + settings.sourceScale * sourceWidth, settings.widthMax);
        const float mouth = std::clamp(settings.mouthMin + settings.mouthScale * mouthWidth, source, settings.widthMax);

        // Tracé lissé.
        std::vector<Point> curve;
        for (std::uint32_t i = 0; i + 1 < n; ++i) {
            const Point p0 = points[i == 0 ? 0 : i - 1], p1 = points[i], p2 = points[i + 1];
            const Point p3 = points[std::min(i + 2, n - 1)];
            const float length = std::hypot(p2.x - p1.x, p2.z - p1.z);
            const int steps = std::max(1, static_cast<int>(std::ceil(length / kStep)));
            for (int s = 0; s < steps; ++s) curve.push_back(catmullRom(p0, p1, p2, p3, static_cast<float>(s) / steps));
        }
        curve.push_back(points[n - 1]);
        std::vector<float> along(curve.size(), 0.0f);
        for (size_t i = 1; i < curve.size(); ++i) {
            along[i] = along[i - 1] + std::hypot(curve[i].x - curve[i - 1].x, curve[i].z - curve[i - 1].z);
        }
        const float total = std::max(along.back(), 1.0f);

        // Méandres (plus amples pour les rivières larges) et largeur.
        Polyline line;
        line.spring = !inWater(curve[0].x, curve[0].z);
        for (size_t i = 0; i < curve.size(); ++i) {
            const Point a = curve[i == 0 ? 0 : i - 1], b = curve[std::min(i + 1, curve.size() - 1)];
            float tx = b.x - a.x, tz = b.z - a.z;
            const float len = std::max(std::hypot(tx, tz), 1e-4f);
            tx /= len;
            tz /= len;
            // Source : la rivière naît d'un filet d'eau qui s'élargit sur
            // kSpring m. Sans cela, elle commençait d'un coup à sa pleine
            // largeur, et le bout arrondi du lit (creusé, compté comme de
            // l'eau) dépassait l'eau, qui s'arrête net : tache sombre.
            const float spring = line.spring ? 0.08f + 0.92f * smooth01(along[i] / std::min(kSpring, 0.5f * total)) : 1.0f;
            const float width = (source + (mouth - source) * along[i] / total) * spring;
            const float fade = smooth01(std::min(along[i], total - along[i]) / kEndFade);
            const float amplitude = settings.meander * (0.6f + 0.05f * width);
            const float side = (fbm(curve[i].x * 0.008f, curve[i].z * 0.008f, seed + 131U, 2) - 0.5f) * 3.0f * amplitude * fade;
            line.x.push_back(curve[i].x - tz * side);
            line.z.push_back(curve[i].z + tx * side);
            line.halfWidth.push_back(0.5f * width);
        }
        // Niveau : terrain sous l'axe, jamais plus haut que plus en amont,
        // un peu en dessous (berge) ; pas sous la mer.
        float lowest = 1e9f;
        for (size_t i = 0; i < line.x.size(); ++i) {
            lowest = std::min(lowest, height(line.x[i], line.z[i]));
            line.level.push_back(std::max(lowest - settings.drop, 0.0f));
        }
        for (size_t i = 0; i + 1 < line.x.size(); ++i) {
            segments_.push_back(Segment{line.x[i], line.z[i], line.x[i + 1], line.z[i + 1], line.halfWidth[i],
                                        line.halfWidth[i + 1], line.level[i], line.level[i + 1]});
        }
        rivers_.push_back(std::move(line));
    }
    if (segments_.empty()) return false;

    // Grille : chaque segment dans les cases que couvre sa boîte, élargie de
    // sa demi-largeur, de la berge et d'une marge pour les recherches.
    maxReach_ = settings.widthMax * 0.5f + settings.bank + 8.0f;
    float minX = segments_[0].ax, maxX = minX, minZ = segments_[0].az, maxZ = minZ;
    for (const Segment& s : segments_) {
        minX = std::min({minX, s.ax, s.bx});
        maxX = std::max({maxX, s.ax, s.bx});
        minZ = std::min({minZ, s.az, s.bz});
        maxZ = std::max({maxZ, s.az, s.bz});
    }
    x0_ = minX - maxReach_ - kCell;
    z0_ = minZ - maxReach_ - kCell;
    columns_ = static_cast<int>(std::ceil((maxX + maxReach_ - x0_) / kCell)) + 2;
    rows_ = static_cast<int>(std::ceil((maxZ + maxReach_ - z0_) / kCell)) + 2;
    const size_t cells = static_cast<size_t>(columns_) * rows_;
    auto range = [&](const Segment& s, int& i0, int& i1, int& j0, int& j1) {
        const float m = std::max(s.halfA, s.halfB) + settings.bank + 8.0f;
        i0 = std::clamp(static_cast<int>((std::min(s.ax, s.bx) - m - x0_) / kCell), 0, columns_ - 1);
        i1 = std::clamp(static_cast<int>((std::max(s.ax, s.bx) + m - x0_) / kCell), 0, columns_ - 1);
        j0 = std::clamp(static_cast<int>((std::min(s.az, s.bz) - m - z0_) / kCell), 0, rows_ - 1);
        j1 = std::clamp(static_cast<int>((std::max(s.az, s.bz) + m - z0_) / kCell), 0, rows_ - 1);
    };
    std::vector<std::uint32_t> counts(cells, 0);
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

bool RiverNetwork::query(float x, float z, float reach, RiverHit& hit) const {
    if (segments_.empty()) return false;
    const int i = static_cast<int>(std::floor((x - x0_) / kCell));
    const int j = static_cast<int>(std::floor((z - z0_) / kCell));
    if (i < 0 || j < 0 || i >= columns_ || j >= rows_) return false;
    const size_t c = static_cast<size_t>(j) * columns_ + i;
    bool found = false;
    for (std::uint32_t k = cellStart_[c]; k < cellStart_[c + 1]; ++k) {
        const Segment& s = segments_[cellItems_[k]];
        const float dx = s.bx - s.ax, dz = s.bz - s.az;
        const float len2 = dx * dx + dz * dz;
        const float t = len2 > 0.0f ? std::clamp(((x - s.ax) * dx + (z - s.az) * dz) / len2, 0.0f, 1.0f) : 0.0f;
        const float d = std::hypot(x - (s.ax + dx * t), z - (s.az + dz * t));
        const float half = s.halfA + (s.halfB - s.halfA) * t;
        const float inside = half - d;
        if (inside < -reach || inside <= hit.signedDistance) continue;
        hit.signedDistance = inside;
        hit.distance = d;
        hit.halfWidth = half;
        hit.level = s.levelA + (s.levelB - s.levelA) * t;
        found = true;
    }
    return found;
}

}  // namespace world
