#include "render/stone_renderer.h"
#include "render/shader_loader.h"

#include "render/glyph_atlas.h"

#include <raymath.h>
#include <rlgl.h>

namespace render {

namespace {

constexpr float kCellInAtlasX = 0.60f;   // boîte d'un caractère dans sa case d'atlas
constexpr float kCellInAtlasY = 0.85f;

Vector3 toVec(Color c) {
    return Vector3{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f};
}

}  // namespace

StoneRenderer::~StoneRenderer() { unload(); }

bool StoneRenderer::load(const std::string& vertexPath, const std::string& fragmentPath) {
    shader_ = loadShaderWithIncludes(vertexPath, fragmentPath);
    if (shader_.id == 0) {
        TraceLog(LOG_ERROR, "STONE: shader failed to load [%s, %s]", vertexPath.c_str(), fragmentPath.c_str());
        shader_ = Shader{};
        return false;
    }
    locAtlasColumns_ = GetShaderLocation(shader_, "atlasColumns");
    locAtlasSize_ = GetShaderLocation(shader_, "atlasSize");
    locSdfPerTexel_ = GetShaderLocation(shader_, "sdfPerTexel");
    locCellInAtlas_ = GetShaderLocation(shader_, "cellInAtlas");
    locCellSize_ = GetShaderLocation(shader_, "cellSize");
    locRamp_ = GetShaderLocation(shader_, "ramp");
    locRampCount_ = GetShaderLocation(shader_, "rampCount");
    locExposure_ = GetShaderLocation(shader_, "exposure");
    locDark_ = GetShaderLocation(shader_, "darkColor");
    locLight_ = GetShaderLocation(shader_, "litColor");
    locBackground_ = GetShaderLocation(shader_, "backgroundColor");
    locTextMode_ = GetShaderLocation(shader_, "textMode");
    locCliffNormalY_ = GetShaderLocation(shader_, "cliffNormalY");
    material_ = LoadMaterialDefault();
    material_.shader = shader_;
    return true;
}

void StoneRenderer::unload() {
    if (material_.maps != nullptr) MemFree(material_.maps);   // le shader est libéré à part
    material_ = Material{};
    if (shader_.id != 0) UnloadShader(shader_);
    shader_ = Shader{};
}

void StoneRenderer::setStyle(const StoneStyle& style, const GlyphAtlas& atlas) {
    style_ = style;
    ramp_.clear();
    int count = 0;
    int* codepoints = LoadCodepoints(style.ramp.c_str(), &count);
    for (int i = 0; i < count && ramp_.size() < 32; ++i) {   // 32 = taille de ramp[] dans stone.fs
        if (codepoints[i] == ' ') {
            ramp_.push_back(-1.0f);
            continue;
        }
        const int index = atlas.indexOf(codepoints[i]);
        if (index < 0) {
            TraceLog(LOG_WARNING, "STONE: U+%04X not in atlas", codepoints[i]);
            continue;
        }
        ramp_.push_back(static_cast<float>(index));
    }
    UnloadCodepoints(codepoints);
}

void StoneRenderer::draw(const Mesh& mesh, const GlyphAtlas& atlas) const {
    if (shader_.id == 0 || mesh.vertexCount == 0 || ramp_.empty() || material_.maps == nullptr) return;

    const float columns = static_cast<float>(GlyphAtlas::kColumns);
    const float atlasSize = static_cast<float>(GlyphAtlas::kTextureSize);
    const float sdfPerTexel = GlyphAtlas::kSdfScale / 255.0f;
    const float cellInAtlas[2] = {kCellInAtlasX, kCellInAtlasY};
    const float rampCount = static_cast<float>(ramp_.size());
    // Blocs de texte : lettres sombres plus claires (elles restent lisibles).
    const Vector3 dark = toVec(textMode ? style_.textDark : style_.dark);
    const Vector3 lit = toVec(style_.light), background = toVec(style_.background);

    SetShaderValue(shader_, locAtlasColumns_, &columns, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locAtlasSize_, &atlasSize, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locSdfPerTexel_, &sdfPerTexel, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locCellInAtlas_, cellInAtlas, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader_, locCellSize_, &style_.cellSize, SHADER_UNIFORM_VEC2);
    SetShaderValueV(shader_, locRamp_, ramp_.data(), SHADER_UNIFORM_FLOAT, static_cast<int>(ramp_.size()));
    SetShaderValue(shader_, locRampCount_, &rampCount, SHADER_UNIFORM_FLOAT);
    const float exposure = textMode ? style_.textExposure : style_.exposure;
    SetShaderValue(shader_, locExposure_, &exposure, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locDark_, &dark, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locLight_, &lit, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locBackground_, &background, SHADER_UNIFORM_VEC3);
    const float text = textMode ? 1.0f : 0.0f;
    SetShaderValue(shader_, locTextMode_, &text, SHADER_UNIFORM_FLOAT);
    // Normale d'une pente de cliffSlope : composante verticale 1 / sqrt(1 + s²).
    const float cliffNormalY = 1.0f / std::sqrt(1.0f + cliffSlope * cliffSlope);
    SetShaderValue(shader_, locCliffNormalY_, &cliffNormalY, SHADER_UNIFORM_FLOAT);

    // DrawMesh lie la texture du matériau (l'atlas) en « texture0 » et
    // fournit les matrices (mvp, matModel) au shader.
    material_.maps[MATERIAL_MAP_DIFFUSE].texture = atlas.texture();
    DrawMesh(mesh, material_, MatrixIdentity());
}

}  // namespace render
