#include "render/animal_model.h"

#include "render/glb_materials.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace render {

namespace {

constexpr float kAnimFps = 60.0f;   // raylib échantillonne les animations glTF à ~60 images/s

// Mélange de deux rotations (chemin court), normalisé.
Quaternion nlerp(Quaternion a, Quaternion b, float t) {
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0f) b = Quaternion{-b.x, -b.y, -b.z, -b.w};
    return QuaternionNormalize(Quaternion{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t});
}

float frameAt(const ModelAnimation* anim, float phase) {
    const float last = static_cast<float>(std::max(anim->keyframeCount - 1, 0));
    return (phase - std::floor(phase)) * last;
}

// Couleur de matériau glTF (linéaire) -> sRGB : sinon les couleurs unies de
// Quaternius sortent presque noires (la texture du chevalier, elle, est sRGB).
unsigned char toSrgb(unsigned char c) {
    return static_cast<unsigned char>(std::lround(255.0f * std::pow(static_cast<float>(c) / 255.0f, 1.0f / 2.2f)));
}

}  // namespace

AnimalModel::~AnimalModel() { unload(); }

bool AnimalModel::load(const std::string& path, const Shader& shader, float length, const Names& names) {
    unload();
    model_ = LoadModel(path.c_str());
    if (model_.meshCount == 0) {
        TraceLog(LOG_ERROR, "ANIMAL: cannot load [%s]", path.c_str());
        return false;
    }
    anims_ = LoadModelAnimations(path.c_str(), &animCount_);
    idle_ = find(names.idle);
    graze_ = find(names.graze);
    headLow_ = find(names.headLow);
    walk_ = find(names.walk);
    gallop_ = find(names.gallop);
    attack_ = find(names.attack);
    hurt_ = find(names.hurt);
    death_ = find(names.death);
    leap_ = find(names.leap);
    if (idle_ == nullptr || walk_ == nullptr) {
        TraceLog(LOG_ERROR, "ANIMAL: %s / %s not found in [%s]", names.idle.c_str(), names.walk.c_str(), path.c_str());
        unload();
        return false;
    }
    if (gallop_ == nullptr) gallop_ = walk_;   // pas de galop : la marche, accélérée
    if (graze_ == nullptr) graze_ = idle_;
    if (headLow_ == nullptr) headLow_ = idle_;

    // Export Blender : le squelette (pose de repos) est dans le repère de
    // l'armature, sans son échelle (x100) ni sa rotation, alors que les
    // sommets et les animations les ont : la peau serait écrasée 100 fois. On
    // ramène la pose de repos dans le repère des animations, d'après l'os
    // racine (rotation et échelle entre sa pose de repos et l'image 0).
    {
        const Transform& bind0 = model_.skeleton.bindPose[0];
        const Transform& anim0 = idle_->keyframePoses[0][0];
        const float s = anim0.scale.x / std::max(bind0.scale.x, 1e-6f);
        const Quaternion q = QuaternionNormalize(QuaternionMultiply(anim0.rotation, QuaternionInvert(bind0.rotation)));
        if (std::fabs(s - 1.0f) > 0.01f || std::fabs(q.w) < 0.999f) {
            for (unsigned b = 0; b < model_.skeleton.boneCount; ++b) {
                Transform& t = model_.skeleton.bindPose[b];
                t.translation = Vector3Scale(Vector3RotateByQuaternion(t.translation, q), s);
                t.rotation = QuaternionNormalize(QuaternionMultiply(q, t.rotation));
                t.scale = Vector3Scale(t.scale, s);
            }
            TraceLog(LOG_INFO, "ANIMAL: skeleton brought to the animation frame (scale %.1f)", static_cast<double>(s));
        }
    }
    // Taille : boîte du modèle au repos. Toutes ces bêtes regardent vers +z
    // (le plus long côté tromperait : une araignée est plus large que longue).
    const BoundingBox box = GetModelBoundingBox(model_);
    const Vector3 size = Vector3Subtract(box.max, box.min);
    scale_ = length / std::max(size.z, 1e-4f);
    length_ = length;
    // Milieu de la boîte (repère du modèle) : posé sur la position de la bête.
    center_ = Vector3Scale(Vector3Add(box.min, box.max), 0.5f);
    // Dos : un peu sous le haut de la boîte au repos (la tête dépasse).
    saddle_ = (box.min.y + 0.62f * size.y) * scale_;
    TraceLog(LOG_INFO, "ANIMAL: [%s] %.2f x %.2f x %.2f units, scale %.3f, %d animations", path.c_str(),
             static_cast<double>(size.x), static_cast<double>(size.y), static_cast<double>(size.z), static_cast<double>(scale_),
             animCount_);

    for (int i = 0; i < model_.materialCount; ++i) {
        Color& c = model_.materials[i].maps[MATERIAL_MAP_DIFFUSE].color;
        c = Color{toSrgb(c.r), toSrgb(c.g), toSrgb(c.b), c.a};
        model_.materials[i].shader = shader;
        colors_.push_back(c);
    }
    // Matériau i + 1 de raylib : le i-ème du fichier.
    static const std::pair<const char*, Part> kParts[] = {
        {"Main", Part::Body},       {"Main_Dark", Part::Body}, {"Material", Part::Body}, {"Main_Light", Part::Belly}, {"Hair", Part::Mane},
        {"Muzzle", Part::Muzzle},   {"Nose", Part::Muzzle},    {"Hooves", Part::Hooves}, {"Horn", Part::Horn},         {"Antler", Part::Antler},
    };
    parts_.assign(static_cast<size_t>(model_.materialCount), Part::Other);
    const std::vector<std::string> materials = readGlbMaterialNames(path);
    for (size_t i = 0; i < materials.size() && i + 1 < parts_.size(); ++i) {
        for (const auto& [name, part] : kParts) {
            if (materials[i] == name) parts_[i + 1] = part;
        }
    }
    shader_ = shader;
    locViewPos_ = GetShaderLocation(shader_, "viewPos");
    locClipBelow_ = GetShaderLocation(shader_, "clipBelow");
    locSelfLight_ = GetShaderLocation(shader_, "selfLight");
    locSkinned_ = GetShaderLocation(shader_, "skinned");
    locLegs_ = GetShaderLocation(shader_, "coatLegs");
    locSpots_ = GetShaderLocation(shader_, "coatSpots");
    locGrain_ = GetShaderLocation(shader_, "coatGrain");
    return true;
}

