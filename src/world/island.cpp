#include "world/island.h"

#include "world/angles.h"
#include "world/noise.h"
#include "world/rivers.h"
#include "world/roads.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <utility>

namespace world {

namespace {
constexpr float kCoastNoise = 0.35f;   // amplitude des caps et des baies
constexpr float kBeachStart = 0.86f;   // distance (en rayons) où l'herbe cède au sable
constexpr float kLandHeight = 20.0f;   // Azgaar : la terre commence à 20
constexpr float kHeightFactor = 600.0f;   // terrain.bin : hauteur Azgaar x 600

// Remplissage de proche en proche : chaque case inconnue (255) d'une grille de
// largeur w prend la valeur de la case connue la plus proche. queue : les cases
// connues.
void spread(std::vector<std::uint8_t>& grid, std::vector<std::int32_t>& queue, int w, int h) {
    for (size_t head = 0; head < queue.size(); ++head) {
        const std::int32_t k = queue[head];
        const int x = k % w, y = k / w;
        const std::int32_t next[4] = {x > 0 ? k - 1 : -1, x + 1 < w ? k + 1 : -1, y > 0 ? k - w : -1, y + 1 < h ? k + w : -1};
        for (std::int32_t n : next) {
            if (n < 0 || grid[static_cast<size_t>(n)] != 255) continue;
            grid[static_cast<size_t>(n)] = grid[static_cast<size_t>(k)];
            queue.push_back(n);
        }
    }
}

// Transformée en distance exacte (Felzenszwalb et Huttenlocher), une ligne :
// d[q] = min sur p de (q - p)² + f[p]. f = 0 sur les cases « cibles », très
// grand ailleurs.
void distance1d(const double* f, int n, double* d, int* v, double* z) {
    int k = 0;
    v[0] = 0;
    z[0] = -std::numeric_limits<double>::infinity();
    z[1] = std::numeric_limits<double>::infinity();
    for (int q = 1; q < n; ++q) {
        double s = ((f[q] + double(q) * q) - (f[v[k]] + double(v[k]) * v[k])) / (2.0 * q - 2.0 * v[k]);
        while (s <= z[k]) {
            --k;
            s = ((f[q] + double(q) * q) - (f[v[k]] + double(v[k]) * v[k])) / (2.0 * q - 2.0 * v[k]);
        }
        ++k;
        v[k] = q;
        z[k] = s;
        z[k + 1] = std::numeric_limits<double>::infinity();
    }
    k = 0;
    for (int q = 0; q < n; ++q) {
        while (z[k + 1] < q) ++k;
        d[q] = double(q - v[k]) * (q - v[k]) + f[v[k]];
    }
}

// Distance (en cases) de chaque case à la plus proche case où target est vrai.
std::vector<float> distanceTo(const std::vector<std::uint8_t>& target, int w, int h) {
    constexpr double kFar = 1e20;
    const int n = std::max(w, h);
    std::vector<double> f(static_cast<size_t>(n)), d(static_cast<size_t>(n)), z(static_cast<size_t>(n) + 1);
    std::vector<int> v(static_cast<size_t>(n));
    std::vector<double> grid(static_cast<size_t>(w) * h);
    for (int x = 0; x < w; ++x) {   // colonnes
        for (int y = 0; y < h; ++y) f[static_cast<size_t>(y)] = target[static_cast<size_t>(y) * w + x] ? 0.0 : kFar;
        distance1d(f.data(), h, d.data(), v.data(), z.data());
        for (int y = 0; y < h; ++y) grid[static_cast<size_t>(y) * w + x] = d[static_cast<size_t>(y)];
    }
    std::vector<float> out(static_cast<size_t>(w) * h);
    for (int y = 0; y < h; ++y) {   // lignes
        const double* row = &grid[static_cast<size_t>(y) * w];
        distance1d(row, w, d.data(), v.data(), z.data());
        for (int x = 0; x < w; ++x) out[static_cast<size_t>(y) * w + x] = static_cast<float>(std::sqrt(d[static_cast<size_t>(x)]));
    }
    return out;
}
}  // namespace

Island::Island(float radius, std::uint32_t seed) : radius_(radius), seed_(seed) {
    hill_.enabled = false;
    bodies_.push_back(WaterBody{0.0f, bounds()});   // île de test : la mer seulement
}

bool Island::loadMap(const std::string& terrainFile, const MapSettings& settings) {
    std::ifstream in(terrainFile, std::ios::binary);
    if (!in) return false;
    char magic[4] = {};
    std::uint32_t version = 0, w = 0, h = 0;
    float cell = 0.0f, x0 = 0.0f, z0 = 0.0f;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&version), 4);
    in.read(reinterpret_cast<char*>(&w), 4);
    in.read(reinterpret_cast<char*>(&h), 4);
    in.read(reinterpret_cast<char*>(&cell), 4);
    in.read(reinterpret_cast<char*>(&x0), 4);
    in.read(reinterpret_cast<char*>(&z0), 4);
    if (!in || std::memcmp(magic, "GMAP", 4) != 0 || (version != 1 && version != 2) || w < 2 || h < 2 || w > 20000 ||
        h > 20000 || cell <= 0.0f) {
        return false;
    }
    const size_t count = static_cast<size_t>(w) * h;
    std::vector<std::uint16_t> raw(count);
    auto grid = std::make_shared<MapGrid>();
    grid->water.resize(count);
    grid->biome.resize(count);
    in.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(count * 2));
    in.read(reinterpret_cast<char*>(grid->water.data()), static_cast<std::streamsize>(count));
    in.read(reinterpret_cast<char*>(grid->biome.data()), static_cast<std::streamsize>(count));
    if (!in) return false;
    // Version 2 : niveau de la surface de chaque lac (hauteur Azgaar).
    std::vector<float> lakeSurfaces;
    if (version >= 2) {
        std::uint32_t lakeCount = 0;
        in.read(reinterpret_cast<char*>(&lakeCount), 4);
        if (in && lakeCount < 256) {
            lakeSurfaces.resize(lakeCount);
            in.read(reinterpret_cast<char*>(lakeSurfaces.data()), static_cast<std::streamsize>(lakeCount * 4));
            if (!in) lakeSurfaces.clear();
        }
    }
    grid->w = static_cast<int>(w);
    grid->h = static_cast<int>(h);
    grid->cell = cell;
    grid->x0 = x0;
    grid->z0 = z0;

    // Hauteurs en mètres : 0 sur la côte, verticalScale à 100 (Azgaar).
    grid->height.resize(count);
    const float curve = std::max(settings.heightCurve, 0.1f);
    for (size_t i = 0; i < count; ++i) {
        const float hz = static_cast<float>(raw[i]) / kHeightFactor;
        const float t = std::clamp((hz - kLandHeight) / (100.0f - kLandHeight), 0.0f, 1.0f);
        grid->height[i] = grid->water[i] == 0 ? settings.verticalScale * std::pow(t, curve) : 0.0f;
    }

    // Distance à la côte : distance (exacte) entre centres de cases jusqu'à
    // la case la plus proche de l'autre nature ; la côte passe à mi-chemin.
    std::vector<std::uint8_t> isWater(count), isLand(count);
    for (size_t i = 0; i < count; ++i) {
        isWater[i] = grid->water[i] != 0;
        isLand[i] = grid->water[i] == 0;
    }
    const std::vector<float> toWater = distanceTo(isWater, grid->w, grid->h);
    const std::vector<float> toLand = distanceTo(isLand, grid->w, grid->h);
    grid->distance.resize(count);
    for (size_t i = 0; i < count; ++i) {
        grid->distance[i] = isWater[i] ? (toLand[i] - 0.5f) * cell : -(toWater[i] - 0.5f) * cell;
    }

    // Biomes : l'eau et les cases de terre sans biome (0 = « Marine »,
    // côte lissée par l'import) reçoivent celui de la terre la plus proche
    // (parcours en largeur depuis toutes les cases connues). Ainsi, un point
    // déplacé par le bruit des frontières tombe toujours sur un biome de terre.
    {
        constexpr std::uint8_t kUnknown = 255;
        std::vector<std::uint8_t>& biome = grid->biome;
        std::vector<std::int32_t> queue;
        queue.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            if (grid->water[i] == 0 && biome[i] != 0 && biome[i] != kUnknown) queue.push_back(static_cast<std::int32_t>(i));
            else biome[i] = kUnknown;
        }
        spread(biome, queue, grid->w, grid->h);
        for (std::uint8_t& b : biome) {
            if (b == kUnknown) b = 0;   // carte sans terre
        }
    }

    // Étendues d'eau : la mer (0) et chaque lac (eau = 2 + k : lac k + 1).
    // Niveau d'un lac : sa surface dans Azgaar (terrain.bin version 2),
    // sinon la plus basse des cases de terre qui le bordent. Le fond du lac
    // est à ce niveau (le joueur s'y enfonce comme dans la mer, selon la
    // distance à la rive) ; la rive descend jusqu'à lui (mapHeight).
    std::vector<WaterBody> bodies(1);
    {
        const int gw = grid->w, gh = grid->h;
        int lakes = 0;
        for (std::uint8_t v : grid->water) lakes = std::max(lakes, static_cast<int>(v) - 1);
        bodies.resize(static_cast<size_t>(lakes) + 1);
        std::vector<float> lowest(bodies.size(), std::numeric_limits<float>::infinity());
        std::vector<int> ix0(bodies.size(), gw), iz0(bodies.size(), gh), ix1(bodies.size(), -1), iz1(bodies.size(), -1);
        grid->body.assign(count, 255);
        for (int y = 0; y < gh; ++y) {
            for (int x = 0; x < gw; ++x) {
                const size_t k = static_cast<size_t>(y) * gw + x;
                const int v = grid->water[k];
                if (v == 0) continue;
                const int id = v == 1 ? 0 : v - 1;
                grid->body[k] = static_cast<std::uint8_t>(id);
                if (id == 0) continue;
                ix0[id] = std::min(ix0[id], x);
                iz0[id] = std::min(iz0[id], y);
                ix1[id] = std::max(ix1[id], x);
                iz1[id] = std::max(iz1[id], y);
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= gw || ny >= gh) continue;
                        const size_t n = static_cast<size_t>(ny) * gw + nx;
                        if (grid->water[n] == 0) lowest[id] = std::min(lowest[id], grid->height[n]);
                    }
                }
            }
        }
        const float margin = settings.lakeShore + 32.0f;
        bodies[0].bounds = Bounds{x0, z0, x0 + static_cast<float>(gw) * cell, z0 + static_cast<float>(gh) * cell};
        for (size_t id = 1; id < bodies.size(); ++id) {
            bodies[id].level = std::isfinite(lowest[id]) ? lowest[id] : 0.0f;
            if (id - 1 < lakeSurfaces.size()) {
                const float t = std::clamp((lakeSurfaces[id - 1] - kLandHeight) / (100.0f - kLandHeight), 0.0f, 1.0f);
                bodies[id].level = settings.verticalScale * std::pow(t, curve);
            }
            if (ix1[id] < 0) continue;   // numéro sans case
            bodies[id].bounds = Bounds{x0 + static_cast<float>(ix0[id]) * cell - margin, z0 + static_cast<float>(iz0[id]) * cell - margin,
                                       x0 + static_cast<float>(ix1[id] + 1) * cell + margin,
                                       z0 + static_cast<float>(iz1[id] + 1) * cell + margin};
        }
        // Surface des lacs à leur niveau ; la terre reçoit l'étendue d'eau la
        // plus proche (parcours en largeur), pour adoucir les rives.
        std::vector<std::int32_t> queue;
        queue.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            if (grid->body[i] == 255) continue;
            grid->height[i] = bodies[grid->body[i]].level;
            queue.push_back(static_cast<std::int32_t>(i));
        }
        spread(grid->body, queue, grid->w, grid->h);
        for (std::uint8_t& b : grid->body) {
            if (b == 255) b = 0;   // carte sans eau
        }
    }
    bodies_ = std::move(bodies);

    map_ = grid;
    mapSettings_ = settings;
    hill_.enabled = false;
    return true;
}

