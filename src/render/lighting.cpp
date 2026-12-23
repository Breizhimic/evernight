#include "render/lighting.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace render {

namespace {

Vector3 colorVec(Color c, float intensity) {
    return Vector3{c.r / 255.0f * intensity, c.g / 255.0f * intensity, c.b / 255.0f * intensity};
}

// Vacillement d'une flamme : somme de sinus de fréquences sans rapport
// simple, autour de 1.
float flickerAt(float time, float phase, float amount) {
    const float wobble = 0.55f * std::sin(time * 11.0f + phase) + 0.3f * std::sin(time * 23.7f + phase * 2.3f) +
                         0.15f * std::sin(time * 41.3f + phase * 4.1f);
    return 1.0f + amount * wobble;
}

}  // namespace

std::vector<LightSource> placeLights(const world::PropGrid& props, const FireStyle& fire, float spawnX,
                                     float spawnZ) {
    std::vector<LightSource> out;
    float phase = 0.0f;
    for (const world::Prop& p : props.landmarks()) {
        if (!p.brazier) continue;
        out.push_back({LightSource::Kind::Brazier, Vector3{p.x, p.y + p.height + 0.35f, p.z}, phase});
        phase += 2.1f;
    }

    // Petits feux posés au sol, au pied des rochers les plus proches du
    // départ, du côté du départ (bien visibles en début de partie).
    std::vector<world::Prop> rocks;
    props.forEachNear(spawnX, spawnZ, 40.0f, [&](const world::Prop& p) {
        if (p.kind == world::PropKind::Rock) rocks.push_back(p);
    });
    auto distanceToSpawn = [&](const world::Prop& p) { return std::hypot(p.x - spawnX, p.z - spawnZ); };
    std::sort(rocks.begin(), rocks.end(),
              [&](const world::Prop& a, const world::Prop& b) { return distanceToSpawn(a) < distanceToSpawn(b); });
    for (int i = 0; i < fire.candles && i < static_cast<int>(rocks.size()); ++i) {
        const world::Prop& r = rocks[static_cast<size_t>(i)];
        const float d = std::max(distanceToSpawn(r), 1e-3f);
        const float ux = (spawnX - r.x) / d, uz = (spawnZ - r.z) / d;
        const float offset = world::collisionRadius(r) + 0.3f;
        out.push_back({LightSource::Kind::Candle, Vector3{r.x + ux * offset, r.y + 0.25f, r.z + uz * offset}, phase});
        phase += 1.7f;
    }
    return out;
}

FrameLighting buildFrameLighting(const LightStyle& light, const FireStyle& fire,
                                 const std::vector<LightSource>& sources, bool lantern, Vector3 lanternPos,
                                 const std::vector<ShadowCaster>& casters, Vector3 focus, Vector3 viewPos,
                                 float time) {
    FrameLighting f;
    f.moonDir = Vector3Normalize(light.moonDirection);
    f.moonColor = colorVec(light.moonColor, light.moonIntensity);
    f.ambient = colorVec(light.ambient, 1.0f);
    f.fogColor = colorVec(light.fogColor, 1.0f);
    f.fogDensity = light.fogDensity;
    f.fogHeight = light.fogHeight;
    f.viewPos = viewPos;

    // Lumières ponctuelles : la lanterne d'abord, puis les feux les plus
    // proches du point suivi (au plus 8 en tout).
    struct Candidate {
        Vector3 pos;
        Vector3 color;
        float radius;
        float distance;
    };
    std::vector<Candidate> lights;
    if (lantern) {
        const float k = flickerAt(time, 0.7f, fire.flicker * 0.3f);
        lights.push_back({lanternPos, colorVec(fire.lanternColor, fire.lanternIntensity * k), fire.lanternRadius, -1.0f});
    }
    for (const LightSource& s : sources) {
        const bool brazier = s.kind == LightSource::Kind::Brazier;
        const float k = flickerAt(time, s.phase, fire.flicker);
        Vector3 pos = s.position;
        pos.y += 0.04f * std::sin(time * 9.0f + s.phase);   // la flamme danse un peu
        const Color c = brazier ? fire.brazierColor : fire.candleColor;
        const float intensity = (brazier ? fire.brazierIntensity : fire.candleIntensity) * k;
        lights.push_back({pos, colorVec(c, intensity), brazier ? fire.brazierRadius : fire.candleRadius,
                          Vector3Distance(pos, focus)});
    }
    std::sort(lights.begin(), lights.end(), [](const Candidate& a, const Candidate& b) { return a.distance < b.distance; });
    f.lightCount = std::min(static_cast<int>(lights.size()), FrameLighting::kMaxLights);
    for (int i = 0; i < f.lightCount; ++i) {
        const Candidate& c = lights[static_cast<size_t>(i)];
        f.lightPos[static_cast<size_t>(i)] = Vector4{c.pos.x, c.pos.y, c.pos.z, c.radius};
        f.lightColor[static_cast<size_t>(i)] = Vector4{c.color.x, c.color.y, c.color.z, 0.0f};
    }

    // Fausses ombres des objets les plus proches du point suivi. Chaque
    // ombre est étirée à l'opposé de la lumière ponctuelle qui l'éclaire le
    // plus ; sans feu proche, légèrement à l'opposé de la lune.
    std::vector<const ShadowCaster*> nearest;
    for (const ShadowCaster& c : casters) nearest.push_back(&c);
    auto dist = [&](const ShadowCaster* c) { return std::hypot(c->x - focus.x, c->z - focus.z); };
    std::sort(nearest.begin(), nearest.end(), [&](const ShadowCaster* a, const ShadowCaster* b) { return dist(a) < dist(b); });
    const int count = std::min(static_cast<int>(nearest.size()), FrameLighting::kMaxShadows);
    Vector2 moonAway{-f.moonDir.x, -f.moonDir.z};
    const float moonLen = Vector2Length(moonAway);
    moonAway = moonLen > 1e-4f ? Vector2Scale(moonAway, 1.0f / moonLen) : Vector2{0.0f, 1.0f};
    for (int i = 0; i < count; ++i) {
        const ShadowCaster& c = *nearest[static_cast<size_t>(i)];
        Vector2 dir = moonAway;
        float stretch = 0.25f;
        float best = 0.0f;
        for (int l = 0; l < f.lightCount; ++l) {
            const Vector4& lp = f.lightPos[static_cast<size_t>(l)];
            const float dx = c.x - lp.x, dz = c.z - lp.z;
            const float d = std::sqrt(dx * dx + dz * dz);
            if (d >= lp.w || d < 1e-3f) continue;
            const Vector4& lc = f.lightColor[static_cast<size_t>(l)];
            const float weight = (lc.x + lc.y + lc.z) * (1.0f - d / lp.w);
            if (weight > best) {
                best = weight;
                dir = Vector2{dx / d, dz / d};
                stretch = 0.6f + 1.6f * std::min(d / lp.w * 2.0f, 1.0f);   // plus loin = ombre plus longue
            }
        }
        const float strength = light.shadowStrength * (0.6f + 0.4f * std::min(best, 1.0f));
        f.shadows[static_cast<size_t>(i)] = Vector4{c.x, c.z, c.radius, strength};
        f.shadowDirs[static_cast<size_t>(i)] = Vector4{dir.x, dir.y, stretch, 0.0f};
    }
    return f;
}

