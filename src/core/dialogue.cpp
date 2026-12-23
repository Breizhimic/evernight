#include "core/dialogue.h"

#include "core/ini_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace core {

bool Dialogue::load(const std::string& path) {
    IniFile ini;
    if (!ini.load(path)) return false;
    static const char* const kRoles[3] = {"townsfolk", "guard", "traveler"};
    for (size_t r = 0; r < lines.size(); ++r) {
        lines[r].clear();
        for (int i = 1; ini.has(kRoles[r], "line" + std::to_string(i)); ++i) lines[r].push_back(ini.text(kRoles[r], "line" + std::to_string(i), ""));
    }
    rumorChance = ini.number("rumors", "chance", rumorChance);
    rumorRange = ini.number("rumors", "range", rumorRange);
    for (size_t g = 0; g < camps.size(); ++g) camps[g] = ini.text("rumors", std::string("camp_") + world::kCampNames[g], "");
    chest = ini.text("rumors", "chest", "");
    town = ini.text("rumors", "town", "");
    drillOffer = ini.text("training", "offer", "");
    drillEnd = ini.text("training", "end", "");
    drillGift = ini.text("training", "gift", "");
    static const char* const kDrills[5] = {"strike", "block", "dodge", "heal", "finish"};
    for (size_t d = 0; d < drills.size(); ++d) drills[d] = ini.text("training", kDrills[d], "");
    return true;
}

std::string Dialogue::direction(float dx, float dz) {
    // Angle depuis le nord (-z), dans le sens des aiguilles d'une montre ; 8 secteurs.
    static const char* const kNames[8] = {"au nord", "au nord-est", "à l'est", "au sud-est", "au sud", "au sud-ouest", "à l'ouest", "au nord-ouest"};
    float a = std::atan2(dx, -dz);   // 0 au nord, pi/2 à l'est
    if (a < 0.0f) a += 6.2831853f;
    const int sector = static_cast<int>(std::floor(a / 0.7853982f + 0.5f)) % 8;
    return kNames[sector];
}

std::string Dialogue::distance(float meters) {
    char buf[32];
    if (meters < 1000.0f) {
        std::snprintf(buf, sizeof(buf), "à %d m", std::max(50, static_cast<int>(std::lround(meters / 50.0f)) * 50));
        return buf;
    }
    const float km = meters / 1000.0f;
    if (km < 10.0f) {
        const float rounded = std::round(km * 2.0f) / 2.0f;   // à 500 m près
        if (std::fabs(rounded - std::round(rounded)) < 0.01f) std::snprintf(buf, sizeof(buf), "à %d km", static_cast<int>(std::lround(rounded)));
        else std::snprintf(buf, sizeof(buf), "à %d,5 km", static_cast<int>(std::floor(rounded)));
        return buf;
    }
    std::snprintf(buf, sizeof(buf), "à %d km", static_cast<int>(std::lround(km)));
    return buf;
}

std::string Dialogue::fill(std::string text, const std::vector<std::pair<std::string, std::string>>& words) {
    for (const auto& [key, value] : words) {
        const std::string token = "{" + key + "}";
        for (size_t at = text.find(token); at != std::string::npos; at = text.find(token, at + value.size())) text.replace(at, token.size(), value);
    }
    return text;
}

}  // namespace core