void Island::setBiomes(std::vector<BiomeSettings> biomes, const BiomeSettings& fallback) {
    biomes_ = std::move(biomes);
    biomeFallback_ = fallback;
}

const BiomeSettings& Island::biome(int id) const {
    if (id < 0 || static_cast<size_t>(id) >= biomes_.size()) return biomeFallback_;
    return biomes_[static_cast<size_t>(id)];
}

BiomeMix Island::biomeMix(float x, float z) const {
    BiomeMix mix;
    if (!map_) return mix;
    // Point déplacé par un bruit lisse (écart typique ~15 m, jusqu'à ~45 m) :
    // les frontières des cellules d'Azgaar (polygones) deviennent sinueuses.
    constexpr float kWarpScale = 0.012f;   // 1/m
    constexpr float kWarp = 150.0f;        // m par unité de bruit
    const float wx = x + (fbm(x * kWarpScale, z * kWarpScale, seed_ + 901U, 3) - 0.5f) * kWarp;
    const float wz = z + (fbm(x * kWarpScale, z * kWarpScale, seed_ + 1907U, 3) - 0.5f) * kWarp;
    // Interpolation entre les centres des 4 cases voisines.
    const MapGrid& g = *map_;
    const float fx = std::clamp((wx - g.x0) / g.cell - 0.5f, 0.0f, static_cast<float>(g.w - 1) - 0.001f);
    const float fz = std::clamp((wz - g.z0) / g.cell - 0.5f, 0.0f, static_cast<float>(g.h - 1) - 0.001f);
    const int i = static_cast<int>(fx), j = static_cast<int>(fz);
    const float tx = fx - static_cast<float>(i), tz = fz - static_cast<float>(j);
    const size_t k = static_cast<size_t>(j) * g.w + i;
    const int ids[4] = {g.biome[k], g.biome[k + 1], g.biome[k + g.w], g.biome[k + g.w + 1]};
    const float weights[4] = {(1.0f - tx) * (1.0f - tz), tx * (1.0f - tz), (1.0f - tx) * tz, tx * tz};
    for (int c = 0; c < 4; ++c) {
        int slot = 0;
        while (slot < mix.count && mix.id[slot] != ids[c]) ++slot;
        if (slot == mix.count) {
            mix.id[slot] = ids[c];
            mix.weight[slot] = 0.0f;
            ++mix.count;
        }
        mix.weight[slot] += weights[c];
    }
    return mix;
}