void LightingUniforms::fetch(const Shader& shader) {
    shaderId_ = shader.id;
    moonDir_ = GetShaderLocation(shader, "moonDir");
    moonColor_ = GetShaderLocation(shader, "moonColor");
    ambient_ = GetShaderLocation(shader, "ambientColor");
    lightPos_ = GetShaderLocation(shader, "lightPos");
    lightColor_ = GetShaderLocation(shader, "lightColor");
    lightCount_ = GetShaderLocation(shader, "lightCount");
    fogColor_ = GetShaderLocation(shader, "fogColor");
    fogDensity_ = GetShaderLocation(shader, "fogDensity");
    fogHeight_ = GetShaderLocation(shader, "fogHeight");
    viewPos_ = GetShaderLocation(shader, "viewPos");
    fogDrift_ = GetShaderLocation(shader, "fogDrift");
    shadows_ = GetShaderLocation(shader, "shadowCasters");
    shadowDirs_ = GetShaderLocation(shader, "shadowDirs");
    lightMap_ = GetShaderLocation(shader, "lightMap");
    lightMapRect_ = GetShaderLocation(shader, "lightMapRect");
    rings_ = GetShaderLocation(shader, "glowRings");
    ringColors_ = GetShaderLocation(shader, "glowRingColors");
    ringCount_ = GetShaderLocation(shader, "glowRingCount");
}

void LightingUniforms::apply(const FrameLighting& f) const {
    if (shaderId_ == 0) return;
    rlEnableShader(shaderId_);
    rlSetUniform(moonDir_, &f.moonDir, RL_SHADER_UNIFORM_VEC3, 1);
    rlSetUniform(moonColor_, &f.moonColor, RL_SHADER_UNIFORM_VEC3, 1);
    rlSetUniform(ambient_, &f.ambient, RL_SHADER_UNIFORM_VEC3, 1);
    rlSetUniform(lightPos_, f.lightPos.data(), RL_SHADER_UNIFORM_VEC4, FrameLighting::kMaxLights);
    rlSetUniform(lightColor_, f.lightColor.data(), RL_SHADER_UNIFORM_VEC4, FrameLighting::kMaxLights);
    rlSetUniform(lightCount_, &f.lightCount, RL_SHADER_UNIFORM_INT, 1);
    rlSetUniform(fogColor_, &f.fogColor, RL_SHADER_UNIFORM_VEC3, 1);
    rlSetUniform(fogDensity_, &f.fogDensity, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(fogHeight_, &f.fogHeight, RL_SHADER_UNIFORM_FLOAT, 1);
    rlSetUniform(viewPos_, &f.viewPos, RL_SHADER_UNIFORM_VEC3, 1);
    rlSetUniform(fogDrift_, &f.fogDrift, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(shadows_, f.shadows.data(), RL_SHADER_UNIFORM_VEC4, FrameLighting::kMaxShadows);
    rlSetUniform(shadowDirs_, f.shadowDirs.data(), RL_SHADER_UNIFORM_VEC4, FrameLighting::kMaxShadows);
    const int lightMapUnit = 15;   // = LightMap::kTextureUnit
    rlSetUniform(lightMap_, &lightMapUnit, RL_SHADER_UNIFORM_INT, 1);
    rlSetUniform(lightMapRect_, &f.lightMapRect, RL_SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(rings_, f.rings.data(), RL_SHADER_UNIFORM_VEC4, FrameLighting::kMaxRings);
    rlSetUniform(ringColors_, f.ringColors.data(), RL_SHADER_UNIFORM_VEC4, FrameLighting::kMaxRings);
    rlSetUniform(ringCount_, &f.ringCount, RL_SHADER_UNIFORM_INT, 1);
    rlDisableShader();
}

}  // namespace render
