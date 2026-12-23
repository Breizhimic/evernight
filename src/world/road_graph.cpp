#include "world/road_graph.h"

#include "world/island.h"
#include "world/roads.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace world {

namespace {

float distance(RoadGraph::Point a, RoadGraph::Point b) { return std::hypot(a.x - b.x, a.z - b.z); }

}  // namespace

int RoadGraph::cellOf(float x, float z) const {
    const int cx = std::clamp(static_cast<int>((x - x0_) / kCell), 0, columns_ - 1);
    const int cz = std::clamp(static_cast<int>((z - z0_) / kCell), 0, rows_ - 1);
    return cz * columns_ + cx;
}

void RoadGraph::build(const RoadNetwork& roads) {
    nodes_.clear();
    edgeStart_.clear();
    edges_.clear();
    cellStart_.clear();
    cellItems_.clear();
    std::vector<std::uint32_t> routeOf, routeFirst;
    float x1 = -std::numeric_limits<float>::max(), z1 = x1;
    x0_ = z0_ = std::numeric_limits<float>::max();
    const std::vector<RoadNetwork::Route>& routes = roads.routes();
    for (size_t r = 0; r < routes.size(); ++r) {
        routeFirst.push_back(static_cast<std::uint32_t>(nodes_.size()));
        for (size_t i = 0; i < routes[r].x.size(); ++i) {
            const Point p{routes[r].x[i], routes[r].z[i]};
            nodes_.push_back(p);
            routeOf.push_back(static_cast<std::uint32_t>(r));
            x0_ = std::min(x0_, p.x);
            z0_ = std::min(z0_, p.z);
            x1 = std::max(x1, p.x);
            z1 = std::max(z1, p.z);
        }
    }
    if (nodes_.empty()) return;

    // Grille des nœuds (rangement en tableau unique, par case).
    columns_ = static_cast<int>((x1 - x0_) / kCell) + 1;
    rows_ = static_cast<int>((z1 - z0_) / kCell) + 1;
    const size_t n = nodes_.size();
    cellStart_.assign(static_cast<size_t>(columns_) * rows_ + 1, 0);
    for (const Point& p : nodes_) ++cellStart_[static_cast<size_t>(cellOf(p.x, p.z)) + 1];
    for (size_t c = 1; c < cellStart_.size(); ++c) cellStart_[c] += cellStart_[c - 1];
    cellItems_.resize(n);
    std::vector<std::uint32_t> fill(cellStart_.begin(), cellStart_.end() - 1);
    for (size_t i = 0; i < n; ++i) cellItems_[fill[static_cast<size_t>(cellOf(nodes_[i].x, nodes_[i].z))]++] = static_cast<std::uint32_t>(i);

    // Arêtes : le long de chaque route, puis aux croisements (le point le
    // plus proche de chaque autre route, à moins de kJoin m).
    std::vector<std::vector<std::uint32_t>> next(n);
    const auto link = [&](std::uint32_t a, std::uint32_t b) {
        next[a].push_back(b);
        next[b].push_back(a);
    };
    for (size_t r = 0; r < routes.size(); ++r) {
        for (size_t i = 1; i < routes[r].x.size(); ++i) link(routeFirst[r] + static_cast<std::uint32_t>(i) - 1, routeFirst[r] + static_cast<std::uint32_t>(i));
    }
    std::vector<std::pair<std::uint32_t, std::uint32_t>> best;   // (route, nœud) le plus proche de chaque autre route
    for (std::uint32_t a = 0; a < n; ++a) {
        best.clear();
        const int cx = static_cast<int>((nodes_[a].x - x0_) / kCell), cz = static_cast<int>((nodes_[a].z - z0_) / kCell);
        for (int j = std::max(cz - 1, 0); j <= std::min(cz + 1, rows_ - 1); ++j) {
            for (int i = std::max(cx - 1, 0); i <= std::min(cx + 1, columns_ - 1); ++i) {
                const size_t c = static_cast<size_t>(j) * columns_ + i;
                for (std::uint32_t k = cellStart_[c]; k < cellStart_[c + 1]; ++k) {
                    const std::uint32_t b = cellItems_[k];
                    if (b <= a || routeOf[b] == routeOf[a]) continue;   // chaque paire une fois
                    const float d = distance(nodes_[a], nodes_[b]);
                    if (d >= kJoin) continue;
                    auto it = std::find_if(best.begin(), best.end(), [&](const auto& e) { return e.first == routeOf[b]; });
                    if (it == best.end()) best.emplace_back(routeOf[b], b);
                    else if (d < distance(nodes_[a], nodes_[it->second])) it->second = b;
                }
            }
        }
        for (const auto& e : best) link(a, e.second);
    }
    edgeStart_.assign(n + 1, 0);
    for (size_t i = 0; i < n; ++i) edgeStart_[i + 1] = edgeStart_[i] + static_cast<std::uint32_t>(next[i].size());
    edges_.reserve(edgeStart_[n]);
    for (const auto& list : next) edges_.insert(edges_.end(), list.begin(), list.end());
}

