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

constexpr float kStep = 6.0f;   // m entre deux points de la courbe lissée

// Fait contourner les routes et les places par une rivière. Azgaar fait
// passer ses routes et ses rivières par les mêmes centres de cellules : sans
// cela, des routes dans le lit, des ponts en biais, des sources au milieu
// d'une place. Chaque point `at` peut glisser le long de sa normale
// (`side` : l'écart voulu, m ; puis l'écart choisi), par voies de kLane m. La
// suite d'écarts la moins chère est cherchée de proche en proche
// (programmation dynamique) : un mètre de rivière trop près d'une route
// coûte 1 ; quitter l'écart voulu et tourner court coûtent un peu. La rivière
// passe donc un carrefour du côté où elle coupe le moins de routes, et les
// coupe à peu près droit. `latest` : jusqu'où la source peut descendre (m)
// pour ne pas naître sur une route (0 : départ fixe) ; `joined` : le dernier
// point ne bouge pas (confluent). Renvoie le premier point gardé.
size_t avoidRoads(const std::vector<Point>& at, const std::vector<Point>& normal, const std::vector<float>& along,
                  const std::vector<float>& half, float latest, bool joined, const RiverNetwork::Room& room,
                  std::vector<float>& side) {
    constexpr int kMid = 20, kLanes = 2 * kMid + 1, kTurn = 8;   // voies, voies franchies au plus entre deux points
    constexpr float kLane = 1.5f, kSide = kMid * kLane;
    constexpr float kKeep = 2.5f;         // m entre la berge et le bord d'une route
    constexpr float kSpringRoom = 6.0f;   // m entre une source et le bord d'une route
    constexpr float kNever = 1e9f;
    const size_t n = at.size();
    std::vector<float> near(n * kLanes, 0.0f), cost(n * kLanes, kNever);
    std::vector<int> from(n * kLanes, -1);   // voie du point d'avant ; -1 : la rivière part d'ici
    for (size_t i = 0; i < n; ++i) {
        const float need = half[i] + kKeep, reach = std::max(need, kSpringRoom);
        const bool busy = room(at[i].x, at[i].z, kSide + reach) < kSide + reach;
        const float bend = 0.01f * (1.0f + half[i] * half[i] / 8.0f);   // une rivière large tourne moins court
        for (int b = 0; b < kLanes; ++b) {
            const float offset = static_cast<float>(b - kMid) * kLane;
            const float free = busy ? room(at[i].x + normal[i].x * offset, at[i].z + normal[i].z * offset, reach) : reach;
            const size_t here = i * kLanes + static_cast<size_t>(b);
            near[here] = std::clamp((need - free) / 1.5f, 0.0f, 1.0f) + 0.1f * std::min(free, 0.0f) * std::min(free, 0.0f);   // au milieu d'une place, bien plus
            float best = kNever;
            if (i == 0 || along[i] <= latest) {
                best = latest > 0.0f ? 0.02f * along[i] + 20.0f * (1.0f - std::max(free, 0.0f) / reach) * (free < kSpringRoom ? 1.0f : 0.0f) : 0.0f;
            }
            for (int a = std::max(b - kTurn, 0); i > 0 && a <= std::min(b + kTurn, kLanes - 1); ++a) {
                const size_t before = (i - 1) * kLanes;
                const float across = static_cast<float>(b - a) * kLane;
                const size_t middle = static_cast<size_t>((a + b) / 2);
                const float tight = 0.25f * (near[before + static_cast<size_t>(a)] + near[before + middle] +
                                             near[i * kLanes + middle] + near[here]);
                const float turn = across - (side[i] - side[i - 1]);
                const float c = cost[before + static_cast<size_t>(a)] + tight * std::hypot(along[i] - along[i - 1], across) + bend * turn * turn;
                if (c >= best) continue;
                best = c;
                from[here] = a;
            }
            const float away = offset - side[i];
            cost[here] = best + 0.001f * kStep * away * away;
        }
    }
    int lane = kMid;
    const float* last = &cost[(n - 1) * kLanes];
    if (!joined) lane = static_cast<int>(std::min_element(last, last + kLanes) - last);
    size_t i = n - 1;
    for (;; --i) {
        const float offset = static_cast<float>(lane - kMid) * kLane;
        if (std::fabs(offset - side[i]) > 0.5f * kLane) side[i] = offset;   // sinon l'écart voulu, exact
        lane = from[i * kLanes + static_cast<size_t>(lane)];
        if (lane < 0 || i == 0) break;
    }
    return i;
}

}  // namespace

