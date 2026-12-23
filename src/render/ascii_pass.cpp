#include "render/ascii_pass.h"

#include "render/glyph_atlas.h"
#include "render/glyph_renderer.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace render {

namespace {

// Rampe de symboles, du moins encré au plus encré (espace = case vide).
const char* const kRamp = " .,:;-~=+cosxe*%68&#@";
const char* const kEdges = "|-/\\";   // contour vertical, horizontal, montant, descendant


std::vector<float> atlasIndices(const char* text, const GlyphAtlas& atlas, bool spaceIsEmpty) {
    std::vector<float> out;
    int count = 0;
    int* codepoints = LoadCodepoints(text, &count);
    for (int i = 0; i < count && i < 32; ++i) {   // 32 = plus grand tableau ramp[] des shaders
        const int cp = codepoints[i];
        if (spaceIsEmpty && cp == ' ') {
            out.push_back(-1.0f);
            continue;
        }
        const int index = atlas.indexOf(cp);
        if (index < 0) TraceLog(LOG_WARNING, "ASCII: U+%04X not in atlas", cp);
        out.push_back(static_cast<float>(index));
    }
    UnloadCodepoints(codepoints);
    return out;
}

}  // namespace

AsciiPass::~AsciiPass() { unload(); }

void AsciiPass::setRamp(const std::string& ramp, const GlyphAtlas& atlas) {
    ramp_ = atlasIndices(ramp.empty() ? kRamp : ramp.c_str(), atlas, true);
    needles_ = 0;
}

void AsciiPass::setLeafRamps(const std::string& leaves, const std::string& needles, const GlyphAtlas& atlas) {
    setRamp(leaves, atlas);
    std::string all = needles;
    all.erase(std::remove(all.begin(), all.end(), ' '), all.end());
    const std::vector<float> sides = atlasIndices(all.c_str(), atlas, true);
    if (sides.empty() || sides.size() % 3 != 0 || ramp_.size() + sides.size() > 32) {   // 32 : ramp[] des shaders
        TraceLog(LOG_WARNING, "ASCII: needle symbols ignored (three words of the same length, 32 symbols with the leaves)");
        return;
    }
    ramp_.insert(ramp_.end(), sides.begin(), sides.end());
    needles_ = static_cast<int>(sides.size() / 3);
}

bool AsciiPass::load(const std::string& vertexPath, const std::string& fragmentPath, const GlyphAtlas& atlas) {
    unload();
    shader_ = LoadShader(vertexPath.c_str(), fragmentPath.c_str());
    if (!IsShaderValid(shader_) || shader_.id == rlGetShaderIdDefault()) {
        TraceLog(LOG_ERROR, "ASCII: shader failed to load [%s, %s]", vertexPath.c_str(), fragmentPath.c_str());
        shader_ = Shader{};
        return false;
    }
    locAtlas_ = GetShaderLocation(shader_, "atlas");
    locColor_ = GetShaderLocation(shader_, "sceneColor");
    locDepth_ = GetShaderLocation(shader_, "sceneDepth");
    locScreen_ = GetShaderLocation(shader_, "screenSize");
    locAnchor_ = GetShaderLocation(shader_, "anchor");
    locCell_ = GetShaderLocation(shader_, "cellPx");
    locCellInAtlas_ = GetShaderLocation(shader_, "cellInAtlas");
    locAtlasColumns_ = GetShaderLocation(shader_, "atlasColumns");
    locAtlasSize_ = GetShaderLocation(shader_, "atlasSize");
    locSdfPerTexel_ = GetShaderLocation(shader_, "sdfPerTexel");
    locSoft_ = GetShaderLocation(shader_, "softEdges");
    locRamp_ = GetShaderLocation(shader_, "ramp");
    locRampCount_ = GetShaderLocation(shader_, "rampCount");
    locNeedles_ = GetShaderLocation(shader_, "needles");
    locEdgeGlyphs_ = GetShaderLocation(shader_, "edgeGlyphs");
    locEdgeThreshold_ = GetShaderLocation(shader_, "edgeThreshold");
    locExposure_ = GetShaderLocation(shader_, "exposure");
    locForcedDepth_ = GetShaderLocation(shader_, "forcedDepth");
    locBackgroundScale_ = GetShaderLocation(shader_, "backgroundScale");
    locBold_ = GetShaderLocation(shader_, "bold");

    setRamp({}, atlas);
    const std::vector<float> edges = atlasIndices(kEdges, atlas, false);
    for (size_t i = 0; i < 4 && i < edges.size(); ++i) edgeGlyphs_[i] = edges[i];

    // Rectangle plein écran, directement en coordonnées d'écran normalisées.
    const float quad[] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    vao_ = rlLoadVertexArray();
    rlEnableVertexArray(vao_);
    vbo_ = rlLoadVertexBuffer(quad, sizeof(quad), false);
    rlSetVertexAttribute(0, 2, RL_FLOAT, false, 0, 0);
    rlEnableVertexAttribute(0);
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    return true;
}

