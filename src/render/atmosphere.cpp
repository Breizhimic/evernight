#include "render/atmosphere.h"

#include "render/glyph_atlas.h"
#include "world/noise.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace render {

namespace {

constexpr int kFlameParticles = 140;   // par foyer (dont ~15 % de braises)

std::vector<int> atlasIndices(const std::string& symbols, const GlyphAtlas& atlas) {
    std::vector<int> out;
    int count = 0;
    int* codepoints = LoadCodepoints(symbols.c_str(), &count);
    for (int i = 0; i < count; ++i) {
        const int index = atlas.indexOf(codepoints[i]);
        if (index >= 0) out.push_back(index);
        else TraceLog(LOG_WARNING, "ATMOSPHERE: U+%04X not in atlas", codepoints[i]);
    }
    UnloadCodepoints(codepoints);
    return out;
}

// Suite pseudo-aléatoire reproductible.
struct Random {
    std::uint32_t state;
    float next() {
        state = world::hash32(state + 0x9e3779b9U);
        return world::unitFloat(state);
    }
};

}  // namespace

Atmosphere::~Atmosphere() { unload(); }

bool Atmosphere::load(const std::string& particleVs, const std::string& glyphFs) {
    if (!particles_.load(particleVs, glyphFs)) return false;
    const Shader& s = particles_.shader();
    locMode_ = GetShaderLocation(s, "mode");
    locCamRight_ = GetShaderLocation(s, "camRight");
    locCamForward_ = GetShaderLocation(s, "camForward");
    locAreaMin_ = GetShaderLocation(s, "areaMin");
    locAreaSize_ = GetShaderLocation(s, "areaSize");
    locRainWind_ = GetShaderLocation(s, "rainWind");
    locRainTravel_ = GetShaderLocation(s, "rainTravel");
    locRainDrift_ = GetShaderLocation(s, "rainDrift");
    locRainDensity_ = GetShaderLocation(s, "rainDensity");
    locRainSize_ = GetShaderLocation(s, "rainSizeScale");
    locEmitter_ = GetShaderLocation(s, "emitter");
    locEmitterScale_ = GetShaderLocation(s, "emitterScale");
    locEmitterIntensity_ = GetShaderLocation(s, "emitterIntensity");
    locRainStretch_ = GetShaderLocation(s, "rainStretch");
    locRainNearFade_ = GetShaderLocation(s, "rainNearFade");

    // Halo : dégradé radial blanc -> transparent, teinté au dessin.
    Image image = GenImageGradientRadial(128, 128, 0.0f, WHITE, BLANK);
    halo_ = LoadTextureFromImage(image);
    UnloadImage(image);
    SetTextureFilter(halo_, TEXTURE_FILTER_BILINEAR);
    return true;
}

