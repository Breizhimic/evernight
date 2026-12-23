#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace world {

class Island;

// Ce qu'on ramasse dans le monde (Interagir, à pied) :
//  - butin : un sac posé là où un ennemi est mort (or, objets), qui
//    disparaît au bout de quelques minutes ;
//  - herbe de rive : touffes au bord des rivières et des lacs, posées au
//    chargement (même tirage à chaque fois) ; cueillie, une touffe repousse
//    plus tard.
//  - coffre : dans certains camps de squelettes, rempli au chargement (même
//    tirage) ; ouvert, il reste ouvert.
// La partie garde les sacs au sol, les touffes cueillies et les coffres
// ouverts (avec ce qui y reste) : voir restoreLoot, regrowLater, restoreChest.
struct Pickup {
    enum class Kind { Loot, Herb, Chest };
    Kind kind = Kind::Loot;
    float x = 0.0f, z = 0.0f;
    int gold = 0;
    std::vector<std::pair<std::string, int>> items;   // id d'objet, nombre
    bool taken = false;     // herbe cueillie (repousse à `until`), coffre vidé
    bool opened = false;    // coffre ouvert (couvercle levé)
    float until = 0.0f;     // s de jeu : fin du sac, ou repousse de l'herbe
    std::uint32_t seed = 0;
    std::uint32_t id = 0;   // coffre : graine de son camp (sauvegarde)
    bool holds(const std::string& item) const {
        for (const auto& [what, count] : items) {
            if (what == item) return true;
        }
        return false;
    }
};

class Pickups {
public:
    static constexpr float kLootTime = 180.0f;    // s : un sac reste là
    static constexpr float kRegrowTime = 600.0f;  // s : une touffe cueillie repousse

    // Touffes d'herbe de rive : une grille de 60 m, une chance par case
    // (perKm2 touffes par km² de rive), sur la berge d'une rivière ou d'un
    // lac (de 0,6 à 3,5 m de l'eau), pas sur une route.
    void placeHerbs(const Island& island, float perKm2, const std::string& herbItem);
    void clearLoot();
    // `life` : s avant qu'il disparaisse (sac rechargé : ce qu'il lui restait).
    void addLoot(float x, float z, int gold, std::vector<std::pair<std::string, int>> items, float time, float life = kLootTime);
    void removeLoot(const std::string& item);   // les sacs où est cet objet
    void clearChests();
    void removeChest(std::uint32_t id);
    void addChest(float x, float z, int gold, std::vector<std::pair<std::string, int>> items, std::uint32_t id);
    // Partie rechargée : la touffe de cette graine a été cueillie et repousse
    // dans `left` s ; le coffre de ce camp est ouvert, avec ce contenu.
    void regrowLater(std::uint32_t seed, float time, float left);
    void restoreChest(std::uint32_t id, int gold, std::vector<std::pair<std::string, int>> items);
    void update(float time);   // sacs qui disparaissent, herbe qui repousse

    // Ce qu'on peut ramasser le plus près (à moins de `reach` m), ou -1.
    int nearest(float x, float z, float reach) const;
    Pickup& at(int index) { return pickups_[static_cast<size_t>(index)]; }
    // Ramassé : un sac vide disparaît, une touffe repoussera, un coffre
    // s'ouvre (vidé : plus rien à prendre).
    void taken(int index, float time);
    const std::vector<Pickup>& all() const { return pickups_; }

private:
    std::vector<Pickup> pickups_;
};

}  // namespace world
