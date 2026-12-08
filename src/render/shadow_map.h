#pragma once

#include <raylib.h>

#include <string>

namespace render {

class GroundChunks;
class View2D;

// Ombres portées de la vue 2D, en forme d'objet. Les maillages des rochers
// et colonnes sont « écrasés » sur le sol le long des rayons de lumière
// (shaders/shadow2d.*) et dessinés dans une image au quart de la résolution :
//   rouge = ombre de la lune, vert = ombre d'une lumière ponctuelle (le feu
//   ou la lanterne qui éclaire le plus le centre de l'écran).
// Lue en bilinéaire, elle a des bords doux. Les glyphes du sol la lisent
// sous leur pied et retirent la lumière correspondante (glyph.vs).
class ShadowMap2D {
public:
    ShadowMap2D() = default;
    ShadowMap2D(const ShadowMap2D&) = delete;
    ShadowMap2D& operator=(const ShadowMap2D&) = delete;
    ~ShadowMap2D();

    bool load(const std::string& vertexPath, const std::string& fragmentPath);
    void unload();

    // moonDir : vers la lune ; pointLight : xyz = position, w = rayon
    // (w <= 0 : pas d'ombre de lumière ponctuelle).
    void render(const View2D& view, const GroundChunks& chunks, const Camera3D& cull, Vector3 moonDir,
                float shadowLength, Vector4 pointLight, int width, int height);
    unsigned int texture() const { return target_.texture.id; }

    // Relief (TerrainMap) : les ombres sont posées sur le sol en hauteur.
    unsigned int heightMap = 0;
    Vector4 heightRect{};

private:
    Shader shader_{};
    Material material_{};
    RenderTexture2D target_{};
    int locPass_ = -1, locLightDir_ = -1, locShadowLength_ = -1, locPointLight_ = -1;
    int locHeightMap_ = -1, locHeightRect_ = -1;
};

}  // namespace render
