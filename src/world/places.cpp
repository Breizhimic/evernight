#include "world/places.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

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
        out.push_back(std::move(p));
    }
    return out;
}

const Place* findPlace(const std::vector<Place>& places, const std::string& name) {
    const std::string wanted = lower(name);
    for (const Place& p : places) {
        if (lower(p.name) == wanted) return &p;
    }
    return nullptr;
}

}  // namespace world