int RoadGraph::nearest(float x, float z, float maxDistance) const {
    if (nodes_.empty()) return -1;
    // Anneaux de cases autour du point : les cases de l'anneau k + 1 sont à
    // au moins k * kCell m ; on s'arrête quand plus rien ne peut battre le
    // meilleur.
    const int cx = static_cast<int>(std::floor((x - x0_) / kCell)), cz = static_cast<int>(std::floor((z - z0_) / kCell));
    const int rings = static_cast<int>(maxDistance / kCell) + 1;
    int found = -1;
    float bestD = maxDistance;
    for (int k = 0; k <= rings; ++k) {
        for (int j = cz - k; j <= cz + k; ++j) {
            for (int i = cx - k; i <= cx + k; ++i) {
                if (std::max(std::abs(i - cx), std::abs(j - cz)) != k || i < 0 || j < 0 || i >= columns_ || j >= rows_) continue;
                const size_t c = static_cast<size_t>(j) * columns_ + i;
                for (std::uint32_t m = cellStart_[c]; m < cellStart_[c + 1]; ++m) {
                    const float d = distance(Point{x, z}, nodes_[cellItems_[m]]);
                    if (d < bestD) {
                        bestD = d;
                        found = static_cast<int>(cellItems_[m]);
                    }
                }
            }
        }
        if (found >= 0 && bestD <= static_cast<float>(k) * kCell) break;
    }
    return found;
}

std::vector<RoadGraph::Point> RoadGraph::find(Point a, Point b, bool* onRoads, bool shortcut, float most) const {
    if (onRoads != nullptr) *onRoads = false;
    const std::vector<Point> straight{a, b};
    const int na = nearest(a.x, a.z, 3000.0f), nb = nearest(b.x, b.z, 3000.0f);
    if (na < 0 || nb < 0) return straight;
    // Aller chercher la route serait déjà plus long que d'aller tout droit.
    if (shortcut && distance(a, b) <= distance(a, nodes_[static_cast<size_t>(na)]) + distance(nodes_[static_cast<size_t>(nb)], b)) return straight;

    // A* : coût = longueur de route, estimation = distance à vol d'oiseau.
    const size_t n = nodes_.size();
    const Point goal = nodes_[static_cast<size_t>(nb)];
    std::vector<float> cost(n, std::numeric_limits<float>::max());
    std::vector<int> from(n, -1);
    using Item = std::pair<float, std::uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    cost[static_cast<size_t>(na)] = 0.0f;
    open.emplace(distance(nodes_[static_cast<size_t>(na)], goal), static_cast<std::uint32_t>(na));
    while (!open.empty()) {
        const auto [f, at] = open.top();
        open.pop();
        if (at == static_cast<std::uint32_t>(nb)) break;
        if (f > most) return straight;
        if (f > cost[at] + distance(nodes_[at], goal) + 1e-3f) continue;   // entrée périmée
        for (std::uint32_t e = edgeStart_[at]; e < edgeStart_[at + 1]; ++e) {
            const std::uint32_t to = edges_[e];
            const float c = cost[at] + distance(nodes_[at], nodes_[to]);
            if (c >= cost[to]) continue;
            cost[to] = c;
            from[to] = static_cast<int>(at);
            open.emplace(c + distance(nodes_[to], goal), to);
        }
    }
    if (from[static_cast<size_t>(nb)] < 0 && nb != na) return straight;   // routes non reliées (autre île : Azgaar n'a pas de routes par la mer ici)

    if (onRoads != nullptr) *onRoads = true;
    std::vector<Point> path{b};
    for (int at = nb; at >= 0; at = from[static_cast<size_t>(at)]) path.push_back(nodes_[static_cast<size_t>(at)]);
    path.push_back(a);
    std::reverse(path.begin(), path.end());
    return path;
}

