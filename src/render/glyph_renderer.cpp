#include "render/glyph_renderer.h"
#include "render/shader_loader.h"

#include "render/gl_direct.h"
#include "render/glyph_atlas.h"
#include "render/glyph_batch.h"

#include <raymath.h>
#include <rlgl.h>

namespace render {

void beginSoftEdges() {
    rlDisableColorBlend();
    glEnable(gl::kSampleAlphaToCoverage);
    glEnable(gl::kSampleAlphaToOne);
}

void endSoftEdges() {
    glDisable(gl::kSampleAlphaToOne);
    glDisable(gl::kSampleAlphaToCoverage);
    rlEnableColorBlend();
}

GlyphRenderer::~GlyphRenderer() { unload(); }

bool GlyphRenderer::load(const std::string& vertexPath, const std::string& fragmentPath) {
    unload();
    shader_ = loadShaderWithIncludes(vertexPath, fragmentPath);
    if (shader_.id == 0) {
        TraceLog(LOG_ERROR, "GLYPHS: shader failed to load [%s, %s]", vertexPath.c_str(), fragmentPath.c_str());
        shader_ = Shader{};
        return false;
    }
    locMvp_ = GetShaderLocation(shader_, "mvp");
    locAtlas_ = GetShaderLocation(shader_, "atlas");
    locAtlasColumns_ = GetShaderLocation(shader_, "atlasColumns");
    locAtlasSize_ = GetShaderLocation(shader_, "atlasSize");
    locEdge_ = GetShaderLocation(shader_, "edge");
    locSdfPerTexel_ = GetShaderLocation(shader_, "sdfPerTexel");
    locSoftEdges_ = GetShaderLocation(shader_, "softEdges");
    locTime_ = GetShaderLocation(shader_, "time");
    locWindDir_ = GetShaderLocation(shader_, "windDir");
    locWindStrength_ = GetShaderLocation(shader_, "windStrength");
    locPushers_ = GetShaderLocation(shader_, "pushers");
    locPushBox_ = GetShaderLocation(shader_, "pushBox");
    locBladeFade_ = GetShaderLocation(shader_, "bladeFade");
    locWindOffset_ = GetShaderLocation(shader_, "windOffset");
    locShadowMap_ = GetShaderLocation(shader_, "shadowMap");
    locShadowMapOn_ = GetShaderLocation(shader_, "shadowMapOn");
    locShadowLight_ = GetShaderLocation(shader_, "shadowLight");
    locShadowStrength_ = GetShaderLocation(shader_, "shadowStrength");
    locTreeSway_ = GetShaderLocation(shader_, "treeSway");
    locHeightMap_ = GetShaderLocation(shader_, "heightMap");
    locHeightRect_ = GetShaderLocation(shader_, "heightRect");
    locSeeThrough_ = GetShaderLocation(shader_, "seeThrough");
    locViewAspect_ = GetShaderLocation(shader_, "viewAspect");
    return true;
}

void GlyphRenderer::unload() {
    if (shader_.id != 0) UnloadShader(shader_);
    shader_ = Shader{};
}

void GlyphRenderer::draw(const GlyphBatch& batch, const GlyphAtlas& atlas, float time) const {
    if (batch.count() == 0 || shader_.id == 0) return;

    // raylib accumule ses propres dessins dans un lot : on le vide d'abord pour
    // garder l'ordre de dessin.
    rlDrawRenderBatchActive();

    // Matrice vue x projection, celle préparée par BeginMode3D(camera).
    const Matrix mvp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    const float columns = static_cast<float>(GlyphAtlas::kColumns);
    const float atlasSize = static_cast<float>(GlyphAtlas::kTextureSize);
    const float sdfPerTexel = GlyphAtlas::kSdfScale / 255.0f;   // en unités 0..1 du shader
    const float soft = softEdges ? 1.0f : 0.0f;
    const int textureUnit = 0;

    rlEnableShader(shader_.id);
    rlSetUniform(locSdfPerTexel_, &sdfPerTexel, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locSoftEdges_, &soft, RL_SHADER_UNIFORM_FLOAT, 1);
    const Vector2 wind = Vector2Normalize(windDirection);
    rlSetUniform(locTime_, &time, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locWindDir_, &wind, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(locWindStrength_, &windStrength, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locPushers_, pushers.data(), RL_SHADER_UNIFORM_VEC4, kMaxPushers);
    // Boîte des pousseurs actifs (+ un segment) : les brins hors de la boîte
    // ne parcourent pas le chemin.
    Vector4 pushBox{1e9f, 1e9f, -1e9f, -1e9f};
    for (const Vector4& p : pushers) {
        if (p.w <= 0.0f) continue;
        const float r = p.z + 1.5f;   // + un segment (1,2 m au plus)
        pushBox = Vector4{std::min(pushBox.x, p.x - r), std::min(pushBox.y, p.y - r), std::max(pushBox.z, p.x + r), std::max(pushBox.w, p.y + r)};
    }
    rlSetUniform(locPushBox_, &pushBox, RL_SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(locBladeFade_, &bladeFade, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(locWindOffset_, &windOffset, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniformMatrix(locMvp_, mvp);
    rlSetUniform(locAtlasColumns_, &columns, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locAtlasSize_, &atlasSize, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locEdge_, &edge, RL_SHADER_UNIFORM_FLOAT, 1);
    // Ombres portées (vue 2D) : texture sur l'unité 3.
    const int shadowUnit = 3;
    const float shadowOn = shadowMap != 0 ? 1.0f : 0.0f;
    rlSetUniform(locShadowMapOn_, &shadowOn, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locShadowLight_, &shadowLight, RL_SHADER_UNIFORM_INT, 1);
    rlSetUniform(locShadowStrength_, &shadowStrength, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locTreeSway_, &treeSway, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locSeeThrough_, &seeThrough, RL_SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(locViewAspect_, &viewAspect, RL_SHADER_UNIFORM_FLOAT, 1);
    // Relief : carte des hauteurs sur l'unité 4 (largeur 0 = pas de relief).
    const int heightUnit = 4;
    const Vector4 rect = heightMap != 0 ? heightRect : Vector4{};
    rlSetUniform(locHeightRect_, &rect, RL_SHADER_UNIFORM_VEC4, 1);
    if (heightMap != 0) {
        rlActiveTextureSlot(heightUnit);
        rlEnableTexture(heightMap);
        rlSetUniform(locHeightMap_, &heightUnit, RL_SHADER_UNIFORM_INT, 1);
    }
    if (shadowMap != 0) {
        rlActiveTextureSlot(shadowUnit);
        rlEnableTexture(shadowMap);
        rlSetUniform(locShadowMap_, &shadowUnit, RL_SHADER_UNIFORM_INT, 1);
    }
    rlActiveTextureSlot(textureUnit);
    rlEnableTexture(atlas.texture().id);
    rlSetUniform(locAtlas_, &textureUnit, RL_SHADER_UNIFORM_INT, 1);

    // Un glyphe doit rester visible vu de dos (rochers, pluie...).
    rlDisableBackfaceCulling();

    if (softEdges) beginSoftEdges();

    // Un seul appel : 6 sommets (le carré) x count() instances.
    rlEnableVertexArray(batch.vao());
    rlDrawVertexArrayInstanced(0, 6, batch.count());
    rlDisableVertexArray();

    if (softEdges) endSoftEdges();
    rlEnableBackfaceCulling();
    rlDisableTexture();
    if (shadowMap != 0) {
        rlActiveTextureSlot(shadowUnit);
        rlDisableTexture();
        rlActiveTextureSlot(textureUnit);
    }
    if (heightMap != 0) {
        rlActiveTextureSlot(heightUnit);
        rlDisableTexture();
        rlActiveTextureSlot(textureUnit);
    }
    rlDisableShader();
}

}  // namespace render
