#include "render/shadow_map.h"

#include "render/ground_chunks.h"
#include "render/shader_loader.h"
#include "render/view2d.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>

namespace render {

namespace {
constexpr int kGlOne = 1;          // GL_ONE
constexpr int kGlMax = 0x8008;     // GL_MAX : mélange « maximum »
constexpr float kLongestShadow = 30.0f;   // m, = LONGEST de shadow2d.vs
constexpr float kTallest = 17.0f;         // m : arbres et clochers, comme la marge des zones (GroundChunks::update)
}  // namespace

ShadowMap2D::~ShadowMap2D() { unload(); }

bool ShadowMap2D::load(const std::string& vertexPath, const std::string& fragmentPath) {
    unload();
    shader_ = loadShaderWithIncludes(vertexPath, fragmentPath);
    if (shader_.id == 0 || shader_.id == rlGetShaderIdDefault()) {
        TraceLog(LOG_ERROR, "SHADOW: shader failed to load [%s, %s]", vertexPath.c_str(), fragmentPath.c_str());
        shader_ = Shader{};
        return false;
    }
    locPass_ = GetShaderLocation(shader_, "pass");
    locLightDir_ = GetShaderLocation(shader_, "lightDir");
    locShadowLength_ = GetShaderLocation(shader_, "shadowLength");
    locPointLight_ = GetShaderLocation(shader_, "pointLight");
    locHeightMap_ = GetShaderLocation(shader_, "heightMap");
    locHeightRect_ = GetShaderLocation(shader_, "heightRect");
    material_ = LoadMaterialDefault();
    material_.shader = shader_;
    return true;
}

void ShadowMap2D::unload() {
    if (target_.id != 0) UnloadRenderTexture(target_);
    target_ = RenderTexture2D{};
    if (material_.maps != nullptr) MemFree(material_.maps);   // le shader est libéré à part
    material_ = Material{};
    if (shader_.id != 0) UnloadShader(shader_);
    shader_ = Shader{};
}

void ShadowMap2D::render(const View2D& view, const GroundChunks& chunks, const Camera3D& cull, Vector3 moonDir,
                         float shadowLength, Vector4 pointLight, int width, int height) {
    if (shader_.id == 0 || material_.maps == nullptr) return;
    // Quart de résolution, lu en bilinéaire : un texel couvre 4 x 4 pixels,
    // ce qui suffit à adoucir les bords de l'ombre.
    const int w = std::max(width / 4, 1);
    const int h = std::max(height / 4, 1);
    if (target_.id == 0 || target_.texture.width != w || target_.texture.height != h) {
        if (target_.id != 0) UnloadRenderTexture(target_);
        target_ = LoadRenderTexture(w, h);
        SetTextureFilter(target_.texture, TEXTURE_FILTER_BILINEAR);
    }

    BeginTextureMode(target_);
    ClearBackground(BLANK);
    view.begin();
    rlDisableDepthTest();          // l'ombre est au sol : rien ne la cache ici
    rlDisableBackfaceCulling();    // les triangles écrasés peuvent se retourner
    rlSetBlendFactors(kGlOne, kGlOne, kGlMax);
    BeginBlendMode(BLEND_CUSTOM);
    SetShaderValue(shader_, locLightDir_, &moonDir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locShadowLength_, &shadowLength, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locPointLight_, &pointLight, SHADER_UNIFORM_VEC4);
    // Relief : carte des hauteurs sur l'unité 4 (DrawMesh n'utilise que la 0).
    const int heightUnit = 4;
    SetShaderValue(shader_, locHeightRect_, &heightRect, SHADER_UNIFORM_VEC4);
    if (heightMap != 0) {
        rlActiveTextureSlot(heightUnit);
        rlEnableTexture(heightMap);
        rlActiveTextureSlot(0);
        SetShaderValue(shader_, locHeightMap_, &heightUnit, SHADER_UNIFORM_INT);
    }
    // Lune : aussi ce qui est hors de l'écran, si son ombre peut y entrer
    // (sinon elle y apparaîtrait d'un coup, en marchant).
    const Vector2 away = Vector2Scale(Vector2{-moonDir.x, -moonDir.z}, shadowLength / std::max(moonDir.y, 0.2f) * kTallest);
    const Vector2 cast = Vector2ClampValue(away, 0.0f, kLongestShadow);
    for (int pass = 0; pass < 2; ++pass) {
        if (pass == 1 && pointLight.w <= 0.0f) break;
        SetShaderValue(shader_, locPass_, &pass, SHADER_UNIFORM_INT);
        chunks.forEachStone(cull, pass == 0 ? cast : Vector2{}, [&](const Mesh& mesh) { DrawMesh(mesh, material_, MatrixIdentity()); });
    }
    if (heightMap != 0) {
        rlActiveTextureSlot(heightUnit);
        rlDisableTexture();
        rlActiveTextureSlot(0);
    }
    EndBlendMode();
    rlEnableBackfaceCulling();
    view.end();
    EndTextureMode();
}

}  // namespace render
