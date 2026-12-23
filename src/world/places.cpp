#include "world/places.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <utility>

namespace world {

namespace {

// Valeur texte de "key": "..." dans la ligne (échappements \" et \\ gérés).
bool readString(const std::string& line, const char* key, std::string& out) {
    const std::string tag = std::string("\"") + key + "\":";
    size_t p = line.find(tag);
    if (p == std::string::npos) return false;
    p = line.find('"', p + tag.size());
    if (p == std::string::npos) return false;
    out.clear();
    for (size_t i = p + 1; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '\\' && i + 1 < line.size()) {
            out += line[++i];
        } else if (c == '"') {
            return true;
        } else {
            out += c;
        }
    }
    return false;
}

bool readNumber(const std::string& line, const char* key, float& out) {
    const std::string tag = std::string("\"") + key + "\":";
    const size_t p = line.find(tag);
    if (p == std::string::npos) return false;
    const char* start = line.c_str() + p + tag.size();
    char* end = nullptr;
    out = std::strtof(start, &end);
    return end != start;
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

}  // namespace

std::vector<Place> loadPlaces(const std::string& path) {
    std::vector<Place> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        Place p;
        if (!readString(line, "name", p.name) || !readNumber(line, "x", p.x) || !readNumber(line, "z", p.z)) continue;
        readString(line, "kind", p.kind);
        p.port = line.find("\"port\": true") != std::string::npos;
        p.walls = line.find("\"walls\": true") != std::string::npos;
        readNumber(line, "population", p.population);
        readString(line, "realm", p.realm);
        readString(line, "faith", p.faith);
        p.originX = p.x;
        p.originZ = p.z;
        out.push_back(std::move(p));
    }
    return out;
}

Trade hallTrade(const std::string& kind) {
    if (kind == "inns") return Trade::Inn;
    if (kind == "guild-halls") return Trade::Guild;
    if (kind == "merchant-houses") return Trade::Market;
    if (kind == "customs-houses") return Trade::Customs;
    if (kind == "libraries") return Trade::Library;
    return Trade::None;
}

Site siteOf(const std::string& kind) {
    static const std::pair<const char*, Site> kSites[] = {
        {"capital", Site::Town},         {"city", Site::Town},
        {"town", Site::Town},            {"village", Site::Town},
        {"fort", Site::Town},            {"inns", Site::Hall},
        {"merchant-houses", Site::Hall}, {"guild-halls", Site::Hall},
        {"customs-houses", Site::Hall},  {"libraries", Site::Hall},
        {"lighthouses", Site::Lighthouse}, {"ruins", Site::Ruin},
        {"dungeons", Site::Ruin},        {"sacred-forests", Site::Ruin},
        {"sacred-palm-groves", Site::Ruin}, {"necropolises", Site::Graves},
        {"battlefields", Site::Graves},  {"brigands", Site::Camp},
        {"mines", Site::Mine},           {"caves", Site::Cave},
        {"statues", Site::Statue},
    };
    for (const auto& [name, site] : kSites) {
        if (kind == name) return site;
    }
    return Site::None;
}

int guards(const std::string& kind) {
    if (kind == "necropolises") return 6;
    if (kind == "dungeons" || kind == "brigands") return 4;
    if (kind == "ruins" || kind == "battlefields") return 3;
    return 0;
}

bool nearTown(const std::vector<Place>& places, float x, float z, float distance) {
    for (const Place& p : places) {
        if (siteOf(p.kind) == Site::Town && std::hypot(p.x - x, p.z - z) < p.radius + distance) return true;
    }
    return false;
}

const Place* findPlace(const std::vector<Place>& places, const std::string& name) {
    const std::string wanted = lower(name);
    for (const Place& p : places) {
        if (lower(p.name) == wanted) return &p;
    }
    return nullptr;
}

}  // namespace world
