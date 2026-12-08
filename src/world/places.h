#pragma once

#include <string>
#include <vector>

namespace world {

// Lieu de la carte (places.json, écrit par tools/azgaar_import.py puis
// modifiable à la main) : ville, fort, lieu remarquable...
struct Place {
    std::string name;
    std::string kind;     // capital, city, town, village, fort, ou type de lieu remarquable
    float x = 0.0f, z = 0.0f;   // m
    bool port = false;          // ville portuaire (barques plus nombreuses sur la rive)
};

// Lit places.json. Format attendu : un objet JSON par ligne (celui du script
// d'import) ; seules les clés name, kind, x, z et port sont lues.
std::vector<Place> loadPlaces(const std::string& path);

// Lieu de ce nom (sans tenir compte des majuscules), ou nullptr.
const Place* findPlace(const std::vector<Place>& places, const std::string& name);

}  // namespace world