int Island::biomeAt(float x, float z) const {
    const BiomeMix mix = biomeMix(x, z);
    if (mix.count == 0) return -1;
    int best = 0;
    for (int c = 1; c < mix.count; ++c) {
        if (mix.weight[c] > mix.weight[best]) best = c;
    }
    return mix.id[best];
}

BiomeSettings Island::biomeSettingsAt(float x, float z) const {
    return blend(biomeMix(x, z));
}

BiomeSettings Island::blend(const BiomeMix& mix) const {
    if (mix.count == 0) {
        BiomeSettings out = biomeFallback_;
        out.species.clear();
        return out;
    }
    BiomeSettings out;
    out.forest = out.trees = out.rocks = out.lone = 0.0f;
    float best = -1.0f;
    for (int c = 0; c < mix.count; ++c) {
        const BiomeSettings& b = biome(mix.id[c]);
        const float w = mix.weight[c];
        out.forest += w * b.forest;
        out.trees += w * b.trees;
        out.rocks += w * b.rocks;
        out.lone += w * b.lone;
        if (w > best) {
            best = w;
            out.ground = b.ground;
        }
    }
    return out;
}

float Island::MapGrid::sample(const std::vector<float>& grid, float x, float z, float outside) const {
    const float fx = (x - x0) / cell - 0.5f;
    const float fz = (z - z0) / cell - 0.5f;
    if (fx < -1.0f || fz < -1.0f || fx > static_cast<float>(w) || fz > static_cast<float>(h)) return outside;
    const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, w - 2);
    const int j = std::clamp(static_cast<int>(std::floor(fz)), 0, h - 2);
    const float tx = std::clamp(fx - static_cast<float>(i), 0.0f, 1.0f);
    const float tz = std::clamp(fz - static_cast<float>(j), 0.0f, 1.0f);
    const size_t k = static_cast<size_t>(j) * w + i;
    const float a = grid[k] + (grid[k + 1] - grid[k]) * tx;
    const float b = grid[k + w] + (grid[k + w + 1] - grid[k + w]) * tx;
    return a + (b - a) * tz;
}

Island::MapView Island::mapView() const {
    MapView v;
    if (!map_) return v;
    v.w = map_->w;
    v.h = map_->h;
    v.cell = map_->cell;
    v.x0 = map_->x0;
    v.z0 = map_->z0;
    v.height = map_->height.data();
    v.distance = map_->distance.data();
    v.water = map_->water.data();
    v.biome = map_->biome.data();
    return v;
}

