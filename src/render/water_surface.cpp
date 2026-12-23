#include "render/water_surface.h"

#include "render/glyph_atlas.h"
#include "render/glyph_renderer.h"
#include "render/shader_loader.h"
#include "world/island.h"
#include "world/rivers.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace render {

namespace {

// Rampe de symboles, du moins encré au plus encré. L'espace = case vide.
const char* const kWaterRamp = " .-=~+*o#%@";


constexpr float kMaskMargin = 1.4f;        // masque couvrant 1,4 rayon autour du centre
constexpr float kPlaneMargin = 8.0f;       // plan d'eau jusqu'à 8 rayons (horizon)

// Part de la case d'atlas (64 px) occupée par un caractère : la boîte du
// caractère monospace, pour que les symboles se touchent comme dans un terminal.
constexpr float kCellInAtlasX = 0.60f;
constexpr float kCellInAtlasY = 0.85f;

}  // namespace

WaterSurface::~WaterSurface() { unload(); }

bool WaterSurface::load(const std::string& vertexPath, const std::string& fragmentPath, const GlyphAtlas& atlas) {
    if (shader_.id != 0) UnloadShader(shader_);
    shader_ = loadShaderWithIncludes(vertexPath, fragmentPath);
    if (shader_.id == 0) {
        TraceLog(LOG_ERROR, "WATER: shader failed to load [%s, %s]", vertexPath.c_str(), fragmentPath.c_str());
        shader_ = Shader{};
        return false;
    }
    locMvp_ = GetShaderLocation(shader_, "mvp");
    locAtlas_ = GetShaderLocation(shader_, "atlas");
    locMask_ = GetShaderLocation(shader_, "waterMask");
    locAtlasColumns_ = GetShaderLocation(shader_, "atlasColumns");
    locAtlasSize_ = GetShaderLocation(shader_, "atlasSize");
    locSdfPerTexel_ = GetShaderLocation(shader_, "sdfPerTexel");
    locSoftEdges_ = GetShaderLocation(shader_, "softEdges");
    locMaskRect_ = GetShaderLocation(shader_, "maskRect");
    locTime_ = GetShaderLocation(shader_, "time");
    locRainSplash_ = GetShaderLocation(shader_, "rainSplash");
    locMoonLight_ = GetShaderLocation(shader_, "moonLight");
    locCellSize_ = GetShaderLocation(shader_, "cellSize");
    locCellInAtlas_ = GetShaderLocation(shader_, "cellInAtlas");
    locPixelsPerMeter_ = GetShaderLocation(shader_, "pixelsPerMeter");
    locCellPixels_ = GetShaderLocation(shader_, "cellPixels");
    locReflectionFlip_ = GetShaderLocation(shader_, "reflectionFlip");
    locEye2d_ = GetShaderLocation(shader_, "eye2d");
    locMaskMeters_ = GetShaderLocation(shader_, "maskMeters");
    locWadeDistance_ = GetShaderLocation(shader_, "wadeDistance");
    locRamp_ = GetShaderLocation(shader_, "ramp");
    locRampCount_ = GetShaderLocation(shader_, "rampCount");
    locExposure_ = GetShaderLocation(shader_, "exposure");
    locWaveStrength_ = GetShaderLocation(shader_, "waveStrength");
    locReflectionTex_ = GetShaderLocation(shader_, "reflectionTex");
    locViewProj_ = GetShaderLocation(shader_, "viewProj");
    locReflectionStrength_ = GetShaderLocation(shader_, "reflectionStrength");
    locRings_ = GetShaderLocation(shader_, "rings");
    locRingSpeed_ = GetShaderLocation(shader_, "ringSpeed");
    locRingLife_ = GetShaderLocation(shader_, "ringLife");
    locRingStrength_ = GetShaderLocation(shader_, "ringStrength");
    locRingWavelength_ = GetShaderLocation(shader_, "ringWavelength");
    locRingWidth_ = GetShaderLocation(shader_, "ringWidth");
    locRingBrightness_ = GetShaderLocation(shader_, "ringBrightness");
    locRingGlyphs_ = GetShaderLocation(shader_, "ringGlyphs");
    locWake_ = GetShaderLocation(shader_, "wake");
    locWakeBox_ = GetShaderLocation(shader_, "wakeBox");
    locWakeLife_ = GetShaderLocation(shader_, "wakeLife");
    locWakeWidth_ = GetShaderLocation(shader_, "wakeWidth");
    locBodyId_ = GetShaderLocation(shader_, "bodyId");
    locShoreNoise_ = GetShaderLocation(shader_, "shoreNoise");
    locBodyMask_ = GetShaderLocation(shader_, "waterBody");
    locRiverMode_ = GetShaderLocation(shader_, "riverMode");
    locShoreSeed_ = GetShaderLocation(shader_, "shoreSeed");

    // Rampe : numéro de case d'atlas de chaque symbole (-1 pour l'espace).
    ramp_.clear();
    int count = 0;
    int* codepoints = LoadCodepoints(kWaterRamp, &count);
    for (int i = 0; i < count; ++i) {
        const int index = codepoints[i] == ' ' ? -1 : atlas.indexOf(codepoints[i]);
        if (codepoints[i] != ' ' && index < 0) {
            TraceLog(LOG_WARNING, "WATER: U+%04X not in atlas", codepoints[i]);
            continue;
        }
        ramp_.push_back(static_cast<float>(index));
    }
    UnloadCodepoints(codepoints);
    return !ramp_.empty();
}

