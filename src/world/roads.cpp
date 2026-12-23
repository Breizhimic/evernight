#include "world/roads.h"

#include "world/noise.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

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

constexpr float kStep = 6.0f;   // m entre deux points d'un tracé

// Méandres : chaque point glisse de côté selon un bruit lu à sa place (deux
// routes qui se croisent glissent pareil), nul aux bouts.
RoadNetwork::Route meander(const std::vector<Point>& curve, const RoadSettings& settings, std::uint32_t seed) {
    constexpr float kEndFade = 40.0f;  // m : pas de méandre au départ et à l'arrivée (jonctions)
    std::vector<float> along(curve.size(), 0.0f);
    for (size_t i = 1; i < curve.size(); ++i) {
        along[i] = along[i - 1] + std::hypot(curve[i].x - curve[i - 1].x, curve[i].z - curve[i - 1].z);
    }
    RoadNetwork::Route line;
    for (size_t i = 0; i < curve.size(); ++i) {
        const Point a = curve[i == 0 ? 0 : i - 1], b = curve[std::min(i + 1, curve.size() - 1)];
        const float tx = b.x - a.x, tz = b.z - a.z, len = std::max(std::hypot(tx, tz), 1e-4f);
        const float fade = smooth01(std::min(along[i], along.back() - along[i]) / kEndFade);
        const float side = (fbm(curve[i].x * 0.012f, curve[i].z * 0.012f, seed + 77U, 2) - 0.5f) * 3.0f * settings.wiggle * fade;
        line.x.push_back(curve[i].x - tz / len * side);
        line.z.push_back(curve[i].z + tx / len * side);
    }
    return line;
}

}  // namespace

bool RoadNetwork::load(const std::string& file, const RoadSettings& settings, std::uint32_t seed) {
    segments_.clear();
    cellStart_.clear();
    cellItems_.clear();
    routeLines_.clear();
    settings_ = settings;
    seed_ = seed;
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    char magic[4] = {};
    std::uint32_t version = 0, count = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&version), 4);
    in.read(reinterpret_cast<char*>(&count), 4);
    if (!in || std::memcmp(magic, "GRTE", 4) != 0 || version != 1 || count > 100000) return false;

    for (std::uint32_t r = 0; r < count; ++r) {
        std::uint32_t kind = 0, n = 0;
        in.read(reinterpret_cast<char*>(&kind), 4);
        in.read(reinterpret_cast<char*>(&n), 4);
        if (!in || n > 100000) return false;
        std::vector<Point> points(n);
        in.read(reinterpret_cast<char*>(points.data()), static_cast<std::streamsize>(n * sizeof(Point)));
        if (!in) return false;
        if (n < 2) continue;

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

        Route line = meander(curve, settings, seed);
        line.halfWidth = 0.5f * (kind == 1 ? settings.roadWidth : settings.trailWidth);
        line.kind = static_cast<int>(kind);
        routeLines_.push_back(std::move(line));
    }
    index();
    return !segments_.empty();
}