size_t Island::MapGrid::cellAt(float x, float z) const {
    const int i = std::clamp(static_cast<int>(std::floor((x - x0) / cell)), 0, w - 1);
    const int j = std::clamp(static_cast<int>(std::floor((z - z0) / cell)), 0, h - 1);
    return static_cast<size_t>(j) * w + i;
}

int Island::mapBody(float x, float z) const {
    return map_->body[map_->cellAt(x, z)];
}

int Island::waterBodyAt(float x, float z) const {
    return map_ ? mapBody(x, z) : 0;
}

float Island::waterLevelAt(float x, float z) const {
    if (rivers_) {
        RiverHit hit;
        if (rivers_->query(x, z, 0.0f, hit) && hit.signedDistance >= 0.0f && seaCoastDistance(x, z) < hit.signedDistance) {
            return hit.level;
        }
    }
    const int id = waterBodyAt(x, z);
    return id >= 0 && static_cast<size_t>(id) < bodies_.size() ? bodies_[static_cast<size_t>(id)].level : 0.0f;
}

float Island::mapHeight(float x, float z) const {
    float base = map_->sample(map_->height, x, z, 0.0f);
    const float d = seaCoastDistance(x, z);   // mer et lacs (pas les rivières : creusées à part)
    // Mer et lacs : la terre descend doucement jusqu'au niveau de l'eau sur
    // la bande lakeShore (les cases d'Azgaar sont grossières : sans cela, la
    // rive serait un talus) ; dans l'eau, sol au niveau de l'eau. Sans cela,
    // sur une côte raide, le sol interpolé entre une case de terre haute et
    // une case de mer restait au-dessus de l'eau sur plusieurs mètres (côte
    // ondulée du moteur comprise) : le relief opaque cachait l'eau (bande noire).
    const int body = mapBody(x, z);
    if (-d < mapSettings_.lakeShore) {
        const float level = bodies_[static_cast<size_t>(body)].level;
        const float s = std::clamp(-d / std::max(mapSettings_.lakeShore, 0.1f), 0.0f, 1.0f);
        base = level + (std::max(base, level) - level) * s * s * (3.0f - 2.0f * s);
    }
    // Bosses du moteur (quelques mètres sur ~35 m), nulles sur la côte pour
    // que le rivage reste au niveau de l'eau.
    const float t = std::clamp(-d / 25.0f, 0.0f, 1.0f);
    const float fade = t * t * (3.0f - 2.0f * t);
    return base + mapSettings_.detail * fade * fbm(x * 0.03f, z * 0.03f, seed_ + 333U, 3);
}

float Island::shoreWiggle(float x, float z) const {
    // Les côtes d'Azgaar suivent les bords de ses cellules (lignes droites
    // de ~200 m) : un bruit déplace la côte de quelques mètres (shoreNoise au
    // plus, ondulations de 15 à 60 m), mer et lacs. Même calcul dans
    // shaders/water.fs (shoreWiggle), pour que l'eau suive la même côte.
    if (!map_ || mapSettings_.shoreNoise <= 0.0f) return 0.0f;
    return (fbm(x * 0.03f, z * 0.03f, seed_ + 1201U, 3) - 0.5f) * 2.0f * mapSettings_.shoreNoise;
}

float Island::smoothCoastDistance(float x, float z) const {
    if (map_) return map_->sample(map_->distance, x, z, 1000.0f);
    return (coastMetric(x, z) - 1.0f) * radius_;
}

float Island::seaCoastDistance(float x, float z) const {
    // Loin de la côte (> 4 amplitudes), bruit inutile : tout ce qui lit la
    // distance est déjà saturé (masque de l'eau, rives, bosses...).
    const float raw = map_->sample(map_->distance, x, z, 1000.0f);
    if (std::fabs(raw) > 4.0f * mapSettings_.shoreNoise + 2.0f) return raw;
    return raw + shoreWiggle(x, z);
}

// Les rivières ne comptent dans coastDistance qu'à cette distance de la
// berge (m) : au-delà, la valeur saute à la distance à la mer.
constexpr float kRiverReach = 8.0f;

float Island::coastDistance(float x, float z) const {
    if (map_) {
        // Mer et lacs, puis rivières : l'eau la plus « à l'intérieur ».
        const float sea = seaCoastDistance(x, z);
        RiverHit hit;
        if (rivers_ && rivers_->query(x, z, kRiverReach, hit)) return std::max(sea, hit.signedDistance);
        return sea;
    }
    return (coastMetric(x, z) - 1.0f) * radius_;
}

bool Island::loadRivers(const std::string& file, const RiverSettings& settings, const std::vector<PlaceArea>& places) {
    rivers_.reset();
    if (!map_ || !settings.enabled) return false;
    // Ronds à contourner, en plus des routes, triés d'ouest en est : la place
    // d'une ville et les maisons qui l'entourent (8 m), presque toute la
    // clairière d'un autre lieu (ses murs, ses tentes), les carrefours (là où
    // une route finit).
    struct Disc {
        float x, z, radius;
    };
    std::vector<Disc> discs;
    for (const PlaceArea& p : places) discs.push_back({p.x, p.z, p.site == Site::Town ? p.plaza + 8.0f : 0.9f * p.radius});
    static const std::vector<RoadNetwork::Route> kNoRoutes;
    for (const RoadNetwork::Route& r : roads_ ? roads_->routes() : kNoRoutes) {
        discs.push_back({r.x.front(), r.z.front(), 8.0f});
        discs.push_back({r.x.back(), r.z.back(), 8.0f});
    }
    std::sort(discs.begin(), discs.end(), [](const Disc& a, const Disc& b) { return a.x < b.x; });
    float widest = 0.0f;
    for (const Disc& d : discs) widest = std::max(widest, d.radius);
    const auto room = [&](float x, float z, float reach) {
        float best = roads_ ? roads_->gap(x, z, reach) : reach;
        const auto first = std::lower_bound(discs.begin(), discs.end(), x - reach - widest, [](const Disc& d, float v) { return d.x < v; });
        for (auto d = first; d != discs.end() && d->x < x + reach + widest; ++d) best = std::min(best, std::hypot(x - d->x, z - d->z) - d->radius);
        return best;
    };
    auto network = std::make_shared<RiverNetwork>();
    if (!network->load(file, settings, seed_, [this](float x, float z) { return mapHeight(x, z); },
                       [this](float x, float z) { return seaCoastDistance(x, z) > 0.0f; }, room)) {
        return false;
    }
    rivers_ = network;
    return true;
}

