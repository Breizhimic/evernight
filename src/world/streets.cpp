#include "world/streets.h"

#include "world/angles.h"
#include "world/island.h"
#include "world/noise.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

constexpr float kStep = 4.0f;   // m entre deux points d'une rue

struct Line {
    std::vector<float> x, z;
};

float wrapAngle(float a) {
    while (a < 0.0f) a += 2.0f * kPi;
    while (a >= 2.0f * kPi) a -= 2.0f * kPi;
    return a;
}

}  // namespace

std::vector<RoadNetwork::Route> planStreets(const Island& island, const RoadNetwork* roads, const PlaceArea& town,
                                            int tier, const TownSettings& s, const RoadSettings& widths) {
    tier = std::clamp(tier, 0, 2);
    const float cx = town.x, cz = town.z;
    const float reach = town.radius * 0.9f;   // bout des rues (la clairière s'estompe au-delà de 0,8 x son rayon)
    std::uint32_t seed = hash32(static_cast<std::uint32_t>(std::lround(cx * 3.0f)) * 0x9e3779b9U ^
                                static_cast<std::uint32_t>(std::lround(cz * 7.0f)) + 4049U);
    auto next = [&]() {
        seed = hash32(seed + 0x6d2b79f5U);
        return unitFloat(seed);
    };
    // Sol : pas dans l'eau (rivière, lac, mer), 2 m de marge.
    auto dry = [&](float x, float z) { return island.coastDistance(x, z) < -2.0f; };

    std::vector<RoadNetwork::Route> out;
    std::vector<Line> mains;   // rues où l'on branche les ruelles (routes comprises)
    auto add = [&](const Line& line, bool main) {
        if (line.x.size() < 2) return;
        RoadNetwork::Route r;
        r.x = line.x;
        r.z = line.z;
        r.halfWidth = 0.5f * (main ? widths.roadWidth * 0.9f : widths.trailWidth * 0.85f);
        r.kind = main ? 3 : 4;
        out.push_back(std::move(r));
        if (main) mains.push_back(line);
    };
    // Rue de (x, z) dans la direction a, longue au plus `length` m, qui
    // tourne doucement (bend, rad par pas, au hasard) ; s'arrête avant l'eau,
    // au bord de la ville, ou près d'une autre rue (avoid).
    std::vector<Line> placed;
    auto nearStreet = [&](float x, float z) {
        for (const Line& l : placed) {
            for (size_t i = 0; i < l.x.size(); ++i) {
                if (std::fabs(l.x[i] - x) < 7.0f && std::fabs(l.z[i] - z) < 7.0f) return true;
            }
        }
        return false;
    };
    auto walk = [&](float x, float z, float a, float length, float bend, bool avoid) {
        Line line;
        line.x.push_back(x);
        line.z.push_back(z);
        float turn = (next() - 0.5f) * 2.0f * bend;
        for (float done = kStep; done <= length; done += kStep) {
            turn += (next() - 0.5f) * bend;
            turn = std::clamp(turn, -bend, bend);
            a += turn;
            x += std::cos(a) * kStep;
            z += std::sin(a) * kStep;
            if (std::hypot(x - cx, z - cz) > reach || !dry(x, z)) break;
            if (avoid && done > 8.0f && (nearStreet(x, z) || (roads && roads->at(x, z) > 0.0f))) break;
            line.x.push_back(x);
            line.z.push_back(z);
        }
        return line;
    };

    // Routes d'Azgaar dans la ville : rues principales. Directions où
    // elles sortent (cercle à mi-rayon).
    std::vector<float> exits;
    const float ring = std::min(reach * 0.6f, 30.0f);
    if (roads) {
        for (const RoadNetwork::Route& r : roads->routes()) {
            if (r.kind > 2) continue;   // rues d'une autre ville
            Line inside;
            for (size_t i = 0; i < r.x.size(); ++i) {
                const float d = std::hypot(r.x[i] - cx, r.z[i] - cz);
                if (d < reach) {
                    inside.x.push_back(r.x[i]);
                    inside.z.push_back(r.z[i]);
                }
                if (i > 0) {
                    const float before = std::hypot(r.x[i - 1] - cx, r.z[i - 1] - cz);
                    if ((before < ring) != (d < ring)) exits.push_back(wrapAngle(std::atan2(r.z[i] - cz, r.x[i] - cx)));
                }
                if ((d >= reach || i + 1 == r.x.size()) && inside.x.size() >= 2) {
                    mains.push_back(inside);
                    placed.push_back(inside);
                    inside = Line{};
                } else if (d >= reach) {
                    inside = Line{};
                }
            }
        }
    }

    // Rues principales en plus des routes, vers les plus grands vides entre
    // les sorties.
    const int wanted = s.mainStreets[tier];
    for (int n = static_cast<int>(exits.size()); n < wanted; ++n) {
        float angle = next() * 2.0f * kPi;
        if (!exits.empty()) {
            std::sort(exits.begin(), exits.end());
            float gap = 0.0f;
            for (size_t i = 0; i < exits.size(); ++i) {
                const float a = exits[i], b = i + 1 < exits.size() ? exits[i + 1] : exits[0] + 2.0f * kPi;
                if (b - a > gap) {
                    gap = b - a;
                    angle = a + 0.5f * gap + (next() - 0.5f) * 0.3f * gap;
                }
            }
            if (gap < 0.6f) break;   // déjà des rues de tous côtés
        }
        angle = wrapAngle(angle);
        exits.push_back(angle);
        const Line street = walk(cx, cz, angle, reach, 0.05f, false);
        if (street.x.size() < 3) continue;   // l'eau tout de suite
        placed.push_back(street);
        add(street, true);
    }

    // Ruelles : branchées sur les rues principales, d'un côté puis de
    // l'autre, à peu près en travers ; plus longues dans une grande ville.
    const float laneScale = 0.6f + 0.2f * static_cast<float>(tier);
    for (const Line& street : mains) {
        float side = next() < 0.5f ? -1.0f : 1.0f;
        float along = 0.0f, nextLane = town.plaza + 8.0f + next() * 6.0f;
        for (size_t i = 1; i < street.x.size(); ++i) {
            const float dx = street.x[i] - street.x[i - 1], dz = street.z[i] - street.z[i - 1];
            const float len = std::hypot(dx, dz);
            along += len;
            if (along < nextLane || len < 1e-3f) continue;
            nextLane = along + s.laneEvery * (0.7f + 0.6f * next());
            if (std::hypot(street.x[i] - cx, street.z[i] - cz) < town.plaza + 4.0f) continue;
            const float a = std::atan2(dz, dx) + side * (0.5f * kPi + (next() - 0.5f) * 0.6f);
            side = -side;
            const float length = (s.laneMin + (s.laneMax - s.laneMin) * next()) * laneScale;
            Line lane = walk(street.x[i], street.z[i], a, length, 0.08f, true);
            if (lane.x.size() < 3) continue;
            placed.push_back(lane);
            add(lane, false);
        }
    }
    return out;
}

}  // namespace world