void Atmosphere::build(const FireStyle& fire, const RainStyle& rain, const GlyphAtlas& atlas) {
    fire_ = fire;
    rainStyle_ = rain;
    Random rng{12345U};

    // Flammes et braises (mêmes particules pour tous les foyers).
    const std::vector<int> flames = atlasIndices(fire.flameSymbols, atlas);
    const std::vector<int> embers = atlasIndices(fire.emberSymbols, atlas);
    std::vector<GlyphInstance> fireParticles;
    for (int i = 0; i < kFlameParticles && !flames.empty(); ++i) {
        const bool ember = !embers.empty() && rng.next() < 0.15f;
        GlyphInstance g;
        g.x = rng.next();
        g.z = rng.next();
        g.y = ember ? 2.0f + 1.5f * rng.next() : 0.6f + 0.5f * rng.next();   // hauteur atteinte (m, échelle 1)
        g.size = ember ? 0.07f + 0.05f * rng.next() : 0.16f + 0.14f * rng.next();
        g.qx = ember ? 0.22f + 0.2f * rng.next() : 1.1f + 0.9f * rng.next();   // cycles par seconde
        g.qy = rng.next();
        g.qz = ember ? 1.0f : 0.0f;
        g.qw = 0.0f;
        const std::vector<int>& set = ember ? embers : flames;
        g.glyph = static_cast<float>(set[static_cast<size_t>(rng.next() * set.size()) % set.size()]);
        fireParticles.push_back(g);
    }
    flames_.upload(fireParticles);

    // Pluie.
    const std::vector<int> drops = atlasIndices(rain.symbols, atlas);
    std::vector<GlyphInstance> rainParticles;
    for (int i = 0; i < rain.drops && !drops.empty(); ++i) {
        GlyphInstance g;
        g.x = rng.next();
        g.y = rng.next();
        g.z = rng.next();
        g.size = rain.sizeMin + (rain.sizeMax - rain.sizeMin) * rng.next();
        g.qx = 0.8f + 0.4f * rng.next();
        g.qy = rng.next();
        g.qz = 0.0f;
        g.qw = rng.next();   // seuil : la goutte n'apparaît que si la densité de pluie le dépasse
        const float shade = 0.6f + 0.4f * rng.next();
        g.r = static_cast<unsigned char>(rain.color.r * shade);
        g.g = static_cast<unsigned char>(rain.color.g * shade);
        g.b = static_cast<unsigned char>(rain.color.b * shade);
        g.a = 0;
        g.glyph = static_cast<float>(drops[static_cast<size_t>(rng.next() * drops.size()) % drops.size()]);
        rainParticles.push_back(g);
    }
    rain_.upload(rainParticles);

    // Éclaboussures : chacune réapparaît sans cesse à un endroit tiré au
    // hasard (calculé par le shader), au rythme de la pluie.
    const std::vector<int> splashGlyphs = atlasIndices(rain.splashSymbols, atlas);
    std::vector<GlyphInstance> splashParticles;
    for (int i = 0; i < rain.splashes && !splashGlyphs.empty(); ++i) {
        GlyphInstance g;
        g.x = rng.next() * 100.0f;   // graine du tirage des positions
        g.y = 0.0f;
        g.z = rng.next() * 100.0f;
        g.size = 0.09f + 0.06f * rng.next();
        g.qx = 0.8f + 0.4f * rng.next();   // rythme relatif
        g.qy = rng.next();                 // phase
        g.qz = 0.0f;
        g.qw = rng.next();                 // seuil de densité (comme les gouttes)
        const float shade = 0.7f + 0.3f * rng.next();
        g.r = static_cast<unsigned char>(std::min(255.0f, rain.color.r * shade * 1.3f));
        g.g = static_cast<unsigned char>(std::min(255.0f, rain.color.g * shade * 1.3f));
        g.b = static_cast<unsigned char>(std::min(255.0f, rain.color.b * shade * 1.3f));
        g.a = 0;
        g.glyph = static_cast<float>(splashGlyphs[static_cast<size_t>(rng.next() * splashGlyphs.size()) % splashGlyphs.size()]);
        splashParticles.push_back(g);
    }
    splashes_.upload(splashParticles);
}

void Atmosphere::unload() {
    flames_.unload();
    rain_.unload();
    splashes_.unload();
    particles_.unload();
    if (halo_.id != 0) UnloadTexture(halo_);
    halo_ = Texture2D{};
}

void Atmosphere::setCamera(const Camera3D& camera, int mode) const {
    const Shader& s = particles_.shader();
    const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
    SetShaderValue(s, locMode_, &mode, SHADER_UNIFORM_INT);
    SetShaderValue(s, locCamRight_, &right, SHADER_UNIFORM_VEC3);
    SetShaderValue(s, locCamForward_, &forward, SHADER_UNIFORM_VEC3);
}

void Atmosphere::drawFires(const Camera3D& camera, const std::vector<LightSource>& sources, const GlyphAtlas& atlas,
                           float time) const {
    if (flames_.count() == 0) return;
    setCamera(camera, 1);
    const Shader& s = particles_.shader();
    for (const LightSource& src : sources) {
        if (src.kind == LightSource::Kind::Lantern) continue;
        const bool brazier = src.kind == LightSource::Kind::Brazier;
        // Le foyer est un peu sous la lumière (la lumière est au cœur des flammes).
        const Vector3 base{src.position.x, src.position.y - (brazier ? 0.35f : 0.2f), src.position.z};
        const float scale = brazier ? 1.0f : 0.45f;
        const float intensity = 1.0f + 0.15f * std::sin(time * 13.0f + src.phase);
        SetShaderValue(s, locEmitter_, &base, SHADER_UNIFORM_VEC3);
        SetShaderValue(s, locEmitterScale_, &scale, SHADER_UNIFORM_FLOAT);
        SetShaderValue(s, locEmitterIntensity_, &intensity, SHADER_UNIFORM_FLOAT);
        particles_.draw(flames_, atlas, time);
    }
}