float Bridge::length() const {
    return std::hypot(bx - ax, bz - az);
}

float Bridge::deckHeight(float t) const {
    t = std::clamp(t, 0.0f, 1.0f);
    return ya + (yb - ya) * t + arch * std::sin(3.14159265f * t);
}

void Island::buildBridges() {
    bridges_.reset();
    auto list = std::make_shared<std::vector<Bridge>>();
    static const std::vector<RoadNetwork::Route> kNoRoutes;
    // Chaque route est parcourue mètre par mètre : un passage dans une
    // rivière (pas la mer ni un lac) de moins de 45 m devient un pont, qui
    // déborde de 2,5 m sur chaque berge. Hauteur : celle du sol aux deux
    // bouts, avec une bosse qui le fait passer à 0,9 m au moins au-dessus
    // de l'eau.
    constexpr float kStep = 1.0f, kMargin = 2.5f, kMaxRun = 45.0f, kClearance = 0.9f;
    for (const RoadNetwork::Route& route : roads_ && rivers_ ? roads_->routes() : kNoRoutes) {
        const size_t n = route.x.size();
        if (n < 2) continue;
        std::vector<float> along(n, 0.0f);
        for (size_t i = 1; i < n; ++i) along[i] = along[i - 1] + std::hypot(route.x[i] - route.x[i - 1], route.z[i] - route.z[i - 1]);
        const float total = along.back();
        size_t seg = 0;
        auto pointAt = [&](float s, float& x, float& z) {
            s = std::clamp(s, 0.0f, total);
            while (seg + 2 < n && along[seg + 1] < s) ++seg;
            while (seg > 0 && along[seg] > s) --seg;
            const float span = std::max(along[seg + 1] - along[seg], 1e-4f);
            const float t = std::clamp((s - along[seg]) / span, 0.0f, 1.0f);
            x = route.x[seg] + (route.x[seg + 1] - route.x[seg]) * t;
            z = route.z[seg] + (route.z[seg + 1] - route.z[seg]) * t;
        };
        bool inside = false, carried = false;   // carried : un pont déjà posé porte tout le passage
        float entry = 0.0f, level = 0.0f;
        for (float s = 0.0f; s <= total + kStep; s += kStep) {
            float x, z;
            pointAt(s, x, z);
            RiverHit hit;
            const bool wet = s <= total && rivers_->query(x, z, 0.0f, hit) && hit.signedDistance >= 0.0f &&
                             seaCoastDistance(x, z) < 0.0f;
            if (wet) {
                if (!inside) {
                    inside = carried = true;
                    entry = s;
                    level = hit.level;
                }
                carried = carried && onDeck(*list, x, z, nullptr);
                level = std::max(level, hit.level);
                continue;
            }
            if (!inside) continue;
            inside = false;
            if (carried || s - entry > kMaxRun) continue;
            // Route en biais : chaque bout recule jusqu'à ce que ses deux
            // coins soient sur la terre ferme.
            Bridge b;
            b.halfWidth = route.halfWidth + 0.6f;
            float from = entry - kMargin, to = s + kMargin;
            for (int tries = 0; tries < 20; ++tries) {
                pointAt(from, b.ax, b.az);
                pointAt(to, b.bx, b.bz);
                const float length = std::max(b.length(), 0.1f);
                const float sideX = (b.az - b.bz) / length * b.halfWidth, sideZ = (b.bx - b.ax) / length * b.halfWidth;
                const auto wetEnd = [&](float ex, float ez) {
                    return std::max(coastDistance(ex + sideX, ez + sideZ), coastDistance(ex - sideX, ez - sideZ)) > -0.5f;
                };
                const bool wetA = wetEnd(b.ax, b.az), wetB = wetEnd(b.bx, b.bz);
                if (!wetA && !wetB) break;
                if (wetA) from -= 0.5f;
                if (wetB) to += 0.5f;
            }
            if (b.length() < 2.0f) continue;
            b.ya = heightAt(b.ax, b.az) + 0.05f;
            b.yb = heightAt(b.bx, b.bz) + 0.05f;
            b.arch = std::max(0.0f, level + kClearance - 0.5f * (b.ya + b.yb));
            list->push_back(b);
        }
    }
    // Quais : un par port, là où la mer (ou un lac) est la plus proche du
    // centre : 3 m sur la rive, 16 m sur l'eau libre, tablier à 0,8 m
    // au-dessus de l'eau. Port sur une rivière (pas de mer à portée) : un
    // ponton jusqu'au tiers de la rivière. Pas de quai si la rive est une
    // falaise. La rive est la première eau après au moins 3 m de terre (le
    // centre d'une ville peut être au bord de l'eau).
    constexpr float kOnLand = 3.0f, kOut = 16.0f, kDeck = 0.8f;
    static const std::vector<PlaceArea> kNoPlaces;
    for (const PlaceArea& a : map_ ? places() : kNoPlaces) {
        if (!a.port) continue;
        float best = 1e9f;
        Bridge pier;
        for (int pass = 0; pass < 2 && best == 1e9f; ++pass) {
            const bool river = pass == 1;   // seulement si aucune mer
            auto water = [&](float x, float z) { return river ? coastDistance(x, z) : seaCoastDistance(x, z); };
            for (int k = 0; k < 72; ++k) {
                const float angle = static_cast<float>(k) * 0.0872665f;   // 5°
                const float dx = std::cos(angle), dz = std::sin(angle);
                float shore = -1.0f, land = 0.0f;
                for (float r = 0.0f; r <= a.radius + 60.0f && shore < 0.0f; r += 1.0f) {
                    if (water(a.x + dx * r, a.z + dz * r) < 0.0f) land += 1.0f;
                    else if (land >= kOnLand) shore = r;
                    else land = 0.0f;
                }
                if (shore < 0.0f || shore >= best) continue;
                float out = kOut;
                if (river) {   // jusqu'au tiers de la largeur (la distance à la rive croît jusqu'au milieu)
                    float r = shore, deepest = water(a.x + dx * r, a.z + dz * r);
                    while (r < shore + 40.0f) {
                        const float next = water(a.x + dx * (r + 0.5f), a.z + dz * (r + 0.5f));
                        if (next <= deepest) break;
                        deepest = next;
                        r += 0.5f;
                    }
                    out = std::min(kOut, 0.66f * (r - shore));
                    if (out < 2.5f) continue;
                }
                const float lx = a.x + dx * (shore - kOnLand), lz = a.z + dz * (shore - kOnLand);
                const float wx = a.x + dx * (shore + out), wz = a.z + dz * (shore + out);
                if (coastDistance(lx, lz) > -1.0f || water(wx, wz) < (river ? 1.0f : 3.0f)) continue;
                bool open = true;
                for (float r = shore + 1.0f; r <= shore + out && open; r += 1.0f) open = water(a.x + dx * r, a.z + dz * r) >= 0.0f;
                const float level = waterLevelAt(wx, wz), ground = heightAt(lx, lz);
                if (!open || ground < level - 0.2f || ground - level > 2.5f) continue;
                pier = Bridge{};
                pier.ax = lx;
                pier.az = lz;
                pier.bx = wx;
                pier.bz = wz;
                pier.halfWidth = river ? 1.0f : 1.3f;
                pier.ya = std::max(ground + 0.05f, level + 0.3f);
                pier.yb = level + kDeck;
                pier.pier = true;
                best = shore;
            }
        }
        if (best < 1e9f) list->push_back(pier);
    }
    if (!list->empty()) bridges_ = list;
}

