#include "render/light_map.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace render {

bool LightMap::load(const std::string& fragmentPath) {
    unload();
    shader_ = LoadShader(nullptr, fragmentPath.c_str());
    if (shader_.id == 0) {
        TraceLog(LOG_ERROR, "LIGHTMAP: shader failed to load [%s]", fragmentPath.c_str());
        return false;
    }
    target_ = LoadRenderTexture(kResolution, kResolution);
    SetTextureFilter(target_.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(target_.texture, TEXTURE_WRAP_CLAMP);
    return target_.id != 0;
}

void LightMap::unload() {
    if (target_.id != 0) UnloadRenderTexture(target_);
    if (shader_.id != 0) UnloadShader(shader_);
    target_ = RenderTexture2D{};
    shader_ = Shader{};
    rect_ = Vector4{};
}

void LightMap::render(const std::vector<world::LightPoint>& lights, Vector2 center, float size, const FireStyle& fire,
                      float time) {
    rect_ = Vector4{};
    if (target_.id == 0 || shader_.id == 0) return;
    const float x0 = center.x - 0.5f * size, z0 = center.y - 0.5f * size;
    const float scale = static_cast<float>(kResolution) / size;   // pixels par mètre
    BeginTextureMode(target_);
    ClearBackground(BLACK);
    BeginShaderMode(shader_);
    BeginBlendMode(BLEND_ADDITIVE);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    int drawn = 0;
    for (const world::LightPoint& l : lights) {
        if (l.x + l.radius < x0 || l.x - l.radius > x0 + size || l.z + l.radius < z0 || l.z - l.radius > z0 + size) continue;
        const bool lantern = l.kind == world::LightPoint::Kind::Lantern;
        const Color c = lantern ? fire.lampColor : fire.windowColor;
        float intensity = l.intensity * (lantern ? fire.lampIntensity : fire.windowIntensity);
        if (lantern) {
            // Vacillement (même forme que les feux, plus doux).
            const float wobble = 0.55f * std::sin(time * 11.0f + l.phase) + 0.3f * std::sin(time * 23.7f + l.phase * 2.3f);
            intensity *= 1.0f + l.flicker * fire.flicker * wobble;
        }
        const float k = std::clamp(intensity * 0.25f, 0.0f, 1.0f) / 255.0f;
        rlColor4f(c.r * k, c.g * k, c.b * k, 1.0f);
        const float px = (l.x - x0) * scale, pz = (l.z - z0) * scale, r = l.radius * scale;
        rlTexCoord2f(0.0f, 0.0f);
        rlVertex2f(px - r, pz - r);
        rlTexCoord2f(0.0f, 1.0f);
        rlVertex2f(px - r, pz + r);
        rlTexCoord2f(1.0f, 1.0f);
        rlVertex2f(px + r, pz + r);
        rlTexCoord2f(1.0f, 0.0f);
        rlVertex2f(px + r, pz - r);
        ++drawn;
    }
    rlEnd();
    rlSetTexture(0);
    EndBlendMode();
    EndShaderMode();
    EndTextureMode();
    rect_ = drawn > 0 ? Vector4{x0, z0, size, size} : Vector4{};
    // Liée une fois pour toutes les passes de l'image.
    rlActiveTextureSlot(kTextureUnit);
    rlEnableTexture(target_.texture.id);
    rlActiveTextureSlot(0);
}

}  // namespace render
