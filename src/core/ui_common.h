#pragma once

#include <raylib.h>

#include <string>
#include <vector>

// Commun aux écrans du jeu (menu, inventaire, commerce, dialogues, journal,
// interface) : police, couleurs, cadre, texte coupé en lignes.
namespace core {

// Or pâli sur fond de nuit.
inline constexpr Color kGold{200, 176, 120, 255};
inline constexpr Color kTitle{240, 220, 170, 255};
inline constexpr Color kText{214, 204, 184, 255};
inline constexpr Color kDim{150, 140, 122, 255};
inline constexpr Color kFaint{96, 90, 80, 255};
inline constexpr Color kNote{226, 196, 130, 255};
inline constexpr Color kBad{220, 110, 90, 255};
inline constexpr Color kMark{255, 200, 80, 255};   // objectif suivi : couleur des losanges des cartes (render::WorldMap)

Color rarityColor(int rarity);

// Police du jeu en 48 px : accents français, signes des écrans et de la langue
// du jour ; extra : d'autres signes à y mettre.
Font loadUiFont(const std::string& path, const std::string& extra = "");

// Coupe `s` en lignes d'au plus `width` px (mots entiers).
std::vector<std::string> wrap(const Font& font, const std::string& s, float size, float width);

// Panneau d'un écran : fond sombre, cadre à double trait (k : échelle).
void frameBox(Rectangle r, float k);

}  // namespace core