const std::vector<Bridge>& Island::bridges() const {
    static const std::vector<Bridge> kNone;
    return bridges_ ? *bridges_ : kNone;
}

bool Island::bridgeAt(float x, float z, float* deckY) const {
    return bridges_ && onDeck(*bridges_, x, z, deckY);
}

bool Island::onDeck(const std::vector<Bridge>& bridges, float x, float z, float* deckY) {
    for (const Bridge& b : bridges) {
        const float dx = b.bx - b.ax, dz = b.bz - b.az;
        const float len2 = dx * dx + dz * dz;
        const float t = ((x - b.ax) * dx + (z - b.az) * dz) / len2;
        if (t < 0.0f || t > 1.0f) continue;
        const float side = std::fabs((x - b.ax) * dz - (z - b.az) * dx) / std::sqrt(len2);
        if (side > b.halfWidth) continue;
        if (deckY) *deckY = b.deckHeight(t);
        return true;
    }
    return false;
}

float Island::carveRivers(float x, float z, float height) const {
    // Lit de la rivière au niveau de l'eau (comme le fond des lacs : le
    // joueur s'enfonce selon la distance à la berge) ; berge en pente douce
    // jusqu'au terrain. Seulement vers le bas : une vallée plus basse que
    // l'eau reste telle quelle.
    return rivers_->carve(x, z, height);
}

float Island::beachWidth() const {
    return map_ ? mapSettings_.beach : (1.0f - kBeachStart) * radius_;
}

Bounds Island::bounds() const {
    if (map_) return Bounds{map_->x0, map_->z0, map_->x0 + map_->w * map_->cell, map_->z0 + map_->h * map_->cell};
    const float r = radius_ * 1.4f;
    return Bounds{-r, -r, r, r};
}

float Island::maxHeight() const {
    if (map_) return mapSettings_.verticalScale;
    return hill_.enabled ? hill_.height * 1.15f : 0.0f;
}

namespace {
float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
}  // namespace

void Island::setHill(const HillSettings& hill, float originX, float originZ) {
    hill_ = hill;
    hill_.enabled = hill.enabled && hill.radius > 0.5f && hill.height > 0.05f;
    hillX_ = originX + hill.offsetX;
    hillZ_ = originZ + hill.offsetZ;
    rampAngle_ = hill.rampDirection * kPi / 180.0f;
    reach_ = hill.radius * (1.0f + hill.roughness) + std::max(hill.rampLength, hill.cliffWidth) + 0.5f;
}

const std::vector<std::uint16_t>* Island::PlaceIndex::at(float x, float z) const {
    const int i = static_cast<int>(std::floor((x - x0) / 128.0f));
    const int j = static_cast<int>(std::floor((z - z0) / 128.0f));
    if (i < 0 || j < 0 || i >= columns || j >= rows) return nullptr;
    const std::vector<std::uint16_t>& list = cells[static_cast<size_t>(j) * columns + i];
    return list.empty() ? nullptr : &list;
}