void AnimalModel::unload() {
    if (anims_ != nullptr) UnloadModelAnimations(anims_, animCount_);
    anims_ = nullptr;
    animCount_ = 0;
    idle_ = graze_ = headLow_ = walk_ = gallop_ = attack_ = hurt_ = death_ = leap_ = nullptr;
    if (model_.meshCount > 0) {
        // Le shader est prêté : on le détache avant UnloadModel.
        for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = Shader{};
        UnloadModel(model_);
    }
    model_ = Model{};
    parts_.clear();
    colors_.clear();
    shader_ = Shader{};
}

const ModelAnimation* AnimalModel::find(const std::string& name) const {
    if (name.empty()) return nullptr;
    // Nom exact, sinon celui qui finit par « |nom » (préfixe de l'armature).
    for (int i = 0; i < animCount_; ++i) {
        if (name == anims_[i].name) return &anims_[i];
    }
    const std::string suffix = "|" + name;
    for (int i = 0; i < animCount_; ++i) {
        const std::string n = anims_[i].name;
        if (n.size() > suffix.size() && n.compare(n.size() - suffix.size(), suffix.size(), suffix) == 0) return &anims_[i];
    }
    return nullptr;
}

float AnimalModel::strideLength(float speed, float walkSpeed, float gallopSpeed) const {
    if (walk_ == nullptr || gallop_ == nullptr) return 2.0f;
    const float walkCycle = walkSpeed * static_cast<float>(walk_->keyframeCount) / kAnimFps;
    const float gallopCycle = gallopSpeed * static_cast<float>(gallop_->keyframeCount) / kAnimFps;
    const float t = std::clamp((speed - walkSpeed) / std::max(gallopSpeed - walkSpeed, 0.1f), 0.0f, 1.0f);
    return walkCycle + (gallopCycle - walkCycle) * t;
}