void RoadNetwork::keepDry(const std::function<float(float, float)>& coast) {
    constexpr float kShore = 5.0f;                 // m : du milieu du chemin à l'eau
    constexpr float kLongest = 4000.0f;            // m : détour par la rive, au plus
    const auto near = [](Point a, Point b) { return std::hypot(a.x - b.x, a.z - b.z) <= 1.5f * kStep; };
    const auto towardsWater = [&](Point p) {   // unitaire
        const float gx = coast(p.x + 2.0f, p.z) - coast(p.x - 2.0f, p.z), gz = coast(p.x, p.z + 2.0f) - coast(p.x, p.z - 2.0f);
        const float len = std::max(std::hypot(gx, gz), 1e-4f);
        return Point{gx / len, gz / len};
    };
    // Ramène p à kShore m de l'eau.
    const auto toShore = [&](Point p) {
        for (int k = 0; k < 4; ++k) {
            const float off = coast(p.x, p.z) + kShore;
            const Point g = towardsWater(p);
            p = Point{p.x - g.x * off, p.z - g.z * off};
        }
        return p;
    };
    // Suit la rive depuis p, l'eau d'un côté ou de l'autre (side : ±1),
    // jusqu'à arrived ; false si c'est plus long que limit.
    const auto follow = [&](Point p, float side, float limit, const auto& arrived, std::vector<Point>& path) {
        for (path.clear(); !arrived(p); path.push_back(p)) {
            if (kStep * static_cast<float>(path.size()) > limit) return false;
            const Point g = towardsWater(p);
            p = toShore(Point{p.x - g.z * side * kStep, p.z + g.x * side * kStep});
        }
        for (int pass = 0; pass < 3; ++pass) {   // sans à-coups
            for (size_t k = 1; k + 1 < path.size(); ++k) {
                path[k] = Point{0.25f * (path[k - 1].x + path[k + 1].x) + 0.5f * path[k].x, 0.25f * (path[k - 1].z + path[k + 1].z) + 0.5f * path[k].z};
            }
        }
        return true;
    };
    std::vector<Route> kept, added;   // added, à la fin : les autres gardent leur rang
    const auto line = [](const Route& like, const std::vector<Point>& points) {
        Route r;
        r.halfWidth = like.halfWidth;
        r.kind = like.kind;
        for (const Point& p : points) {
            r.x.push_back(p.x);
            r.z.push_back(p.z);
        }
        return r;
    };
    struct End {
        Point at;
        const Route* route;
    };
    std::vector<End> ends;   // chemins coupés
    for (const Route& route : routeLines_) {
        const size_t n = route.x.size();
        const auto at = [&](size_t i) { return Point{route.x[i], route.z[i]}; };
        std::vector<std::vector<Point>> pieces(1);
        for (size_t i = 0; i < n;) {
            size_t j = i;
            bool wet = false;
            for (float c; j < n && (c = coast(route.x[j], route.z[j])) > -kShore; ++j) wet = wet || c > 0.0f;
            if (!wet) {
                for (j = std::max(j, i + 1); i < j; ++i) pieces.back().push_back(at(i));
                continue;
            }
            // De i à j - 1, trop près de l'eau. Un bout du tracé dans l'eau
            // (croisement) va à la rive : le même point pour chaque route.
            const Point a = i > 0 ? at(i - 1) : toShore(at(0)), b = j < n ? at(j) : toShore(at(n - 1));
            const float limit = std::min(3.0f * std::hypot(a.x - b.x, a.z - b.z) + 200.0f, kLongest);
            const auto there = [&](Point p) { return near(p, b); };
            std::vector<Point> left, right;
            const bool l = follow(a, 1.0f, limit, there, left), r = follow(a, -1.0f, limit, there, right);
            if (i == 0) pieces.back().push_back(a);
            if (l || r) {
                const std::vector<Point>& path = l && (!r || left.size() < right.size()) ? left : right;
                pieces.back().insert(pieces.back().end(), path.begin(), path.end());
            } else {
                pieces.emplace_back();
            }
            if (j == n) pieces.back().push_back(b);
            i = j;
        }
        bool first = true;
        for (size_t k = 0; k < pieces.size(); ++k) {
            if (pieces[k].size() < (pieces.size() > 1 ? 12U : 2U)) continue;   // coupé, moins de ~70 m : un bout de rien
            (first ? kept : added).push_back(line(route, pieces[k]));
            first = false;
            if (k > 0) ends.push_back(End{pieces[k].front(), &route});
            if (k + 1 < pieces.size()) ends.push_back(End{pieces[k].back(), &route});
        }
    }
    // Des chemins coupés se croisaient dans l'eau (îlot d'un lac) : un sentier
    // le long de la rive relie chaque bout au suivant.
    for (const End& end : ends) {
        std::vector<Point> path;
        const auto met = [&](Point p) { return std::any_of(ends.begin(), ends.end(), [&](const End& o) { return &o != &end && near(p, o.at); }); };
        if (!follow(end.at, 1.0f, kLongest, met, path) || path.size() < 2) continue;
        path.insert(path.begin(), end.at);
        added.push_back(line(*end.route, path));
    }
    kept.insert(kept.end(), std::make_move_iterator(added.begin()), std::make_move_iterator(added.end()));
    routeLines_ = std::move(kept);
    index();
}

RoadNetwork::Route RoadNetwork::trail(float ax, float az, float bx, float bz) const {
    const int steps = std::max(1, static_cast<int>(std::ceil(std::hypot(bx - ax, bz - az) / kStep)));
    std::vector<Point> curve;
    for (int k = 0; k <= steps; ++k) {
        const float t = static_cast<float>(k) / static_cast<float>(steps);
        curve.push_back(Point{ax + (bx - ax) * t, az + (bz - az) * t});
    }
    Route line = meander(curve, settings_, seed_);
    line.halfWidth = 0.5f * settings_.trailWidth;
    return line;
}

void RoadNetwork::addRoutes(std::vector<Route> routes) {
    for (Route& r : routes) {
        if (r.x.size() >= 2) routeLines_.push_back(std::move(r));
    }
    index();
}

void RoadNetwork::index() {
    segments_.clear();
    for (size_t r = 0; r < routeLines_.size(); ++r) {
        const Route& l = routeLines_[r];
        for (size_t i = 0; i + 1 < l.x.size(); ++i) segments_.push_back(Segment{l.x[i], l.z[i], l.x[i + 1], l.z[i + 1], l.halfWidth, static_cast<int>(r)});
    }
    if (segments_.empty()) return;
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
}

float RoadNetwork::gap(float x, float z, float reach) const {
    float best = reach, second = reach;   // la route la plus proche, puis une autre
    int route = -1;
    const int i0 = std::max(static_cast<int>(std::floor((x - reach - x0_) / kCell)), 0), i1 = std::min(static_cast<int>(std::floor((x + reach - x0_) / kCell)), columns_ - 1);
    const int j0 = std::max(static_cast<int>(std::floor((z - reach - z0_) / kCell)), 0), j1 = std::min(static_cast<int>(std::floor((z + reach - z0_) / kCell)), rows_ - 1);
    for (int j = j0; j <= j1; ++j) {
        for (int i = i0; i <= i1; ++i) {
            const size_t c = static_cast<size_t>(j) * columns_ + i;
            for (std::uint32_t k = cellStart_[c]; k < cellStart_[c + 1]; ++k) {
                const Segment& s = segments_[cellItems_[k]];
                const float dx = s.bx - s.ax, dz = s.bz - s.az;
                const float len2 = dx * dx + dz * dz;
                const float t = len2 > 0.0f ? std::clamp(((x - s.ax) * dx + (z - s.az) * dz) / len2, 0.0f, 1.0f) : 0.0f;
                const float d = std::hypot(x - (s.ax + dx * t), z - (s.az + dz * t)) - s.half;
                if (d < best) {
                    if (s.route != route) second = best;
                    best = d;
                    route = s.route;
                } else if (s.route != route) {
                    second = std::min(second, d);
                }
            }
        }
    }
    return best - 0.6f * std::max(6.0f - second, 0.0f);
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
