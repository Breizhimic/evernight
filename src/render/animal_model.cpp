#include "render/animal_model.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstring>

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
    // Taille et sens : boîte du modèle au repos ; le plus long côté
    // horizontal est la longueur du corps ; le museau est du côté de l'os
    // de la tête.
    UpdateModelAnimation(model_, *idle_, 0.0f);
    const BoundingBox box = GetModelBoundingBox(model_);
    const Vector3 size = Vector3Subtract(box.max, box.min);
    const bool alongX = size.x > size.z;
    scale_ = length / std::max(alongX ? size.x : size.z, 1e-4f);
    length_ = length;
    float head = 1.0f;
    for (unsigned i = 0; i < model_.skeleton.boneCount; ++i) {
        if (std::strcmp(model_.skeleton.bones[i].name, "Head") != 0) continue;
        const Vector3 h = idle_->keyframePoses[0][i].translation;
        const Vector3 c = Vector3Scale(Vector3Add(box.min, box.max), 0.5f);
        head = alongX ? h.x - c.x : h.z - c.z;
    }
    headAngle_ = alongX ? (head > 0.0f ? PI / 2.0f : -PI / 2.0f) : (head > 0.0f ? 0.0f : PI);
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
    }
    shader_ = shader;
    locViewPos_ = GetShaderLocation(shader_, "viewPos");
    locClipBelow_ = GetShaderLocation(shader_, "clipBelow");
    locSelfLight_ = GetShaderLocation(shader_, "selfLight");
    locSkinned_ = GetShaderLocation(shader_, "skinned");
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

void AnimalModel::draw(Vector3 feet, float facing, Vector3 cameraPosition, float clipBelow) const {
    if (!ready() || shader_.id == 0) return;
    SetShaderValue(shader_, locViewPos_, &cameraPosition, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locClipBelow_, &clipBelow, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locSelfLight_, &selfLight, SHADER_UNIFORM_FLOAT);
    const float skinned = 1.0f;   // os déformés sur le GPU (DrawModelEx envoie leur pose)
    SetShaderValue(shader_, locSkinned_, &skinned, SHADER_UNIFORM_FLOAT);
    // Le milieu de la boîte du modèle tombe sur la position de la bête.
    const float yaw = facing - headAngle_;
    const Vector3 c{center_.x * scale_, 0.0f, center_.z * scale_};
    const Vector3 offset{std::cos(yaw) * c.x + std::sin(yaw) * c.z, 0.0f, -std::sin(yaw) * c.x + std::cos(yaw) * c.z};
    DrawModelEx(model_, Vector3Subtract(feet, offset), Vector3{0.0f, 1.0f, 0.0f}, yaw * RAD2DEG, Vector3{scale_, scale_, scale_}, WHITE);
}

}  // namespace render