void AnimalModel::sample(const ModelAnimation& anim, float frame, std::vector<Transform>& out) const {
    const unsigned bones = model_.skeleton.boneCount;
    out.resize(bones);
    const int count = std::max(anim.keyframeCount, 1);
    const int f0 = static_cast<int>(std::floor(frame)) % count, f1 = (f0 + 1) % count;
    const float t = std::clamp(frame - std::floor(frame), 0.0f, 1.0f);
    for (unsigned i = 0; i < bones && i < anim.boneCount; ++i) {
        const Transform& p = anim.keyframePoses[f0][i];
        const Transform& q = anim.keyframePoses[f1][i];
        out[i] = Transform{Vector3Lerp(p.translation, q.translation, t), nlerp(p.rotation, q.rotation, t), Vector3Lerp(p.scale, q.scale, t)};
    }
}

void AnimalModel::mix(std::vector<Transform>& a, const std::vector<Transform>& b, float t) {
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
        a[i] = Transform{Vector3Lerp(a[i].translation, b[i].translation, t), nlerp(a[i].rotation, b[i].rotation, t),
                         Vector3Lerp(a[i].scale, b[i].scale, t)};
    }
}

void AnimalModel::apply(const std::vector<Transform>& pose) {
    // Une seule pose envoyée à raylib : son mélange de deux animations
    // (UpdateModelAnimationEx) fait disparaître ces modèles.
    blended_ = pose;
    blendedPose_ = blended_.data();
    ModelAnimation one{};
    one.boneCount = static_cast<int>(blended_.size());
    one.keyframeCount = 1;
    one.keyframePoses = &blendedPose_;
    UpdateModelAnimation(model_, one, 0.0f);
}

void AnimalModel::basePose(float speed, float walkSpeed, float gallopSpeed, Rest rest, float restTime, float stride, std::vector<Transform>& out) {
    const ModelAnimation* still = rest == Rest::Graze ? graze_ : (rest == Rest::HeadLow ? headLow_ : idle_);
    const float restFrame = frameAt(still, restTime * kAnimFps / static_cast<float>(still->keyframeCount));
    if (speed < walkSpeed) {
        sample(*still, restFrame, out);
        sample(*walk_, frameAt(walk_, stride), poseB_);
        mix(out, poseB_, std::clamp(speed / std::max(walkSpeed, 0.1f), 0.0f, 1.0f));
    } else {
        sample(*walk_, frameAt(walk_, stride), out);
        sample(*gallop_, frameAt(gallop_, stride), poseB_);
        mix(out, poseB_, std::clamp((speed - walkSpeed) / std::max(gallopSpeed - walkSpeed, 0.1f), 0.0f, 1.0f));
    }
}

void AnimalModel::pose(float speed, float walkSpeed, float gallopSpeed, Rest rest, float restTime, float stride) {
    if (!ready()) return;
    basePose(speed, walkSpeed, gallopSpeed, rest, restTime, stride, poseA_);
    apply(poseA_);
}

void AnimalModel::poseAction(Act act, float progress, float speed, float walkSpeed, float gallopSpeed, float restTime, float stride) {
    if (!ready()) return;
    const ModelAnimation* anim = act == Act::Attack ? attack_ : (act == Act::Hurt ? hurt_ : (act == Act::Death ? death_ : (act == Act::Leap ? leap_ : nullptr)));
    if (anim == nullptr || anim->keyframeCount < 2) {
        pose(speed, walkSpeed, gallopSpeed, Rest::Stand, restTime, stride);
        return;
    }
    const float last = static_cast<float>(anim->keyframeCount - 1);
    const float frame = std::clamp(progress, 0.0f, 1.0f) * last;
    std::vector<Transform> action;
    sample(*anim, std::min(frame, last - 0.001f), action);
    if (act == Act::Death) {
        apply(action);   // chute, puis couché
        return;
    }
    basePose(speed, walkSpeed, gallopSpeed, Rest::Stand, restTime, stride, poseA_);
    mix(poseA_, action, std::min(std::clamp(progress / 0.1f, 0.0f, 1.0f), std::clamp((1.0f - progress) / 0.2f, 0.0f, 1.0f)));
    apply(poseA_);
}