float RiverNetwork::roughness(float halfWidth) {
    return std::min(0.45f * halfWidth, 0.6f);
}

float RiverNetwork::bankNoise(float x, float z) const {
    // Même calcul dans shaders/water.fs (bankNoise) : l'eau dessinée suit la
    // même berge que le sol. seed_ + 1201 : la graine shoreSeed du shader.
    return 1.2f * valueNoise(x * 0.45f, z * 0.45f, seed_ + 1201U + 311U) + 0.8f * valueNoise(x * 1.1f, z * 1.1f, seed_ + 1201U + 421U) - 1.0f;
}

bool RiverNetwork::load(const std::string& file, const RiverSettings& settings, std::uint32_t seed,
                        const std::function<float(float, float)>& height,
                        const std::function<bool(float, float)>& inWater, const Room& room) {
    settings_ = settings;
    seed_ = seed;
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

    // Rivières d'Azgaar : largeurs (m) et centres de cellules.
    struct Raw {
        float source = 0.0f, mouth = 0.0f;
        std::vector<Point> points;
        int parent = -1;             // rivière où elle se jette (-1 : mer, lac)
        float latest = 320.0f;       // m : jusqu'où sa source peut descendre
        size_t end = 0;              // point de la rivière rejointe
    };
    std::vector<Raw> raw;
    for (std::uint32_t r = 0; r < count; ++r) {
        float sourceWidth = 0.0f, mouthWidth = 0.0f;
        std::uint32_t n = 0;
        in.read(reinterpret_cast<char*>(&sourceWidth), 4);
        in.read(reinterpret_cast<char*>(&mouthWidth), 4);
        in.read(reinterpret_cast<char*>(&n), 4);
        if (!in || n > 100000) return false;
        Raw river;
        river.points.resize(n);
        in.read(reinterpret_cast<char*>(river.points.data()), static_cast<std::streamsize>(n * sizeof(Point)));
        if (!in) return false;
        if (n < 2) continue;
        river.source = std::min(settings.sourceMin + settings.sourceScale * sourceWidth, settings.widthMax);
        river.mouth = std::clamp(settings.mouthMin + settings.mouthScale * mouthWidth, river.source, settings.widthMax);
        raw.push_back(std::move(river));
    }
    if (raw.empty()) return false;

    // Affluents : ils finissent sur un point d'une autre rivière (deux qui
    // finissent ensemble : la plus large est la rivière, l'autre l'affluent).
    for (size_t r = 0; r < raw.size(); ++r) {
        const Point end = raw[r].points.back();
        for (size_t o = 0; o < raw.size() && raw[r].parent < 0; ++o) {
            if (o == r) continue;
            const std::vector<Point>& p = raw[o].points;
            float along = 0.0f;
            for (size_t k = 0; k < p.size(); ++k) {
                if (k > 0) along += std::hypot(p[k].x - p[k - 1].x, p[k].z - p[k - 1].z);
                if (std::hypot(p[k].x - end.x, p[k].z - end.z) > 0.5f) continue;
                const bool together = k + 1 == p.size();
                if (together && (raw[o].mouth < raw[r].mouth || (raw[o].mouth == raw[r].mouth && o > r))) continue;
                raw[r].parent = static_cast<int>(o);
                raw[o].latest = std::min(raw[o].latest, along - 60.0f);
                break;
            }
        }
    }
    // Les rivières rejointes d'abord : leurs affluents finissent sur elles.
    std::vector<size_t> order;
    std::vector<char> listed(raw.size(), 0);
    for (size_t r = 0; r < raw.size(); ++r) {
        std::vector<size_t> chain;
        for (int k = static_cast<int>(r); k >= 0 && !listed[static_cast<size_t>(k)]; k = raw[static_cast<size_t>(k)].parent) {
            listed[static_cast<size_t>(k)] = 1;
            chain.push_back(static_cast<size_t>(k));
        }
        order.insert(order.end(), chain.rbegin(), chain.rend());
    }

    constexpr float kEndFade = 60.0f;   // m : pas de méandre aux extrémités
    constexpr float kJoin = 80.0f;      // m : un affluent se raccorde sur cette longueur
    constexpr float kSpring = 70.0f;    // m : la source s'élargit depuis un filet d'eau
    rivers_.resize(raw.size());
    for (const size_t r : order) {
        const std::vector<Point>& points = raw[r].points;
        const size_t n = points.size();
        const Polyline* parent = raw[r].parent >= 0 ? &rivers_[static_cast<size_t>(raw[r].parent)] : nullptr;
        Polyline& line = rivers_[r];

        // Courbe lissée ; un affluent la finit sur l'axe de la rivière rejointe.
        std::vector<Point> curve;
        for (size_t i = 0; i + 1 < n; ++i) {
            const Point p0 = points[i == 0 ? 0 : i - 1], p1 = points[i], p2 = points[i + 1];
            const Point p3 = points[std::min(i + 2, n - 1)];
            const float length = std::hypot(p2.x - p1.x, p2.z - p1.z);
            const int steps = std::max(1, static_cast<int>(std::ceil(length / kStep)));
            for (int s = 0; s < steps; ++s) curve.push_back(catmullRom(p0, p1, p2, p3, static_cast<float>(s) / steps));
        }
        curve.push_back(points[n - 1]);
        const auto lengths = [](const std::vector<Point>& c) {
            std::vector<float> along(c.size(), 0.0f);
            for (size_t i = 1; i < c.size(); ++i) along[i] = along[i - 1] + std::hypot(c[i].x - c[i - 1].x, c[i].z - c[i - 1].z);
            return along;
        };
        const auto normals = [](const std::vector<Point>& c) {
            std::vector<Point> out(c.size());
            for (size_t i = 0; i < c.size(); ++i) {
                const Point a = c[i == 0 ? 0 : i - 1], b = c[std::min(i + 1, c.size() - 1)];
                const float len = std::max(std::hypot(b.x - a.x, b.z - a.z), 1e-4f);
                out[i] = Point{-(b.z - a.z) / len, (b.x - a.x) / len};
            }
            return out;
        };
        std::vector<float> along = lengths(curve);
        if (parent != nullptr) {
            const Point end = curve.back();
            float best = 1e9f;
            for (size_t k = 0; k < parent->x.size(); ++k) {
                const float d = std::hypot(parent->x[k] - end.x, parent->z[k] - end.z);
                if (d >= best) continue;
                best = d;
                raw[r].end = k;
            }
            const float dx = parent->x[raw[r].end] - end.x, dz = parent->z[raw[r].end] - end.z;
            for (size_t i = 0; i < curve.size(); ++i) {
                const float w = smooth01(1.0f - (along.back() - along[i]) / kJoin);
                curve[i].x += dx * w;
                curve[i].z += dz * w;
            }
            along = lengths(curve);
        }
        float total = std::max(along.back(), 1.0f);
        line.spring = !inWater(curve[0].x, curve[0].z);
        const auto widthAt = [&](float s) { return raw[r].source + (raw[r].mouth - raw[r].source) * s / total; };

        // Méandres voulus (plus amples pour les rivières larges), puis
        // contournement des routes.
        const std::vector<Point> normal = normals(curve);
        std::vector<float> half(curve.size()), side(curve.size());
        for (size_t i = 0; i < curve.size(); ++i) {
            half[i] = 0.5f * widthAt(along[i]);
            const float fade = smooth01(std::min(along[i], total - along[i]) / kEndFade);
            side[i] = (fbm(curve[i].x * 0.008f, curve[i].z * 0.008f, seed + 131U, 2) - 0.5f) * 3.0f * settings.meander *
                      (0.6f + 0.1f * half[i]) * fade;
            // Petits détours (~25 m) : aucune berge toute droite.
            side[i] += (valueNoise(curve[i].x * 0.04f, curve[i].z * 0.04f, seed + 177U) - 0.5f) * std::min(5.0f + 2.0f * half[i], 11.0f) * fade;
        }
        const size_t first = avoidRoads(curve, normal, along, half, line.spring ? std::min(raw[r].latest, 0.5f * total) : 0.0f,
                                        parent != nullptr, room, side);
        std::vector<Point> bed;
        for (size_t i = first; i < curve.size(); ++i) bed.push_back(Point{curve[i].x + normal[i].x * side[i], curve[i].z + normal[i].z * side[i]});
        // Coins arrondis : un lissage, puis un point au quart et aux trois
        // quarts de chaque segment (Chaikin) ; un point tous les ~3 m.
        const std::vector<Point> sharp = bed;
        for (size_t i = 1; i + 1 < bed.size(); ++i) {
            bed[i] = Point{0.25f * (sharp[i - 1].x + sharp[i + 1].x) + 0.5f * sharp[i].x, 0.25f * (sharp[i - 1].z + sharp[i + 1].z) + 0.5f * sharp[i].z};
        }
        std::vector<Point> fine{bed.front()};
        for (size_t i = 0; i + 1 < bed.size(); ++i) {
            for (const float t : {0.25f, 0.75f}) fine.push_back(Point{bed[i].x + (bed[i + 1].x - bed[i].x) * t, bed[i].z + (bed[i + 1].z - bed[i].z) * t});
        }
        fine.push_back(bed.back());
        // Source : un bassin de 2 à 3,5 m, d'où sort un filet d'eau qui
        // s'élargit sur kSpring m (points serrés sur les premiers mètres).
        along = lengths(fine);
        total = std::max(along.back(), 1.0f);
        constexpr float kPoolStep = 0.6f, kPoolEnd = 4.2f;
        const float pool = 1.0f + 0.75f * unitFloat(hash2(static_cast<int>(r), 17, seed));
        const auto add = [&](Point p, float s) {
            float h = 0.5f * widthAt(s) * (0.82f + 0.36f * valueNoise(p.x * 0.05f, p.z * 0.05f, seed + 191U));
            h = std::min(h, 0.5f * settings.widthMax);
            if (line.spring) {
                h = std::max(0.3f, h * (0.08f + 0.92f * smooth01(s / std::min(kSpring, 0.5f * total))));
                h += std::max(pool - h, 0.0f) * (1.0f - smooth01(s / (2.0f * pool)));
            }
            line.x.push_back(p.x);
            line.z.push_back(p.z);
            line.halfWidth.push_back(h);
        };
        size_t from = 0;
        if (line.spring) {
            for (float s = 0.0f; s < std::min(kPoolEnd, 0.5f * total); s += kPoolStep) {
                while (from + 2 < fine.size() && along[from + 1] < s) ++from;
                const float t = std::clamp((s - along[from]) / std::max(along[from + 1] - along[from], 1e-4f), 0.0f, 1.0f);
                add(Point{fine[from].x + (fine[from + 1].x - fine[from].x) * t, fine[from].z + (fine[from + 1].z - fine[from].z) * t}, s);
            }
            while (from < fine.size() && along[from] < std::min(kPoolEnd, 0.5f * total)) ++from;
        }
        for (size_t i = from; i < fine.size(); ++i) add(fine[i], along[i]);
        // Un affluent n'est pas plus large que la rivière rejointe.
        if (parent != nullptr) {
            const float most = parent->halfWidth[raw[r].end];
            float left = 0.0f;
            for (size_t i = line.x.size(); i-- > 0;) {
                if (i + 1 < line.x.size()) left += std::hypot(line.x[i + 1] - line.x[i], line.z[i + 1] - line.z[i]);
                if (line.halfWidth[i] > most) line.halfWidth[i] = most + (line.halfWidth[i] - most) * smooth01(left / kJoin);
            }
        }
        // Niveau : terrain sous l'axe, jamais plus haut que plus en amont,
        // un peu en dessous (berge) ; pas sous la mer.
        float lowest = 1e9f;
        for (size_t i = 0; i < line.x.size(); ++i) {
            lowest = std::min(lowest, height(line.x[i], line.z[i]));
            line.level.push_back(std::max(lowest - settings.drop, 0.0f));
        }
    }
    // Confluents, même niveau : la rivière descend jusqu'à un affluent plus
    // bas qu'elle (affluents des affluents d'abord), en pente douce depuis
    // l'amont ; puis chaque affluent finit au niveau de sa rivière.
    for (size_t k = order.size(); k-- > 0;) {
        const Raw& river = raw[order[k]];
        if (river.parent < 0) continue;
        Polyline& parent = rivers_[static_cast<size_t>(river.parent)];
        const float level = rivers_[order[k]].level.back();
        for (size_t i = river.end; i < parent.x.size(); ++i) parent.level[i] = std::min(parent.level[i], level);
        float up = 0.0f;
        for (size_t i = river.end; i-- > 0 && up < 200.0f;) {
            up += std::hypot(parent.x[i + 1] - parent.x[i], parent.z[i + 1] - parent.z[i]);
            parent.level[i] = std::min(parent.level[i], level + 0.05f * up);
        }
    }
    for (const size_t r : order) {
        if (raw[r].parent < 0) continue;
        Polyline& line = rivers_[r];
        const float level = rivers_[static_cast<size_t>(raw[r].parent)].level[raw[r].end];
        float left = 0.0f;
        for (size_t i = line.x.size(); i-- > 0;) {
            if (i + 1 < line.x.size()) left += std::hypot(line.x[i + 1] - line.x[i], line.z[i + 1] - line.z[i]);
            line.level[i] = level + (line.level[i] - level) * smooth01(left / kJoin);
        }
    }
    for (const Polyline& line : rivers_) {
        for (size_t i = 0; i + 1 < line.x.size(); ++i) {
            segments_.push_back(Segment{line.x[i], line.z[i], line.x[i + 1], line.z[i + 1], line.halfWidth[i],
                                        line.halfWidth[i + 1], line.level[i], line.level[i + 1]});
        }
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
    bool found = false, near = false;
    float noise = 0.0f;   // calculé une fois, si une rivière est assez près
    for (std::uint32_t k = cellStart_[c]; k < cellStart_[c + 1]; ++k) {
        const Segment& s = segments_[cellItems_[k]];
        const float dx = s.bx - s.ax, dz = s.bz - s.az;
        const float len2 = dx * dx + dz * dz;
        const float t = len2 > 0.0f ? std::clamp(((x - s.ax) * dx + (z - s.az) * dz) / len2, 0.0f, 1.0f) : 0.0f;
        const float d = std::hypot(x - (s.ax + dx * t), z - (s.az + dz * t));
        const float half = s.halfA + (s.halfB - s.halfA) * t;
        if (half - d < -reach - 0.6f) continue;   // 0,6 : la plus grande irrégularité
        if (!near) noise = bankNoise(x, z);
        near = true;
        const float inside = half - d + roughness(half) * noise;
        if (inside < -reach || inside <= hit.signedDistance) continue;
        hit.signedDistance = inside;
        hit.halfWidth = half;
        hit.level = s.levelA + (s.levelB - s.levelA) * t;
        found = true;
    }
    return found;
}

float RiverNetwork::carve(float x, float z, float height) const {
    if (segments_.empty()) return height;
    const int i = static_cast<int>(std::floor((x - x0_) / kCell));
    const int j = static_cast<int>(std::floor((z - z0_) / kCell));
    if (i < 0 || j < 0 || i >= columns_ || j >= rows_) return height;
    const size_t c = static_cast<size_t>(j) * columns_ + i;
    const float bank = std::max(settings_.bank, 0.1f);
    float result = height;
    bool found = false;   // dans l'eau, le niveau même au-dessus du relief (comme avant)
    bool near = false;
    float noise = 0.0f;
    for (std::uint32_t k = cellStart_[c]; k < cellStart_[c + 1]; ++k) {
        const Segment& s = segments_[cellItems_[k]];
        const float dx = s.bx - s.ax, dz = s.bz - s.az;
        const float len2 = dx * dx + dz * dz;
        const float t = len2 > 0.0f ? std::clamp(((x - s.ax) * dx + (z - s.az) * dz) / len2, 0.0f, 1.0f) : 0.0f;
        const float half = s.halfA + (s.halfB - s.halfA) * t;
        float inside = half - std::hypot(x - (s.ax + dx * t), z - (s.az + dz * t));
        if (inside < -bank - 0.6f) continue;
        if (!near) noise = bankNoise(x, z);
        near = true;
        inside += roughness(half) * noise;
        if (inside < -bank) continue;
        const float level = s.levelA + (s.levelB - s.levelA) * t;
        const float u = std::min(-inside / bank, 1.0f);
        const float here = inside >= 0.0f ? level : height <= level ? height : level + (height - level) * u * u * (3.0f - 2.0f * u);
        result = found ? std::min(result, here) : here;
        found = true;
    }
    return result;
}

}  // namespace world
