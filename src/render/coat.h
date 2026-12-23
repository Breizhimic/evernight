#pragma once

#include <raylib.h>

#include <array>
#include <cstdint>
#include <vector>

namespace render {

// Robe d'une bête ([coat.<bête>.<nom>] de materials.ini) : couleur de chaque
// partie du corps (alpha 0 : celle du modèle), bas des pattes et taches.
struct Coat {
    float share = 1.0f;           // poids au tirage
    std::vector<int> biomes;      // pays où on la voit (numéros d'Azgaar ; vide : partout)
    Color body{}, belly{}, mane{}, muzzle{}, hooves{};
    Color legs{};
    float legsTop = 0.0f;         // m : jusqu'où monte la couleur des pattes (0 : comme le corps)
    Color spots{};
    float spotsShare = 0.0f;      // seuil des taches, 0 (aucune) à 1 (partout)
    float spotsSize = 0.3f;       // m : largeur d'une tache
    int horns = 1;                // 0 : sans cornes ; 1 : cornes (« Horn ») ; 2 : bois (« Antler »)
    float size = 1.0f;            // taille, par rapport au modèle (petits)
};

// Robe d'une bête : la même à chaque fois pour une graine et un pays donnés
// (biome < 0 : sans tenir compte du pays) ; nullptr : aucune ne convient.
const Coat* pickCoat(const std::vector<Coat>& coats, std::uint32_t seed, int biome);

// Couleurs des gens ([folk] de materials.ini) : chacun tire les siennes.
struct FolkStyle {
    std::vector<Color> skins, hairs, cloths, shirts, trousers, furs;
    std::vector<Color> capes;     // gardes : une couleur par ville
};

// Teintures d'un personnage KayKit : sa texture est une grille de 8 x 4 cases
// en dégradé, rangées de même pour tous (peau, cheveux, étoffes...). rgb : la
// nouvelle couleur (0..1), a : force du dégradé (0 : case inchangée).
using Dyes = std::array<Vector4, 32>;

// Personnages KayKit portés par les gens.
enum class FolkLook { Knight, Barbarian, Ranger, Mage, Rogue, Hooded };
// Teintures d'un habitant, d'un garde ou d'un marchand d'après sa graine.
// clothes : faux pour un métier qui garde sa tenue (forgeron, prêtre) ; town :
// graine de la ville d'un garde (sa cape).
Dyes folkDyes(const FolkStyle& style, FolkLook look, std::uint32_t seed, bool clothes, std::uint32_t town);

}  // namespace render