void Island::setPlaces(std::vector<PlaceArea> places) {
    places_.reset();
    if (places.empty() || places.size() > 65535) return;
    auto index = std::make_shared<PlaceIndex>();
    // Sol aplani à la hauteur du terrain au centre du lieu.
    for (PlaceArea& p : places) p.height = map_ ? mapHeight(p.x, p.z) : heightAt(p.x, p.z);
    float x0 = places[0].x, x1 = x0, z0 = places[0].z, z1 = z0, rmax = 0.0f;
    for (const PlaceArea& p : places) {
        x0 = std::min(x0, p.x);
        x1 = std::max(x1, p.x);
        z0 = std::min(z0, p.z);
        z1 = std::max(z1, p.z);
        rmax = std::max(rmax, p.radius);
    }
    index->x0 = x0 - rmax - 128.0f;
    index->z0 = z0 - rmax - 128.0f;
    index->columns = static_cast<int>(std::ceil((x1 - index->x0 + rmax) / 128.0f)) + 2;
    index->rows = static_cast<int>(std::ceil((z1 - index->z0 + rmax) / 128.0f)) + 2;
    index->cells.resize(static_cast<size_t>(index->columns) * index->rows);
    for (size_t k = 0; k < places.size(); ++k) {
        const PlaceArea& p = places[k];
        const int i0 = static_cast<int>(std::floor((p.x - p.radius - index->x0) / 128.0f));
        const int i1 = static_cast<int>(std::floor((p.x + p.radius - index->x0) / 128.0f));
        const int j0 = static_cast<int>(std::floor((p.z - p.radius - index->z0) / 128.0f));
        const int j1 = static_cast<int>(std::floor((p.z + p.radius - index->z0) / 128.0f));
        for (int j = std::max(j0, 0); j <= std::min(j1, index->rows - 1); ++j) {
            for (int i = std::max(i0, 0); i <= std::min(i1, index->columns - 1); ++i) {
                index->cells[static_cast<size_t>(j) * index->columns + i].push_back(static_cast<std::uint16_t>(k));
            }
        }
    }
    index->areas = std::move(places);
    places_ = index;
}

const std::vector<PlaceArea>& Island::places() const {
    static const std::vector<PlaceArea> kNone;
    return places_ ? places_->areas : kNone;
}

float Island::placeClearing(float x, float z) const {
    if (!places_) return 0.0f;
    const std::vector<std::uint16_t>* list = places_->at(x, z);
    if (!list) return 0.0f;
    float best = 0.0f;
    for (std::uint16_t k : *list) {
        const PlaceArea& p = places_->areas[k];
        const float d = std::hypot(x - p.x, z - p.z);
        best = std::max(best, 1.0f - smooth((d - p.radius * 0.8f) / (p.radius * 0.2f)));
    }
    return best;
}

bool Island::pavedAt(float x, float z) const {
    if (!places_) return false;
    const std::vector<std::uint16_t>* list = places_->at(x, z);
    if (!list) return false;
    for (std::uint16_t k : *list) {
        const PlaceArea& p = places_->areas[k];
        if (p.paved && std::hypot(x - p.x, z - p.z) < p.radius * 0.95f) return true;
    }
    return false;
}

float Island::flattenPlaces(float x, float z, float height) const {
    const std::vector<std::uint16_t>* list = places_->at(x, z);
    if (!list) return height;
    for (std::uint16_t k : *list) {
        const PlaceArea& p = places_->areas[k];
        const float d = std::hypot(x - p.x, z - p.z);
        if (d >= p.radius) continue;
        // Plat sur la moitié du rayon, puis raccord en douceur ; rien sur la
        // côte (le rivage reste au niveau de l'eau). Le raccord finit à
        // kRiverReach : plus loin, coastDistance saute (marche invisible).
        float w = 1.0f - smooth((d - p.radius * 0.5f) / (p.radius * 0.5f));
        w *= smooth((-coastDistance(x, z) - 2.0f) / (kRiverReach - 2.0f));
        height += (p.height - height) * w;
    }
    return height;
}

float Island::heightAt(float x, float z) const {
    if (map_) {
        float h = mapHeight(x, z);
        if (places_) h = flattenPlaces(x, z, h);
        if (rivers_) h = carveRivers(x, z, h);
        return h;
    }
    if (!hill_.enabled) return 0.0f;
    const float dx = x - hillX_;
    const float dz = z - hillZ_;
    const float d2 = dx * dx + dz * dz;
    if (d2 >= reach_ * reach_) return 0.0f;
    const float d = std::sqrt(d2);
    // Angle autour du centre : 0 au nord, +90° à l'est.
    const float angle = std::atan2(dx, -dz);
    // Bord irrégulier : bruit lu sur un cercle (continu tout autour).
    const float edgeNoise = fbm(std::cos(angle) * 1.7f + 11.0f, std::sin(angle) * 1.7f + 5.0f, seed_ + 91U, 3) - 0.5f;
    const float edge = hill_.radius * (1.0f + 2.0f * hill_.roughness * edgeNoise);
    // Rampe : la bordure s'élargit en pente douce dans sa direction.
    const float off = std::fabs(angleDelta(angle, rampAngle_)) * 180.0f / kPi;
    const float ramp = 1.0f - smooth((off - hill_.rampSpread * 0.6f) / (hill_.rampSpread * 0.4f));
    const float width = hill_.cliffWidth + (hill_.rampLength - hill_.cliffWidth) * ramp;
    // Profil : plateau, puis descente sur `width` mètres au-delà du bord.
    const float profile = 1.0f - smooth((d - edge) / width);
    // Petites bosses sur le plateau.
    const float bumps = 1.0f + 0.12f * (fbm(x * 0.25f, z * 0.25f, seed_ + 177U, 2) - 0.5f);
    return hill_.height * profile * bumps;
}

