#pragma once

#include <raylib.h>

namespace world {
class Island;
}

namespace render {

// Carte des hauteurs du relief, en texture (un float par texel), pour les
// shaders qui doivent connaître la hauteur du sol : ombres portées posées
// sur le relief, glyphes qui lisent l'ombre à leur pied, éclaboussures de
// pluie. Ne couvre que la zone où le relief n'est pas nul (ailleurs : 0).
class TerrainMap {
public:
    TerrainMap() = default;
    TerrainMap(const TerrainMap&) = delete;
    TerrainMap& operator=(const TerrainMap&) = delete;
    ~TerrainMap();

    void build(const world::Island& island);
    void unload();

    unsigned int texture() const { return texture_.id; }
    // x, z du coin + largeur, profondeur (m) ; largeur 0 = pas de relief.
    Vector4 rect() const { return rect_; }

private:
    Texture2D texture_{};
    Vector4 rect_{};
};

}  // namespace render
