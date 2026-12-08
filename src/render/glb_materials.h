#pragma once

#include <string>
#include <vector>

namespace render {

// Noms des matériaux d'un fichier .glb, dans l'ordre du fichier.
// raylib ne garde pas ces noms ; il range les maillages selon cet ordre
// (model.meshMaterial[k] = indice glTF + 1). Avec ces noms, chaque morceau
// de maillage retrouve son matériau Blender, donc sa recette de jeu.
std::vector<std::string> readGlbMaterialNames(const std::string& path);

// Noms des nœuds qui portent un maillage, dans l'ordre du fichier : c'est
// l'ordre des maillages de raylib (un maillage par nœud, s'il n'a qu'une
// primitive, comme les personnages KayKit).
std::vector<std::string> readGlbMeshNames(const std::string& path);

}  // namespace render