void WaterSurface::build(const world::Island& island) {
    // Masque : pour chaque texel, la distance lisse à la côte (m). Le filtrage
    // bilinéaire de la texture donne une côte lisse entre les texels ; le
    // shader la ramène à 0..1 (côte à 0,5) avec kMaskMeters.
    constexpr float kMaskMeters = 32.0f;   // eau « au large » à 16 m de la côte (écume, fond)
    const world::Bounds b = island.bounds();
    const float w = b.x1 - b.x0, d = b.z1 - b.z0;
    // Carte : un texel par case de ses grilles, centres alignés : le
    // filtrage bilinéaire du GPU refait exactement la lecture du moteur, la
    // côte de l'eau tombe pile sur celle du sable. Île de test : ~10 cm par
    // texel. Au plus 4096 texels de côté.
    const float cellSize = island.mapCellSize();
    const float texel = cellSize > 0.0f ? cellSize : std::max(0.1f, std::max(w, d) / 4096.0f);
    const int resX = std::clamp(static_cast<int>(std::lround(w / texel)), 2, 4096);
    const int resZ = std::clamp(static_cast<int>(std::lround(d / texel)), 2, 4096);
    // Distance lisse à la côte (m, flottants : sans arrondi ; le shader
    // ajoute le bruit des côtes) et numéro de l'étendue d'eau (mer 0, lacs
    // 1+ ; sur la terre, la plus proche), lu sans filtrage.
    std::vector<float> distances(static_cast<size_t>(resX) * resZ);
    std::vector<unsigned char> bodyIds(static_cast<size_t>(resX) * resZ);
    for (int j = 0; j < resZ; ++j) {
        const float z = b.z0 + (static_cast<float>(j) + 0.5f) / resZ * d;
        for (int i = 0; i < resX; ++i) {
            const float x = b.x0 + (static_cast<float>(i) + 0.5f) / resX * w;
            const size_t k = static_cast<size_t>(j) * resX + i;
            distances[k] = std::clamp(island.smoothCoastDistance(x, z), -64.0f, 64.0f);
            bodyIds[k] = static_cast<unsigned char>(std::clamp(island.waterBodyAt(x, z), 0, 255));
        }
    }
    Image image{};
    image.data = distances.data();
    image.width = resX;
    image.height = resZ;
    image.mipmaps = 1;
    image.format = PIXELFORMAT_UNCOMPRESSED_R32;
    if (mask_.id != 0) UnloadTexture(mask_);
    mask_ = LoadTextureFromImage(image);
    SetTextureFilter(mask_, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(mask_, TEXTURE_WRAP_CLAMP);   // hors du masque : la valeur du bord, donc de l'eau
    image.data = bodyIds.data();
    image.format = PIXELFORMAT_UNCOMPRESSED_GRAYSCALE;
    if (bodyMask_.id != 0) UnloadTexture(bodyMask_);
    bodyMask_ = LoadTextureFromImage(image);
    SetTextureFilter(bodyMask_, TEXTURE_FILTER_POINT);
    SetTextureWrap(bodyMask_, TEXTURE_WRAP_CLAMP);
    maskRect_ = Vector4{b.x0, b.z0, w, d};
    maskMeters_ = kMaskMeters;
    shoreNoise_ = island.shoreNoise();
    shoreSeed_ = static_cast<int>(island.seed() + 1201U);

    // Plan de la mer : deux triangles à y = 0, bien au-delà de la carte.
    // Puis un rectangle par lac, à son niveau (rives comprises).
    const float margin = std::max(w, d) * 0.5f * (kPlaneMargin / kMaskMargin);
    auto quad = [](std::vector<float>& v, float x0, float z0, float x1, float z1, float y) {
        const float q[] = {x0, y, z0, x0, y, z1, x1, y, z1, x0, y, z0, x1, y, z1, x1, y, z0};
        v.insert(v.end(), std::begin(q), std::end(q));
    };
    std::vector<float> vertices;
    quad(vertices, b.x0 - margin, b.z0 - margin, b.x1 + margin, b.z1 + margin, 0.0f);
    const std::vector<world::WaterBody>& bodies = island.waterBodies();
    for (size_t i = 1; i < bodies.size(); ++i) {
        const world::Bounds& r = bodies[i].bounds;
        quad(vertices, r.x0, r.z0, r.x1, r.z1, bodies[i].level);
    }
    bodies_ = static_cast<int>(vertices.size() / 18);   // 6 sommets de 3 nombres par rectangle
    if (vao_ != 0) rlUnloadVertexArray(vao_);
    if (vbo_ != 0) rlUnloadVertexBuffer(vbo_);
    vao_ = rlLoadVertexArray();
    rlEnableVertexArray(vao_);
    vbo_ = rlLoadVertexBuffer(vertices.data(), static_cast<int>(vertices.size() * sizeof(float)), false);
    rlSetVertexAttribute(0, 3, RL_FLOAT, false, 0, 0);
    rlEnableVertexAttribute(0);
    rlDisableVertexArray();
    rlDisableVertexBuffer();

    // Rivières : un ruban par rivière, à son niveau (qui descend vers
    // l'aval). En travers : bord, axe, bord ; distance à la berge = demi-
    // largeur - écart à l'axe (exacte, linéaire de chaque côté), négative
    // sous la berge : le ruban la dépasse, et le shader y ajoute le bruit qui
    // la rend irrégulière (pas de fente, pas de bord droit). Sommets
    // décalés le long de la normale moyenne des deux segments voisins
    // (coins en onglet : pas de trou dans les virages). Bouts en demi-cercle,
    // comme le lit.
    if (riverVao_ != 0) rlUnloadVertexArray(riverVao_);
    if (riverVbo_ != 0) rlUnloadVertexBuffer(riverVbo_);
    riverVao_ = riverVbo_ = 0;
    riverVertices_ = 0;
    if (const world::RiverNetwork* rivers = island.rivers()) {
        std::vector<float> data;
        const float speed = rivers->flowSpeed();
        for (const world::RiverNetwork::Polyline& line : rivers->rivers()) {
            const size_t n = line.x.size();
            if (n < 2) continue;
            struct Column {
                float lx, lz, rx, rz, cx, cz, y, half, fx, fz, overlap, rough;
            };
            std::vector<Column> cols(n);
            for (size_t i = 0; i < n; ++i) {
                auto dir = [&](size_t a, size_t b) {
                    const float dx = line.x[b] - line.x[a], dz = line.z[b] - line.z[a];
                    const float len = std::max(std::hypot(dx, dz), 1e-4f);
                    return Vector2{dx / len, dz / len};
                };
                const Vector2 prev = i > 0 ? dir(i - 1, i) : dir(0, 1);
                const Vector2 next = i + 1 < n ? dir(i, i + 1) : dir(n - 2, n - 1);
                Vector2 tangent = Vector2Normalize(Vector2Add(prev, next));
                if (Vector2Length(tangent) < 0.5f) tangent = next;
                const float miter = 1.0f / std::max(Vector2DotProduct(tangent, next), 0.5f);
                const Vector2 normal{-tangent.y, tangent.x};
                // Débord sous la berge : au-delà de la plus grande avancée de
                // l'eau et des 30 cm où le shader s'arrête.
                const float rough = world::RiverNetwork::roughness(line.halfWidth[i]);
                const float overlap = rough + 0.35f;
                const float reach = (line.halfWidth[i] + overlap) * miter;
                const float cx = line.x[i], cz = line.z[i];
                cols[i] = Column{cx - normal.x * reach, cz - normal.y * reach, cx + normal.x * reach, cz + normal.y * reach,
                                 cx, cz, line.level[i], line.halfWidth[i], tangent.x * speed, tangent.y * speed, overlap, rough};
            }
            auto put = [&](float x, float z, const Column& c, float bank) {
                const float v[] = {x, c.y, z, bank, c.fx, c.fz, c.rough};
                data.insert(data.end(), std::begin(v), std::end(v));
            };
            for (const Column* c : {&cols.front(), &cols.back()}) {   // demi-cercle autour du premier et du dernier point
                const float start = std::atan2(c->lz - c->cz, c->lx - c->cx), turn = c == &cols.front() ? -PI : PI;
                const float reach = c->half + c->overlap;
                constexpr int kSides = 12;
                for (int k = 0; k < kSides; ++k) {
                    put(c->cx, c->cz, *c, c->half);
                    for (const int e : {k, k + 1}) {
                        const float a = start + turn * static_cast<float>(e) / kSides;
                        put(c->cx + std::cos(a) * reach, c->cz + std::sin(a) * reach, *c, -c->overlap);
                    }
                }
            }
            for (size_t i = 0; i + 1 < n; ++i) {
                const Column& p = cols[i];
                const Column& q = cols[i + 1];
                // Moitié gauche (bord -> axe) puis moitié droite (axe -> bord).
                put(p.lx, p.lz, p, -p.overlap); put(p.cx, p.cz, p, p.half); put(q.lx, q.lz, q, -q.overlap);
                put(q.lx, q.lz, q, -q.overlap); put(p.cx, p.cz, p, p.half); put(q.cx, q.cz, q, q.half);
                put(p.cx, p.cz, p, p.half); put(p.rx, p.rz, p, -p.overlap); put(q.cx, q.cz, q, q.half);
                put(q.cx, q.cz, q, q.half); put(p.rx, p.rz, p, -p.overlap); put(q.rx, q.rz, q, -q.overlap);
            }
        }
        riverVertices_ = static_cast<int>(data.size() / 7);
        if (riverVertices_ > 0) {
            constexpr int kStride = 7 * sizeof(float);
            riverVao_ = rlLoadVertexArray();
            rlEnableVertexArray(riverVao_);
            riverVbo_ = rlLoadVertexBuffer(data.data(), static_cast<int>(data.size() * sizeof(float)), false);
            rlSetVertexAttribute(0, 3, RL_FLOAT, false, kStride, 0);
            rlEnableVertexAttribute(0);
            rlSetVertexAttribute(1, 1, RL_FLOAT, false, kStride, 3 * sizeof(float));
            rlEnableVertexAttribute(1);
            rlSetVertexAttribute(2, 2, RL_FLOAT, false, kStride, 4 * sizeof(float));
            rlEnableVertexAttribute(2);
            rlSetVertexAttribute(3, 1, RL_FLOAT, false, kStride, 6 * sizeof(float));
            rlEnableVertexAttribute(3);
            rlDisableVertexArray();
            rlDisableVertexBuffer();
        }
    }
}

void WaterSurface::setStyle(const WaterStyle& style, const GlyphAtlas& atlas) {
    style_ = style;
    // Symboles réservés aux crêtes : 1er = crête faible, 2e = crête forte
    // (un seul symbole : utilisé pour les deux).
    ringGlyphs_[0] = ringGlyphs_[1] = -1.0f;
    int count = 0;
    int* codepoints = LoadCodepoints(style.ringSymbols.c_str(), &count);
    for (int i = 0; i < count && i < 2; ++i) {
        const int index = atlas.indexOf(codepoints[i]);
        if (index < 0) TraceLog(LOG_WARNING, "WATER: ring symbol U+%04X not in atlas", codepoints[i]);
        ringGlyphs_[i] = static_cast<float>(index);
    }
    if (count == 1) ringGlyphs_[1] = ringGlyphs_[0];
    UnloadCodepoints(codepoints);
}

Camera3D WaterSurface::beginReflection(const Camera3D& camera, int screenWidth, int screenHeight, float level) {
    const int w = std::max(screenWidth / 2, 1);
    const int h = std::max(screenHeight / 2, 1);
    if (reflection_.id == 0 || reflection_.texture.width != w || reflection_.texture.height != h) {
        if (reflection_.id != 0) UnloadRenderTexture(reflection_);
        reflection_ = LoadRenderTexture(w, h);
        SetTextureFilter(reflection_.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(reflection_.texture, TEXTURE_WRAP_CLAMP);
    }
    BeginTextureMode(reflection_);
    ClearBackground(BLANK);   // alpha 0 = rien de reflété (le ciel prendra le relais)

    // Caméra symétrique par rapport au plan de l'eau (y = level). Son image,
    // retournée verticalement, est exactement le reflet vu depuis la caméra.
    Camera3D mirror = camera;
    mirror.position.y = 2.0f * level - camera.position.y;
    mirror.target.y = 2.0f * level - camera.target.y;
    return mirror;
}

void WaterSurface::endReflection() {
    EndTextureMode();
}

void WaterSurface::unload() {
    if (reflection_.id != 0) UnloadRenderTexture(reflection_);
    reflection_ = RenderTexture2D{};
    if (vao_ != 0) rlUnloadVertexArray(vao_);
    if (vbo_ != 0) rlUnloadVertexBuffer(vbo_);
    if (riverVao_ != 0) rlUnloadVertexArray(riverVao_);
    if (riverVbo_ != 0) rlUnloadVertexBuffer(riverVbo_);
    riverVao_ = riverVbo_ = 0;
    riverVertices_ = 0;
    if (mask_.id != 0) UnloadTexture(mask_);
    if (bodyMask_.id != 0) UnloadTexture(bodyMask_);
    if (shader_.id != 0) UnloadShader(shader_);
    vao_ = vbo_ = 0;
    mask_ = Texture2D{};
    bodyMask_ = Texture2D{};
    shader_ = Shader{};
}

void WaterSurface::draw(const GlyphAtlas& atlas, float time) const {
    if (shader_.id == 0 || vao_ == 0) return;
    rlDrawRenderBatchActive();

    const Matrix mvp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    const float columns = static_cast<float>(GlyphAtlas::kColumns);
    const float atlasSize = static_cast<float>(GlyphAtlas::kTextureSize);
    const float sdfPerTexel = GlyphAtlas::kSdfScale / 255.0f;
    const float soft = softEdges ? 1.0f : 0.0f;
    const float rampCount = static_cast<float>(ramp_.size());
    const float cellInAtlas[2] = {kCellInAtlasX, kCellInAtlasY};
    const int atlasUnit = 0;
    const int maskUnit = 1;
    const int reflectionUnit = 2;

    rlEnableShader(shader_.id);
    rlSetUniformMatrix(locMvp_, mvp);
    rlSetUniform(locAtlasColumns_, &columns, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locAtlasSize_, &atlasSize, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locSdfPerTexel_, &sdfPerTexel, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locSoftEdges_, &soft, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locMaskRect_, &maskRect_, RL_SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(locTime_, &time, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRainSplash_, &rainSplash, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locMoonLight_, &moonLight, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locCellSize_, &style_.cellSize, RL_SHADER_UNIFORM_VEC2, 1);
    // Taille des cases à l'écran : projection (1 / tan(fov / 2)) et hauteur
    // de l'image ; cases à la même échelle que celles du personnage.
    const float height = static_cast<float>(GetRenderHeight());
    const float pixelsPerMeter = rlGetMatrixProjection().m5 * height * 0.5f;
    const float cellPixels = style_.cellPixels * height / 720.0f;
    rlSetUniform(locPixelsPerMeter_, &pixelsPerMeter, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locCellPixels_, &cellPixels, RL_SHADER_UNIFORM_FLOAT, 1);
    const float flip = reflectionFlip ? 1.0f : 0.0f;
    rlSetUniform(locReflectionFlip_, &flip, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locEye2d_, &eye2d, RL_SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(locMaskMeters_, &maskMeters_, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locShoreNoise_, &shoreNoise_, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locShoreSeed_, &shoreSeed_, RL_SHADER_UNIFORM_INT, 1);
    rlSetUniform(locWadeDistance_, &wadeDistance, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniformMatrix(locViewProj_, mvp);   // plan d'eau sans transformation : mvp = vue x projection
    const float waves = style_.waveStrength * waveScale;
    rlSetUniform(locWaveStrength_, &waves, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locReflectionStrength_, &style_.reflection, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRings_, rings.data(), RL_SHADER_UNIFORM_VEC4, kMaxRings);
    rlSetUniform(locRingSpeed_, &style_.ringSpeed, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRingLife_, &style_.ringLife, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRingStrength_, &style_.ringStrength, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRingWavelength_, &style_.ringWavelength, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRingWidth_, &style_.ringWidth, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRingBrightness_, &style_.ringBrightness, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locRingGlyphs_, ringGlyphs_, RL_SHADER_UNIFORM_FLOAT, 2);
    // Boîte du sillage (bras du V au plus large, + un segment) : le shader ne
    // parcourt le chemin que pour les cases dedans.
    Vector4 wakeBox{1e9f, 1e9f, -1e9f, -1e9f};
    for (const Vector4& p : wake) {
        if (p.w <= 0.0f || time - p.z > kWakeLife) continue;
        const float r = wakeWidth + 0.36f * p.w * kWakeLife + 3.0f;
        wakeBox = Vector4{std::min(wakeBox.x, p.x - r), std::min(wakeBox.y, p.y - r), std::max(wakeBox.z, p.x + r), std::max(wakeBox.w, p.y + r)};
    }
    const float wakeLife = kWakeLife;
    rlSetUniform(locWake_, wake.data(), RL_SHADER_UNIFORM_VEC4, kWakePoints);
    rlSetUniform(locWakeBox_, &wakeBox, RL_SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(locWakeLife_, &wakeLife, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locWakeWidth_, &wakeWidth, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locCellInAtlas_, cellInAtlas, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(locRamp_, ramp_.data(), RL_SHADER_UNIFORM_FLOAT, static_cast<int>(ramp_.size()));
    rlSetUniform(locRampCount_, &rampCount, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(locExposure_, &style_.exposure, RL_SHADER_UNIFORM_FLOAT, 1);

    // Quatre textures : l'atlas (unité 0), le masque (1), le reflet (2), les
    // étendues d'eau (3).
    const int bodyUnit = 3;
    rlActiveTextureSlot(bodyUnit);
    rlEnableTexture(bodyMask_.id);
    rlSetUniform(locBodyMask_, &bodyUnit, RL_SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(reflectionUnit);
    rlEnableTexture(reflection_.texture.id);
    rlSetUniform(locReflectionTex_, &reflectionUnit, RL_SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(maskUnit);
    rlEnableTexture(mask_.id);
    rlSetUniform(locMask_, &maskUnit, RL_SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(atlasUnit);
    rlEnableTexture(atlas.texture().id);
    rlSetUniform(locAtlas_, &atlasUnit, RL_SHADER_UNIFORM_INT, 1);

    rlDisableBackfaceCulling();
    if (softEdges) beginSoftEdges();
    rlEnableVertexArray(vao_);
    // Une étendue d'eau à la fois : son numéro (le shader abandonne les points
    // où le masque en indique une autre).
    const float planes = 0.0f, ribbons = 1.0f;
    rlSetUniform(locRiverMode_, &planes, RL_SHADER_UNIFORM_FLOAT, 1);
    for (int body = 0; body < bodies_; ++body) {
        const float id = static_cast<float>(body);
        rlSetUniform(locBodyId_, &id, RL_SHADER_UNIFORM_FLOAT, 1);
        rlDrawVertexArray(body * 6, 6);
    }
    rlDisableVertexArray();
    // Rivières : après la mer et les lacs (elles passent par-dessus à leur
    // embouchure).
    if (riverVao_ != 0) {
        rlSetUniform(locRiverMode_, &ribbons, RL_SHADER_UNIFORM_FLOAT, 1);
        rlEnableVertexArray(riverVao_);
        rlDrawVertexArray(0, riverVertices_);
        rlDisableVertexArray();
    }
    if (softEdges) endSoftEdges();
    rlEnableBackfaceCulling();

    rlActiveTextureSlot(bodyUnit);
    rlDisableTexture();
    rlActiveTextureSlot(reflectionUnit);
    rlDisableTexture();
    rlActiveTextureSlot(maskUnit);
    rlDisableTexture();
    rlActiveTextureSlot(atlasUnit);
    rlDisableTexture();
    rlDisableShader();
}

}  // namespace render