void AnimalModel::draw(Vector3 feet, float facing, Vector3 cameraPosition, float clipBelow, const Coat* coat, std::uint32_t seed) const {
    if (!ready() || shader_.id == 0) return;
    SetShaderValue(shader_, locViewPos_, &cameraPosition, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locClipBelow_, &clipBelow, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locSelfLight_, &selfLight, SHADER_UNIFORM_FLOAT);
    const float skinned = 1.0f;   // os déformés sur le GPU
    SetShaderValue(shader_, locSkinned_, &skinned, SHADER_UNIFORM_FLOAT);
    if (shader_.locs != nullptr && shader_.locs[SHADER_LOC_MATRIX_BONETRANSFORMS] >= 0 && model_.boneMatrices != nullptr) {
        rlEnableShader(shader_.id);
        rlSetUniformMatrices(shader_.locs[SHADER_LOC_MATRIX_BONETRANSFORMS], model_.boneMatrices, static_cast<int>(std::min(model_.skeleton.boneCount, 64U)));
    }
    const auto rgb = [](Color c, float w) {
        return Vector4{static_cast<float>(c.r) / 255.0f, static_cast<float>(c.g) / 255.0f, static_cast<float>(c.b) / 255.0f, w};
    };
    // Le milieu de la boîte du modèle tombe sur la position de la bête.
    const float scale = scale_ * (coat != nullptr ? coat->size : 1.0f);
    const Matrix place = MatrixMultiply(MatrixTranslate(-center_.x, 0.0f, -center_.z), MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale, scale), MatrixRotate(Vector3{0.0f, 1.0f, 0.0f}, facing)),
                                                                                                      MatrixTranslate(feet.x, feet.y, feet.z)));
    const Matrix transform = MatrixMultiply(model_.transform, place);
    for (int i = 0; i < model_.meshCount; ++i) {
        const int m = model_.meshMaterial[i];
        const Part part = parts_[static_cast<size_t>(m)];
        const int horns = part == Part::Horn ? 1 : (part == Part::Antler ? 2 : 0);
        if (horns != 0 && horns != (coat != nullptr ? coat->horns : 1)) continue;
        Color color{};
        if (coat != nullptr) {
            color = part == Part::Body ? coat->body : part == Part::Belly ? coat->belly : part == Part::Mane ? coat->mane
                    : part == Part::Muzzle ? coat->muzzle : part == Part::Hooves ? coat->hooves : Color{};
        }
        model_.materials[m].maps[MATERIAL_MAP_DIFFUSE].color = color.a != 0 ? color : colors_[static_cast<size_t>(m)];
        const bool skin = coat != nullptr && (part == Part::Body || part == Part::Belly);   // pas les crins, les yeux, les sabots
        const Vector4 legs = skin && coat->legsTop > 0.0f ? rgb(coat->legs, coat->legsTop / scale) : Vector4{};
        const Vector4 spots = skin && coat->spotsShare > 0.0f ? rgb(coat->spots, coat->spotsShare) : Vector4{};
        const Vector2 grain{skin ? coat->spotsSize / scale : 1.0f, static_cast<float>(seed % 97U)};
        SetShaderValue(shader_, locLegs_, &legs, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader_, locSpots_, &spots, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader_, locGrain_, &grain, SHADER_UNIFORM_VEC2);
        DrawMesh(model_.meshes[i], model_.materials[m], transform);
    }
    const Vector4 none{};   // shader partagé
    SetShaderValue(shader_, locLegs_, &none, SHADER_UNIFORM_VEC4);
    SetShaderValue(shader_, locSpots_, &none, SHADER_UNIFORM_VEC4);
}

}  // namespace render