int connectRoads(RoadNetwork& roads, const std::vector<PlaceArea>& places, const std::function<bool(float, float)>& open) {
    constexpr float kReach = 320.0f, kNeighbours = 1000.0f;   // m
    using Point = RoadGraph::Point;
    int added = 0;
    const auto link = [&](Point a, Point b) {
        std::vector<RoadNetwork::Route> trail{roads.trail(a.x, a.z, b.x, b.z)};
        for (size_t i = 0; i < trail[0].x.size(); ++i) {
            if (!open(trail[0].x[i], trail[0].z[i])) return false;
        }
        roads.addRoutes(std::move(trail));
        ++added;
        return true;
    };
    RoadGraph graph;
    graph.build(roads);
    for (const PlaceArea& p : places) {
        if (p.site != Site::Town || graph.nearest(p.x, p.z, p.radius) >= 0) continue;
        if (const int n = graph.nearest(p.x, p.z, p.radius + kReach); n >= 0) link(Point{p.x, p.z}, graph.nodes_[static_cast<size_t>(n)]);
    }
    graph.build(roads);

    // Groupes de nœuds reliés entre eux.
    const size_t n = graph.nodes_.size();
    std::vector<int> group(n, -1);
    std::vector<std::vector<std::uint32_t>> members;
    for (size_t i = 0; i < n; ++i) {
        if (group[i] >= 0) continue;
        const int g = static_cast<int>(members.size());
        members.push_back({static_cast<std::uint32_t>(i)});
        group[i] = g;
        for (size_t k = 0; k < members.back().size(); ++k) {
            const std::uint32_t at = members.back()[k];
            for (std::uint32_t e = graph.edgeStart_[at]; e < graph.edgeStart_[at + 1]; ++e) {
                const std::uint32_t to = graph.edges_[e];
                if (group[to] >= 0) continue;
                group[to] = g;
                members.back().push_back(to);
            }
        }
    }
    // Du plus petit au plus grand : chacun rejoint le plus proche d'un autre groupe.
    std::vector<int> order(members.size());
    for (size_t g = 0; g < order.size(); ++g) order[g] = static_cast<int>(g);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return members[static_cast<size_t>(a)].size() < members[static_cast<size_t>(b)].size(); });
    const int rings = static_cast<int>(kReach / RoadGraph::kCell) + 1;
    for (const int g : order) {
        if (members[static_cast<size_t>(g)].size() > n / 4) continue;   // réseau d'une grande terre : les autres viennent à lui
        std::vector<std::pair<float, std::pair<std::uint32_t, std::uint32_t>>> pairs;
        for (const std::uint32_t a : members[static_cast<size_t>(g)]) {
            const Point& p = graph.nodes_[a];
            const int cx = static_cast<int>((p.x - graph.x0_) / RoadGraph::kCell), cz = static_cast<int>((p.z - graph.z0_) / RoadGraph::kCell);
            std::pair<float, std::uint32_t> best{kReach, 0U};
            for (int j = std::max(cz - rings, 0); j <= std::min(cz + rings, graph.rows_ - 1); ++j) {
                for (int i = std::max(cx - rings, 0); i <= std::min(cx + rings, graph.columns_ - 1); ++i) {
                    const size_t c = static_cast<size_t>(j) * graph.columns_ + i;
                    for (std::uint32_t k = graph.cellStart_[c]; k < graph.cellStart_[c + 1]; ++k) {
                        const std::uint32_t b = graph.cellItems_[k];
                        if (group[b] != g) best = std::min(best, {distance(p, graph.nodes_[b]), b});
                    }
                }
            }
            if (best.first < kReach) pairs.push_back({best.first, {a, best.second}});
        }
        std::sort(pairs.begin(), pairs.end());
        for (const auto& [d, ends] : pairs) {
            if (!link(graph.nodes_[ends.first], graph.nodes_[ends.second])) continue;
            const int other = group[ends.second];   // les deux n'en font plus qu'un
            for (const std::uint32_t a : members[static_cast<size_t>(g)]) group[a] = other;
            members[static_cast<size_t>(other)].insert(members[static_cast<size_t>(other)].end(), members[static_cast<size_t>(g)].begin(), members[static_cast<size_t>(g)].end());
            break;
        }
    }
    graph.build(roads);

    // Villes voisines, de la paire la plus proche à la plus éloignée.
    std::vector<std::pair<float, std::pair<Point, Point>>> neighbours;
    for (size_t i = 0; i < places.size(); ++i) {
        for (size_t j = i + 1; j < places.size(); ++j) {
            const Point a{places[i].x, places[i].z}, b{places[j].x, places[j].z};
            if (places[i].site == Site::Town && places[j].site == Site::Town && distance(a, b) < kNeighbours) neighbours.push_back({distance(a, b), {a, b}});
        }
    }
    std::sort(neighbours.begin(), neighbours.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [d, ends] : neighbours) {
        bool linked = false;
        graph.find(ends.first, ends.second, &linked, false, 3.0f * d + 200.0f);
        if (!linked && link(ends.first, ends.second)) graph.build(roads);
    }
    return added;
}

}  // namespace world
