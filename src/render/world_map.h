#pragma once

#include "world/exploration.h"
#include "world/island.h"
#include "world/places.h"
#include "world/prop_grid.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace render {

// Carte du jeu (mini-carte en coin et grande carte, touche M), dans l'esprit
// des cartes de Zelda ou Genshin : les zones explorées sont peintes
// (couleurs des zones, relief ombré, courbes de niveau, eau, rivières,
// routes, ponts, maisons, lieux) ; ailleurs, on ne voit que le contour des
// côtes et des zones, sur un fond sombre.
//
// Rendu en deux temps : (1) le contenu exploré dans une image cachée (shader
// shaders/world_map.fs, mode 0, puis routes, rivières et maisons en
// lignes) ; (2) cette image posée à l'écran par le même shader (mode 1),
// mélangée au fond « inexploré » selon la texture des zones explorées, avec
// un bord nuageux. Les lieux et le joueur sont dessinés par-dessus.
class WorldMap {
public:
    bool load(const std::string& shaderPath);
    // Textures de la carte (couleurs, hauteurs, côte, frontières), à partir
    // des grilles de l'île ; couleurs des zones lues dans map.json.
    // props : forêts (densité, une case par 32 m) et arbres dessinés de près.
    void build(const world::Island& island, const std::string& mapJson, const world::PropGrid* props);
    // Ambiance : 0 = carte claire, 1 = carte de nuit (couleurs plus sombres,
    // moins saturées, plus froides ; les lanternes restent vives).
    void setDarkness(float darkness) { darkness_ = darkness; }
    void unload();
    bool ready() const { return shader_.id != 0 && colorMap_.id != 0; }

    // Renvoie les zones explorées au GPU si elles ont changé.
    void updateExploration(world::Exploration& exploration, float time);

    struct View {
        Rectangle screen{};        // rectangle à l'écran (px)
        Vector2 center{};          // point de la carte au centre (x, z en m)
        float metersPerPixel = 1.0f;
        bool circle = false;       // mini-carte ronde
    };
    struct Scene {
        const world::Island* island = nullptr;
        const std::vector<world::Place>* places = nullptr;
        const world::PropGrid* props = nullptr;
        const world::Exploration* explored = nullptr;
        Vector2 player{};          // x, z
        float facing = 0.0f;       // rad (0 = vers le sud, +z)
        Rectangle cameraView{};    // zone vue à l'écran (m) ; largeur 0 = rien
        std::vector<Vector2> tamed;   // chevaux apprivoisés (x, z) : fer à cheval doré
        std::vector<Vector2> wild;    // chevaux sauvages proches (x, z) : petits points, de près
        const std::vector<Vector2>* route = nullptr;   // itinéraire (x, z) après le joueur ; nullptr : aucun
        Vector2 goal{};                                // son arrivée
        std::vector<Vector2> quests;                   // objectifs des quêtes (x, z) : losange doré ; au bord de la mini-carte s'ils sont loin
        const Font* font = nullptr;                    // des noms de lieux
    };
    void draw(const View& view, const Scene& scene);

private:
    void drawOverlays(const View& view, const Scene& scene) const;

    Shader shader_{};
    Texture2D colorMap_{}, coastMap_{}, borderMap_{}, exploreMap_{}, forestMap_{};
    // Image du contenu (terrain peint, tracés, arbres, maisons), plus grande
    // que la vue d'une marge : redessinée seulement quand la vue sort de la
    // marge, change d'échelle ou d'ambiance. Entre-temps, on n'en recopie
    // que la partie vue.
    RenderTexture2D content_{};
    Vector2 contentCenter_{};
    float contentMpp_ = 0.0f, contentDarkness_ = -1.0f;
    int contentW_ = 0, contentH_ = 0, contentPad_ = 0;
    Vector4 mapRect_{}, exploreRect_{};
    float cellSize_ = 8.0f, heightScale_ = 60.0f, darkness_ = 0.0f;
    float lastUpload_ = -100.0f;
    std::vector<world::Prop> structures_;   // maisons et murailles de toute la carte
    std::vector<Rectangle> roadBoxes_, riverBoxes_;   // boîtes des tracés (m), pour ne dessiner que les visibles
    std::vector<std::pair<size_t, size_t>> riverSpans_;   // points de chaque rivière sur la terre
    int locMode_ = -1, locViewRect_ = -1, locMapRect_ = -1, locExploreRect_ = -1, locMpp_ = -1, locCircle_ = -1;
    int locHeightScale_ = -1, locTexel_ = -1, locCell_ = -1, locColorMap_ = -1, locCoastMap_ = -1, locBorderMap_ = -1;
    int locExploreMap_ = -1, locDarkness_ = -1, locForestMap_ = -1, locContentUV_ = -1;
};

}  // namespace render