void Atmosphere::drawRain(const Camera3D& camera, Vector3 focus, const GlyphAtlas& atlas, float time,
                          const RainFrame& rain) const {
    if (rain_.count() == 0 || rain.density <= 0.001f) return;
    const Shader& s = particles_.shader();
    const Vector3 size{rainStyle_.areaWidth, rainStyle_.areaHeight, rainStyle_.areaWidth};
    SetShaderValue(s, locAreaSize_, &size, SHADER_UNIFORM_VEC3);
    SetShaderValue(s, locRainWind_, &rain.slant, SHADER_UNIFORM_VEC2);
    SetShaderValue(s, locRainTravel_, &rain.travel, SHADER_UNIFORM_FLOAT);
    SetShaderValue(s, locRainDrift_, &rain.drift, SHADER_UNIFORM_VEC2);
    SetShaderValue(s, locRainDensity_, &rain.density, SHADER_UNIFORM_FLOAT);
    SetShaderValue(s, locRainSize_, &rain.sizeScale, SHADER_UNIFORM_FLOAT);
    const float nearFade = rain.nearFade ? 1.0f : 0.0f;
    SetShaderValue(s, locRainStretch_, &rain.stretch, SHADER_UNIFORM_FLOAT);
    SetShaderValue(s, locRainNearFade_, &nearFade, SHADER_UNIFORM_FLOAT);

    // Zone à couvrir : celle demandée (vue 2D : tout l'écran), sinon le
    // volume autour du point visé. Le volume de pluie est répété en pavés
    // alignés sur une grille du monde : les gouttes sont fixes dans le monde
    // et le motif se répète exactement d'un pavé à l'autre (pas de couture).
    Rectangle cover = rain.cover;
    if (cover.width <= 0.0f || cover.height <= 0.0f) {
        cover = Rectangle{focus.x - size.x * 0.5f, focus.z - size.z * 0.5f, size.x, size.z};
    }
    const int i0 = static_cast<int>(std::floor(cover.x / size.x));
    const int i1 = static_cast<int>(std::floor((cover.x + cover.width) / size.x));
    const int j0 = static_cast<int>(std::floor(cover.y / size.z));
    const int j1 = static_cast<int>(std::floor((cover.y + cover.height) / size.z));
    for (int mode = 0; mode <= 2; mode += 2) {   // gouttes, puis éclaboussures au sol
        const GlyphBatch& batch = mode == 0 ? rain_ : splashes_;
        if (batch.count() == 0) continue;
        setCamera(camera, mode);
        for (int j = j0; j <= j1; ++j) {
            for (int i = i0; i <= i1; ++i) {
                const Vector3 origin{static_cast<float>(i) * size.x, focus.y - 0.2f, static_cast<float>(j) * size.z};
                SetShaderValue(s, locAreaMin_, &origin, SHADER_UNIFORM_VEC3);
                particles_.draw(batch, atlas, time);
            }
        }
    }
}

void Atmosphere::drawLampGlows(const Camera3D& camera, const std::vector<world::LightPoint>& lights, Vector4 rect,
                               float time) const {
    if (halo_.id == 0 || fire_.haloStrength <= 0.0f || rect.z <= 0.0f) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    for (const world::LightPoint& l : lights) {
        if (l.kind != world::LightPoint::Kind::Lantern || l.glow <= 0.0f) continue;
        if (l.x < rect.x || l.x > rect.x + rect.z || l.z < rect.y || l.z > rect.y + rect.w) continue;
        // Halo autour de la flamme : la lumière part visiblement de la
        // lanterne. Vacille comme elle.
        const float wobble = 0.55f * std::sin(time * 11.0f + l.phase) + 0.3f * std::sin(time * 23.7f + l.phase * 2.3f);
        const float k = std::clamp(2.0f * fire_.haloStrength * (1.0f + l.flicker * fire_.flicker * wobble), 0.0f, 1.0f);
        const Color c = fire_.lampColor;
        const Vector3 at{l.x, l.y, l.z};
        DrawBillboard(camera, halo_, at, 3.2f * l.glow * fire_.haloSize, Color{c.r, c.g, c.b, static_cast<unsigned char>(120.0f * k)});
        DrawBillboard(camera, halo_, at, 1.1f * l.glow * fire_.haloSize, Color{255, 230, 180, static_cast<unsigned char>(230.0f * k)});
    }
    EndBlendMode();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

void Atmosphere::drawHalos(const Camera3D& camera, const FrameLighting& frame) const {
    if (halo_.id == 0 || fire_.haloStrength <= 0.0f) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();   // le halo ne cache rien derrière lui
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < frame.lightCount; ++i) {
        const Vector4& p = frame.lightPos[static_cast<size_t>(i)];
        const Vector4& c = frame.lightColor[static_cast<size_t>(i)];
        const float peak = std::max(c.x, std::max(c.y, c.z));
        if (peak <= 0.0f) continue;
        const float strength = std::clamp(fire_.haloStrength * peak / 2.0f, 0.0f, 1.0f);
        const Color tint{static_cast<unsigned char>(255.0f * c.x / peak), static_cast<unsigned char>(255.0f * c.y / peak),
                         static_cast<unsigned char>(255.0f * c.z / peak), static_cast<unsigned char>(255.0f * strength)};
        DrawBillboard(camera, halo_, Vector3{p.x, p.y, p.z}, p.w * 0.35f * fire_.haloSize, tint);
    }
    EndBlendMode();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

}  // namespace render