void AsciiPass::unload() {
    if (target_.id != 0) UnloadRenderTexture(target_);   // libère aussi la texture de profondeur
    target_ = RenderTexture2D{};
    if (vao_ != 0) rlUnloadVertexArray(vao_);
    if (vbo_ != 0) rlUnloadVertexBuffer(vbo_);
    vao_ = vbo_ = 0;
    if (shader_.id != 0) UnloadShader(shader_);
    shader_ = Shader{};
}

void AsciiPass::begin(int width, int height) {
    if (target_.id == 0 || target_.texture.width != width || target_.texture.height != height) {
        if (target_.id != 0) UnloadRenderTexture(target_);
        // Image cachée « maison » : couleur RGBA + profondeur dans une TEXTURE
        // (LoadRenderTexture de raylib met la profondeur dans un tampon
        // illisible par un shader).
        target_ = RenderTexture2D{};
        target_.id = rlLoadFramebuffer();
        target_.texture.id = rlLoadTexture(nullptr, width, height, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
        target_.texture.width = width;
        target_.texture.height = height;
        target_.texture.mipmaps = 1;
        target_.texture.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        target_.depth.id = rlLoadTextureDepth(width, height, false);
        target_.depth.width = width;
        target_.depth.height = height;
        target_.depth.mipmaps = 1;
        target_.depth.format = 19;   // profondeur 24 bits (valeur interne de raylib)
        rlEnableFramebuffer(target_.id);
        rlFramebufferAttach(target_.id, target_.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
        rlFramebufferAttach(target_.id, target_.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        if (!rlFramebufferComplete(target_.id)) TraceLog(LOG_ERROR, "ASCII: offscreen framebuffer incomplete");
        rlDisableFramebuffer();
        SetTextureFilter(target_.texture, TEXTURE_FILTER_POINT);
    }
    BeginTextureMode(target_);
    // Zone utile seulement (effacement compris), et deux cases autour : une
    // case coupée par le bord y lit encore (ce qui reste plus loin d'une
    // image précédente ne gêne pas).
    if (region.width > 0.0f) beginRegion(2.0f * std::max(cellPixels.x, cellPixels.y) * static_cast<float>(height) / 720.0f);
    ClearBackground(BLANK);   // alpha 0 = « rien ici »
}

void AsciiPass::end() {
    if (region.width > 0.0f) {
        rlDrawRenderBatchActive();   // ce qui attend dans le lot de raylib, encore dans la zone
        rlDisableScissorTest();
    }
    EndTextureMode();
}

void AsciiPass::beginRegion(float margin) const {
    // Arrondi vers l'extérieur, dans l'image.
    const float w = static_cast<float>(target_.texture.width), h = static_cast<float>(target_.texture.height);
    const int x0 = static_cast<int>(std::floor(std::clamp(region.x - margin, 0.0f, w)));
    const int y0 = static_cast<int>(std::floor(std::clamp(region.y - margin, 0.0f, h)));
    const int x1 = static_cast<int>(std::ceil(std::clamp(region.x + region.width + margin, 0.0f, w)));
    const int y1 = static_cast<int>(std::ceil(std::clamp(region.y + region.height + margin, 0.0f, h)));
    // rlScissor compte depuis le bas de l'image (même taille que l'écran).
    rlEnableScissorTest();
    rlScissor(x0, static_cast<int>(h) - y1, std::max(x1 - x0, 0), std::max(y1 - y0, 0));
}

void AsciiPass::draw(const GlyphAtlas& atlas, Vector2 anchor) const {
    const float scale = static_cast<float>(target_.texture.height) / 720.0f;
    drawCells(atlas, anchor, Vector2{cellPixels.x * scale, cellPixels.y * scale});
}

void AsciiPass::drawCells(const GlyphAtlas& atlas, Vector2 anchor, Vector2 cellPx) const {
    if (shader_.id == 0 || target_.id == 0) return;
    rlDrawRenderBatchActive();

    const float width = static_cast<float>(target_.texture.width);
    const float height = static_cast<float>(target_.texture.height);
    const float screen[2] = {width, height};
    // gl_FragCoord a son origine en bas à gauche : on retourne l'axe vertical.
    const float anchorGl[2] = {anchor.x, height - anchor.y};
    const float cell[2] = {cellPx.x, cellPx.y};
    const float cellInAtlas[2] = {glyphBox.x, glyphBox.y};
    const float columns = static_cast<float>(GlyphAtlas::kColumns);
    const float atlasSize = static_cast<float>(GlyphAtlas::kTextureSize);
    const float sdfPerTexel = GlyphAtlas::kSdfScale / 255.0f;
    const float soft = softEdges ? 1.0f : 0.0f;
    const float needles = static_cast<float>(needles_);
    const float rampCount = static_cast<float>(ramp_.size()) - 3.0f * needles;
    const int atlasUnit = 0, colorUnit = 1, depthUnit = 2;

    rlEnableShader(shader_.id);
    rlSetUniform(locScreen_, screen, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(locAnchor_, anchorGl, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(locCell_, cell, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(locCellInAtlas_, cellInAtlas, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(locAtlasColumns_, &columns, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locAtlasSize_, &atlasSize, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locSdfPerTexel_, &sdfPerTexel, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locSoft_, &soft, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRamp_, ramp_.data(), RL_SHADER_UNIFORM_FLOAT, static_cast<int>(ramp_.size()));
    rlSetUniform(locRampCount_, &rampCount, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locNeedles_, &needles, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locEdgeGlyphs_, edgeGlyphs_, RL_SHADER_UNIFORM_FLOAT, 4);
    rlSetUniform(locEdgeThreshold_, &edgeThreshold, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locExposure_, &exposure, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locForcedDepth_, &forcedDepth, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locBackgroundScale_, &backgroundScale, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locBold_, &bold, RL_SHADER_UNIFORM_FLOAT, 1);

    rlActiveTextureSlot(colorUnit);
    rlEnableTexture(target_.texture.id);
    rlSetUniform(locColor_, &colorUnit, RL_SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(depthUnit);
    rlEnableTexture(target_.depth.id);
    rlSetUniform(locDepth_, &depthUnit, RL_SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(atlasUnit);
    rlEnableTexture(atlas.texture().id);
    rlSetUniform(locAtlas_, &atlasUnit, RL_SHADER_UNIFORM_INT, 1);

    rlDisableBackfaceCulling();
    if (softEdges) beginSoftEdges();
    if (region.width > 0.0f) beginRegion();   // rectangle plein écran, mais pixels de la zone seulement
    rlEnableVertexArray(vao_);
    rlDrawVertexArray(0, 6);
    rlDisableVertexArray();
    if (region.width > 0.0f) rlDisableScissorTest();
    if (softEdges) endSoftEdges();
    rlEnableBackfaceCulling();

    rlActiveTextureSlot(depthUnit);
    rlDisableTexture();
    rlActiveTextureSlot(colorUnit);
    rlDisableTexture();
    rlActiveTextureSlot(atlasUnit);
    rlDisableTexture();
    rlDisableShader();
}

}  // namespace render