float Island::slopeAt(float x, float z) const {
    if (!hill_.enabled && !map_) return 0.0f;
    constexpr float e = 0.08f;
    const float gx = (heightAt(x + e, z) - heightAt(x - e, z)) / (2.0f * e);
    const float gz = (heightAt(x, z + e) - heightAt(x, z - e)) / (2.0f * e);
    return std::sqrt(gx * gx + gz * gz);
}

void Island::normalAt(float x, float z, float& nx, float& ny, float& nz) const {
    constexpr float e = 0.15f;
    const float gx = (heightAt(x + e, z) - heightAt(x - e, z)) / (2.0f * e);
    const float gz = (heightAt(x, z + e) - heightAt(x, z - e)) / (2.0f * e);
    const float len = std::sqrt(gx * gx + 1.0f + gz * gz);
    nx = -gx / len;
    ny = 1.0f / len;
    nz = -gz / len;
}

float Island::pathAt(float x, float z) const {
    if (!paths_.enabled || paths_.width <= 0.0f) return 0.0f;
    if (map_) {
        // Carte : routes d'Azgaar et places des lieux.
        float v = roads_ ? roads_->at(x, z) : 0.0f;
        if (places_) {
            if (const std::vector<std::uint16_t>* list = places_->at(x, z)) {
                for (std::uint16_t k : *list) {
                    const PlaceArea& p = places_->areas[k];
                    if (p.plaza <= 0.0f) continue;
                    const float d = std::hypot(x - p.x, z - p.z);
                    v = std::max(v, 1.0f - smooth((d - p.plaza * 0.75f) / (p.plaza * 0.25f)));
                }
            }
        }
        if (v <= 0.0f || coastDistance(x, z) >= 0.0f) return 0.0f;   // pas dans l'eau
        return v;
    }
    if (coastDistance(x, z) >= 0.0f) return 0.0f;   // dans l'eau
    // Sentier = ligne où le bruit vaut 0,5. Distance (m) à cette ligne :
    // écart au niveau 0,5 divisé par la pente du bruit (largeur régulière).
    const float s = paths_.scale;
    const std::uint32_t seed = seed_ + 501U;
    constexpr float e = 0.5f;
    const float n = fbm(x * s, z * s, seed, 3);
    const float nx = fbm((x + e) * s, z * s, seed, 3);
    const float nz = fbm(x * s, (z + e) * s, seed, 3);
    const float grad = std::sqrt((nx - n) * (nx - n) + (nz - n) * (nz - n)) / e;
    const float distance = std::fabs(n - 0.5f) / std::max(grad, 1e-4f);
    const float half = 0.5f * paths_.width;
    return 1.0f - smooth((distance - half * 0.6f) / (half * 0.8f));
}

Bounds Island::terrainBounds() const {
    if (map_) return bounds();
    if (!hill_.enabled) return Bounds{};
    return Bounds{hillX_ - reach_, hillZ_ - reach_, hillX_ + reach_, hillZ_ + reach_};
}

float Island::coastMetric(float x, float z) const {
    // Distance au centre en rayons, déplacée par un bruit basse fréquence
    // (3 bosses par rayon environ) : la côte devient irrégulière.
    const float u = x / radius_;
    const float v = z / radius_;
    const float noise = fbm(u * 3.0f, v * 3.0f, seed_) - 0.5f;
    return std::sqrt(u * u + v * v) + noise * kCoastNoise;
}

Ground Island::mapGround(float x, float z, float coast, int biomeId, float ragged) const {
    if (coast >= 0.0f) return Ground::Water;
    const Ground inland = biome(biomeId).ground;
    if (inland == Ground::Snow) return Ground::Snow;   // glacier : la neige descend jusqu'à l'eau
    // Plage de largeur variable (40 % à 140 % de la largeur moyenne, par
    // taches de 25 m et de 6 m) ; ragged : un peu plus ou un peu moins large
    // (sol dessiné : une valeur par symbole, bord en dégradé et non en ligne).
    const float beach = mapSettings_.beach * (1.0f + ragged) *
                        (0.4f + 0.65f * valueNoise(x * 0.04f, z * 0.04f, seed_ + 71U) + 0.35f * valueNoise(x * 0.16f, z * 0.16f, seed_ + 72U));
    if (coast <= -beach) return inland;
    // Lacs et rivières : plages étroites (bandes de galets et de sable).
    // Sable si l'on est sur la plage de la mer (ou du lac) ou sur celle de la
    // rivière : pas de coupure là où l'eau la plus proche change.
    // (mapBody : sur la terre, numéro de l'eau la plus proche.)
    const float narrow = beach * mapSettings_.lakeBeach;
    if (seaCoastDistance(x, z) > -(mapBody(x, z) > 0 ? narrow : beach)) return Ground::Sand;
    // Ruisseau de moins de 2 m (près d'une source) : bande plus étroite
    // encore, qui s'amincit avec lui.
    RiverHit hit;
    if (rivers_ && rivers_->query(x, z, narrow, hit) && hit.signedDistance > -narrow * std::clamp(hit.halfWidth, 0.2f, 1.0f)) return Ground::Sand;
    return inland;
}

Ground Island::groundAt(float x, float z, int biomeId, float ragged) const {
    if (map_) return mapGround(x, z, coastDistance(x, z), biomeId, ragged);
    return groundAt(x, z);
}

Ground Island::groundAt(float x, float z) const {
    if (map_) {
        const float d = coastDistance(x, z);
        if (d >= 0.0f) return Ground::Water;
        return mapGround(x, z, d, biomeAt(x, z));
    }
    const float d = coastMetric(x, z);
    if (d < kBeachStart) return Ground::Grass;
    if (d < 1.0f) return Ground::Sand;
    return Ground::Water;
}

}  // namespace world
