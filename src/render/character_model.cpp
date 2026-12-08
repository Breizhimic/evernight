#include "render/character_model.h"
#include "render/glb_materials.h"
#include "render/shader_loader.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace render {

namespace {

constexpr float kAnimFps = 60.0f;   // images par seconde des animations KayKit
constexpr int kMaterialMaps = 12;   // cartes par matériau (MAX_MATERIAL_MAPS de raylib, rmodels.c)

// Réordonne les poses d'une animation : l'os n° i du modèle reçoit la pose
// de l'os de même nom dans le fichier d'animation. Réduit aussi la tête.
bool remapAnimation(ModelAnimation& anim, const ModelSkeleton& from, const ModelSkeleton& to, float headScale) {
    if (from.boneCount != to.boneCount || anim.boneCount != to.boneCount) return false;
    std::vector<int> map(to.boneCount, -1);
    int head = -1;
    for (unsigned i = 0; i < to.boneCount; ++i) {
        for (unsigned j = 0; j < from.boneCount; ++j) {
            if (std::strcmp(to.bones[i].name, from.bones[j].name) == 0) map[i] = static_cast<int>(j);
        }
        if (map[i] < 0) return false;
        if (std::strcmp(to.bones[i].name, "head") == 0) head = static_cast<int>(i);
    }
    std::vector<Transform> pose(to.boneCount);
    for (int k = 0; k < anim.keyframeCount; ++k) {
        for (unsigned i = 0; i < to.boneCount; ++i) pose[i] = anim.keyframePoses[k][map[i]];
        for (unsigned i = 0; i < to.boneCount; ++i) anim.keyframePoses[k][i] = pose[i];
        // Les poses sont exprimées dans l'espace du modèle : réduire l'échelle
        // de l'os de la tête rétrécit la tête (et le casque) autour du cou,
        // sans toucher au reste du corps.
        if (head >= 0) anim.keyframePoses[k][head].scale = Vector3Scale(anim.keyframePoses[k][head].scale, headScale);
    }
    return true;
}

float frameAt(const ModelAnimation* anim, float phase) {
    const float last = static_cast<float>(std::max(anim->keyframeCount - 1, 0));
    return (phase - std::floor(phase)) * last;
}

int boneIndex(const ModelSkeleton& sk, const char* name) {
    for (unsigned i = 0; i < sk.boneCount; ++i) {
        if (std::strcmp(sk.bones[i].name, name) == 0) return static_cast<int>(i);
    }
    return -1;
}

// Tourne l'os `bone` et tout ce qu'il porte de `degrees` autour de `axis`
// (repère du modèle : x vers la gauche du personnage, y en haut, z devant),
// autour de son articulation. Les poses sont dans l'espace du modèle : on
// tourne d'abord les os enfants (coude), puis les parents (épaule), qui
// emportent les enfants déjà tournés.
void turnBone(std::vector<Transform>& pose, const ModelSkeleton& sk, int bone, Vector3 axis, float degrees) {
    if (bone < 0 || degrees == 0.0f) return;
    const Quaternion q = QuaternionFromAxisAngle(axis, degrees * DEG2RAD);
    const Vector3 pivot = pose[static_cast<size_t>(bone)].translation;
    for (unsigned d = 0; d < sk.boneCount; ++d) {
        int a = static_cast<int>(d);
        while (a >= 0 && a != bone) a = sk.bones[a].parent;
        if (a != bone) continue;   // pas un descendant
        Transform& t = pose[d];
        t.translation = Vector3Add(pivot, Vector3RotateByQuaternion(Vector3Subtract(t.translation, pivot), q));
        t.rotation = QuaternionNormalize(QuaternionMultiply(q, t.rotation));
    }
}

// Oriente l'os `bone` (et ce qu'il porte) pour que la direction de son
// articulation vers celle de `child` devienne `wanted` (repère du modèle).
// Ici, les parents d'abord : la direction voulue est absolue.
void aimBone(std::vector<Transform>& pose, const ModelSkeleton& sk, int bone, int child, Vector3 wanted) {
    if (bone < 0 || child < 0) return;
    const Vector3 from = Vector3Normalize(Vector3Subtract(pose[static_cast<size_t>(child)].translation, pose[static_cast<size_t>(bone)].translation));
    const Quaternion q = QuaternionFromVector3ToVector3(from, Vector3Normalize(wanted));
    const Vector3 pivot = pose[static_cast<size_t>(bone)].translation;
    for (unsigned d = 0; d < sk.boneCount; ++d) {
        int a = static_cast<int>(d);
        while (a >= 0 && a != bone) a = sk.bones[a].parent;
        if (a != bone) continue;
        Transform& t = pose[d];
        t.translation = Vector3Add(pivot, Vector3RotateByQuaternion(Vector3Subtract(t.translation, pivot), q));
        t.rotation = QuaternionNormalize(QuaternionMultiply(q, t.rotation));
    }
}

}  // namespace

void CharacterModel::makeRowAnimation() {
    const ModelSkeleton& sk = model_.skeleton;
    if (sit_ == nullptr || sit_->keyframeCount == 0 || sit_->boneCount != sk.boneCount) return;
    const std::vector<Transform> base(sit_->keyframePoses[0], sit_->keyframePoses[0] + sk.boneCount);
    const int spine = boneIndex(sk, "spine"), head = boneIndex(sk, "head");
    const int arm[2] = {boneIndex(sk, "upperarm.l"), boneIndex(sk, "upperarm.r")};
    const int forearm[2] = {boneIndex(sk, "lowerarm.l"), boneIndex(sk, "lowerarm.r")};
    const int wrist[2] = {boneIndex(sk, "wrist.l"), boneIndex(sk, "wrist.r")};
    constexpr int kFrames = 48;
    row_.frames.assign(kFrames + 1, base);
    for (int f = 0; f <= kFrames; ++f) {
        std::vector<Transform>& p = row_.frames[static_cast<size_t>(f)];
        // Coup de rame (t de 0 à 1) : on tire 55 % du temps (v de 0, bras
        // tendus vers l'avant, à 1, mains à la poitrine, buste en arrière),
        // puis on revient.
        const float t = static_cast<float>(f % kFrames) / kFrames;
        const float u = t < 0.55f ? t / 0.55f : (t - 0.55f) / 0.45f;
        const float e = u * u * (3.0f - 2.0f * u);
        const float v = t < 0.55f ? e : 1.0f - e;
        const float lean = 22.0f + (-14.0f - 22.0f) * v;
        turnBone(p, sk, spine, Vector3{1.0f, 0.0f, 0.0f}, lean);
        turnBone(p, sk, head, Vector3{1.0f, 0.0f, 0.0f}, -0.6f * lean);
        for (int s = 0; s < 2; ++s) {
            const float side = s == 0 ? 1.0f : -1.0f;   // gauche en +x
            const Vector3 upper = Vector3Lerp(Vector3{0.22f * side, -0.25f, 1.0f}, Vector3{0.12f * side, -0.9f, -0.4f}, v);
            const Vector3 lower = Vector3Lerp(Vector3{0.1f * side, -0.3f, 1.0f}, Vector3{-0.15f * side, 0.1f, 1.0f}, v);
            aimBone(p, sk, arm[s], forearm[s], upper);
            aimBone(p, sk, forearm[s], wrist[s], lower);
        }
    }
    row_.poses.clear();
    for (auto& frame : row_.frames) row_.poses.push_back(frame.data());
    std::snprintf(row_.anim.name, sizeof(row_.anim.name), "%s", "Row");
    row_.anim.boneCount = sk.boneCount;
    row_.anim.keyframeCount = kFrames + 1;
    row_.anim.keyframePoses = row_.poses.data();
}

void CharacterModel::makeRideAnimation() {
    const ModelSkeleton& sk = model_.skeleton;
    if (sit_ == nullptr || sit_->keyframeCount == 0 || sit_->boneCount != sk.boneCount) return;
    const std::vector<Transform> base(sit_->keyframePoses[0], sit_->keyframePoses[0] + sk.boneCount);
    const int spine = boneIndex(sk, "spine");
    const int arm[2] = {boneIndex(sk, "upperarm.l"), boneIndex(sk, "upperarm.r")};
    const int forearm[2] = {boneIndex(sk, "lowerarm.l"), boneIndex(sk, "lowerarm.r")};
    const int wrist[2] = {boneIndex(sk, "wrist.l"), boneIndex(sk, "wrist.r")};
    const int thigh[2] = {boneIndex(sk, "upperleg.l"), boneIndex(sk, "upperleg.r")};
    const int shin[2] = {boneIndex(sk, "lowerleg.l"), boneIndex(sk, "lowerleg.r")};
    const int foot[2] = {boneIndex(sk, "foot.l"), boneIndex(sk, "foot.r")};
    // À cheval : cuisses écartées de part et d'autre du dos et descendues,
    // jambes pendantes ; buste un peu penché ; mains devant, aux rênes.
    // Une seule pose (la bête fait le mouvement), deux images identiques.
    ride_.frames.assign(2, base);
    for (std::vector<Transform>& p : ride_.frames) {
        turnBone(p, sk, spine, Vector3{1.0f, 0.0f, 0.0f}, 10.0f);
        for (int s = 0; s < 2; ++s) {
            const float side = s == 0 ? 1.0f : -1.0f;   // gauche en +x
            aimBone(p, sk, thigh[s], shin[s], Vector3{0.55f * side, -0.75f, 0.5f});
            aimBone(p, sk, shin[s], foot[s], Vector3{0.25f * side, -1.0f, -0.1f});
            aimBone(p, sk, arm[s], forearm[s], Vector3{0.15f * side, -0.8f, 0.5f});
            aimBone(p, sk, forearm[s], wrist[s], Vector3{-0.1f * side, -0.25f, 1.0f});
        }
    }
    ride_.poses.clear();
    for (auto& frame : ride_.frames) ride_.poses.push_back(frame.data());
    std::snprintf(ride_.anim.name, sizeof(ride_.anim.name), "%s", "Ride");
    ride_.anim.boneCount = sk.boneCount;
    ride_.anim.keyframeCount = 2;
    ride_.anim.keyframePoses = ride_.poses.data();
}

void CharacterModel::updateRiding(float dt) {
    idleTime_ += dt;
    propsHidden_ = false;
    if (ride_.frames.empty()) {
        update(dt, 0.0f, 1.0f, 2.0f, false, 0.0f, 10.0f);
        return;
    }
    UpdateModelAnimation(model_, ride_.anim, 0.0f);
}

void CharacterModel::updateSeated(float dt, float strokePhase, float effort) {
    idleTime_ += dt;
    if (sit_ == nullptr) {
        update(dt, 0.0f, 1.0f, 2.0f, false, 0.0f, 10.0f);
        propsHidden_ = true;
        return;
    }
    propsHidden_ = true;   // les mains tiennent les rames
    const float sitPhase = idleTime_ * kAnimFps / static_cast<float>(sit_->keyframeCount);
    if (row_.frames.empty()) {
        UpdateModelAnimation(model_, *sit_, frameAt(sit_, sitPhase));
        return;
    }
    UpdateModelAnimationEx(model_, *sit_, frameAt(sit_, sitPhase), row_.anim, frameAt(&row_.anim, strokePhase),
                           std::clamp(effort * 2.0f, 0.0f, 1.0f));
}

void CharacterModel::makeSwimAnimations() {
    const ModelSkeleton& sk = model_.skeleton;
    if (idle_ == nullptr || idle_->keyframeCount == 0 || idle_->boneCount != sk.boneCount) return;
    const std::vector<Transform> base(idle_->keyframePoses[0], idle_->keyframePoses[0] + sk.boneCount);
    const int hips = boneIndex(sk, "hips"), spine = boneIndex(sk, "spine"), head = boneIndex(sk, "head");
    const int arm[2] = {boneIndex(sk, "upperarm.l"), boneIndex(sk, "upperarm.r")};
    const int forearm[2] = {boneIndex(sk, "lowerarm.l"), boneIndex(sk, "lowerarm.r")};
    const int thigh[2] = {boneIndex(sk, "upperleg.l"), boneIndex(sk, "upperleg.r")};
    const int shin[2] = {boneIndex(sk, "lowerleg.l"), boneIndex(sk, "lowerleg.r")};
    const Vector3 X{1.0f, 0.0f, 0.0f}, Y{0.0f, 1.0f, 0.0f}, Z{0.0f, 0.0f, 1.0f};
    constexpr int kFrames = 48;   // + 1 : la dernière pose = la première (boucle sans saut)

    auto build = [&](MadeAnimation& out, const char* name, auto&& pose) {
        out.frames.assign(kFrames + 1, base);
        for (int f = 0; f <= kFrames; ++f) pose(out.frames[static_cast<size_t>(f)], static_cast<float>(f % kFrames) / kFrames);
        out.poses.clear();
        for (auto& frame : out.frames) out.poses.push_back(frame.data());
        std::snprintf(out.anim.name, sizeof(out.anim.name), "%s", name);
        out.anim.boneCount = sk.boneCount;
        out.anim.keyframeCount = kFrames + 1;
        out.anim.keyframePoses = out.poses.data();
    };

    // Crawl : bras en moulinet (0° le long du corps, 90° en arrière, 180°
    // au-dessus, 270° devant ; tirage sous l'eau de l'avant vers la hanche,
    // retour au-dessus, coude plié), décalés d'un demi-cycle ; battements de
    // jambes ; roulis du buste vers le bras qui tire ; tête relevée ; tout le
    // corps penché en avant depuis les hanches.
    build(swim_, "Swim_Crawl", [&](std::vector<Transform>& p, float t) {
        const float w = 2.0f * PI * t;
        for (int s = 0; s < 2; ++s) {
            const float a = 360.0f * (t + 0.5f * static_cast<float>(s));
            const float recovery = std::max(0.0f, -std::cos(a * DEG2RAD));   // au-dessus de l'eau
            turnBone(p, sk, forearm[s], X, -50.0f * recovery);
            turnBone(p, sk, arm[s], X, a);
            const float kick = 14.0f * std::sin(2.0f * w + PI * static_cast<float>(s));
            turnBone(p, sk, shin[s], X, 12.0f + 8.0f * std::sin(2.0f * w + PI * static_cast<float>(s) + 0.8f));
            turnBone(p, sk, thigh[s], X, kick);
        }
        turnBone(p, sk, head, X, -32.0f);
        turnBone(p, sk, spine, Z, 12.0f * std::sin(w));
        turnBone(p, sk, hips, X, 38.0f);
        const float bob = 0.03f * std::sin(2.0f * w);
        for (Transform& b : p) b.translation.y += bob;
    });

    // Surplace : bras écartés presque à l'horizontale qui godillent
    // (balayage avant / arrière), jambes en rétropédalage genoux pliés,
    // buste à peine penché, léger flottement.
    build(tread_, "Swim_Tread", [&](std::vector<Transform>& p, float t) {
        const float w = 2.0f * PI * t;
        for (int s = 0; s < 2; ++s) {
            const float side = s == 0 ? 1.0f : -1.0f;   // gauche en +x
            turnBone(p, sk, forearm[s], Z, side * 15.0f);
            turnBone(p, sk, arm[s], Z, side * 62.0f);
            turnBone(p, sk, arm[s], Y, side * 24.0f * std::sin(w));
            turnBone(p, sk, shin[s], X, 35.0f);
            turnBone(p, sk, thigh[s], X, -18.0f * std::sin(w + PI * static_cast<float>(s)) - 10.0f);
        }
        turnBone(p, sk, hips, X, 8.0f);
        const float bob = 0.04f * std::sin(w);
        for (Transform& b : p) b.translation.y += bob;
    });
}

CharacterModel::~CharacterModel() { unload(); }

bool CharacterModel::load(const std::string& modelPath, const std::vector<std::string>& animationPaths,
                          const std::string& vertexShader, const std::string& fragmentShader) {
    unload();
    model_ = LoadModel(modelPath.c_str());
    if (model_.meshCount == 0 || model_.skeleton.boneCount == 0) {
        TraceLog(LOG_ERROR, "CHARACTER: cannot load skinned model [%s]", modelPath.c_str());
        return false;
    }

    for (const std::string& path : animationPaths) {
        // Le fichier d'animation contient aussi un mannequin : on le charge
        // uniquement pour connaître l'ordre de ses os.
        Model rig = LoadModel(path.c_str());
        int count = 0;
        ModelAnimation* anims = LoadModelAnimations(path.c_str(), &count);
        for (int i = 0; i < count; ++i) {
            if (!remapAnimation(anims[i], rig.skeleton, model_.skeleton, headScale)) {
                TraceLog(LOG_WARNING, "CHARACTER: animation [%s] does not match the skeleton", anims[i].name);
            }
        }
        UnloadModel(rig);
        if (anims != nullptr) sets_.emplace_back(anims, count);
    }

    idle_ = find("Idle_A");
    walk_ = find("Walking_A");
    run_ = find("Running_A");
    jumpStart_ = find("Jump_Start");
    jumpAir_ = find("Jump_Idle");
    jumpLand_ = find("Jump_Land");
    if (jumpStart_ == nullptr || jumpAir_ == nullptr || jumpLand_ == nullptr) {
        TraceLog(LOG_WARNING, "CHARACTER: jump animations not found, jumping uses locomotion");
    }
    if (idle_ == nullptr || walk_ == nullptr || run_ == nullptr) {
        TraceLog(LOG_ERROR, "CHARACTER: Idle_A / Walking_A / Running_A not found");
        return false;
    }
    makeSwimAnimations();
    // Coups (Rig_Medium_CombatMelee) ; absents : pas d'attaque.
    swings_[0] = find("Melee_1H_Attack_Chop");
    swings_[1] = find("Melee_1H_Attack_Slice_Diagonal");
    swings_[2] = find("Melee_1H_Attack_Slice_Horizontal");
    punch_ = find("Melee_Unarmed_Attack_Punch_A");
    hurt_ = find("Hit_A");
    death_ = find("Death_A");
    sit_ = find("Sit_Chair_Idle");   // Rig_Medium_Simulation (barque) ; absent : debout
    makeRowAnimation();
    makeRideAnimation();

    shader_ = loadShaderWithIncludes(vertexShader, fragmentShader);
    if (shader_.id == 0) {
        TraceLog(LOG_ERROR, "CHARACTER: shader failed to load");
        shader_ = Shader{};
        return false;
    }
    locViewPos_ = GetShaderLocation(shader_, "viewPos");
    locClipBelow_ = GetShaderLocation(shader_, "clipBelow");
    locSelfLight_ = GetShaderLocation(shader_, "selfLight");
    locSkinned_ = GetShaderLocation(shader_, "skinned");
    for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = shader_;

    meshNames_ = readGlbMeshNames(modelPath);
    if (meshNames_.size() != static_cast<size_t>(model_.meshCount)) {
        TraceLog(LOG_WARNING, "CHARACTER: [%s] %d meshes but %d mesh nodes, pieces cannot be found by name", modelPath.c_str(),
                 model_.meshCount, static_cast<int>(meshNames_.size()));
    }
    meshNames_.resize(static_cast<size_t>(model_.meshCount));
    meshVisible_.assign(static_cast<size_t>(model_.meshCount), true);
    handBone_[0] = boneIndex(model_.skeleton, "handslot.r");
    handBone_[1] = boneIndex(model_.skeleton, "handslot.l");
    return true;
}

int CharacterModel::findMesh(const std::string& name) const {
    for (size_t i = 0; i < meshNames_.size(); ++i) {
        if (meshNames_[i] == name) return static_cast<int>(i);
    }
    return -1;
}

bool CharacterModel::addPieces(const std::string& path) {
    if (model_.meshCount == 0) return false;
    Model extra = LoadModel(path.c_str());
    if (extra.meshCount == 0 || extra.skeleton.boneCount == 0) {
        TraceLog(LOG_WARNING, "CHARACTER: [%s] no skinned meshes, pieces skipped", path.c_str());
        if (extra.meshCount > 0) UnloadModel(extra);
        return false;
    }
    // Os du fichier -> os du modèle, par nom (même squelette, autre ordre).
    std::vector<int> bones(extra.skeleton.boneCount, -1);
    for (unsigned j = 0; j < extra.skeleton.boneCount; ++j) {
        bones[j] = boneIndex(model_.skeleton, extra.skeleton.bones[j].name);
        if (bones[j] < 0) {
            TraceLog(LOG_WARNING, "CHARACTER: [%s] bone %s not in the hero skeleton, pieces skipped", path.c_str(),
                     extra.skeleton.bones[j].name);
            UnloadModel(extra);
            return false;
        }
    }
    std::vector<std::string> names = readGlbMeshNames(path);
    names.resize(static_cast<size_t>(extra.meshCount));

    // Matériaux : copies (tableau de cartes propre à ce modèle, libéré par
    // UnloadModel) ; les textures sont libérées à part.
    const int firstMaterial = model_.materialCount;
    model_.materials = static_cast<Material*>(RL_REALLOC(model_.materials, sizeof(Material) * (model_.materialCount + extra.materialCount)));
    for (int k = 0; k < extra.materialCount; ++k) {
        Material m = extra.materials[k];
        m.maps = static_cast<MaterialMap*>(RL_CALLOC(kMaterialMaps, sizeof(MaterialMap)));
        std::memcpy(m.maps, extra.materials[k].maps, sizeof(MaterialMap) * kMaterialMaps);
        m.shader = shader_;
        model_.materials[model_.materialCount++] = m;
        const Texture2D tex = m.maps[MATERIAL_MAP_DIFFUSE].texture;
        if (tex.id != 0 && tex.id != rlGetTextureIdDefault()) extraTextures_.push_back(tex);
    }
    // Maillages : repris tels quels (déjà envoyés au GPU), os renumérotés.
    const int total = model_.meshCount + extra.meshCount;
    model_.meshes = static_cast<Mesh*>(RL_REALLOC(model_.meshes, sizeof(Mesh) * total));
    model_.meshMaterial = static_cast<int*>(RL_REALLOC(model_.meshMaterial, sizeof(int) * total));
    for (int i = 0; i < extra.meshCount; ++i) {
        Mesh mesh = extra.meshes[i];
        if (mesh.boneIndices != nullptr) {
            for (int v = 0; v < mesh.vertexCount * 4; ++v) mesh.boneIndices[v] = static_cast<unsigned char>(bones[mesh.boneIndices[v]]);
            // Déjà envoyés au GPU avec les anciens numéros : renvoyés (déformation sur le GPU).
            const unsigned int vbo = mesh.vboId[RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES];
            if (vbo != 0) rlUpdateVertexBuffer(vbo, mesh.boneIndices, mesh.vertexCount * 4, 0);
        }
        model_.meshes[model_.meshCount] = mesh;
        model_.meshMaterial[model_.meshCount] = firstMaterial + extra.meshMaterial[i];
        ++model_.meshCount;
        meshNames_.push_back(names[static_cast<size_t>(i)]);
        meshVisible_.push_back(false);
    }
    // Le reste du fichier (squelette, matériaux d'origine) est libéré ; ses
    // maillages appartiennent maintenant au modèle.
    extra.meshCount = 0;
    UnloadModel(extra);
    TraceLog(LOG_INFO, "CHARACTER: %d pieces added from [%s]", static_cast<int>(names.size()), path.c_str());
    return true;
}

bool CharacterModel::loadProp(const std::string& id, const std::string& path) {
    Model m = LoadModel(path.c_str());
    if (m.meshCount == 0) {
        TraceLog(LOG_WARNING, "CHARACTER: held object [%s] not loaded", path.c_str());
        return false;
    }
    for (int i = 0; i < m.materialCount; ++i) m.materials[i].shader = shader_;
    props_.push_back(Prop{id, m});
    return true;
}

void CharacterModel::hold(int hand, const std::string& id) {
    if (hand < 0 || hand > 1) return;
    held_[hand] = -1;
    for (size_t i = 0; i < props_.size(); ++i) {
        if (!id.empty() && props_[i].id == id) held_[hand] = static_cast<int>(i);
    }
}

void CharacterModel::unload() {
    for (auto& set : sets_) UnloadModelAnimations(set.first, set.second);
    sets_.clear();
    idle_ = walk_ = run_ = jumpStart_ = jumpAir_ = jumpLand_ = nullptr;
    swings_[0] = swings_[1] = swings_[2] = punch_ = action_ = from_ = hurt_ = death_ = nullptr;
    queued_ = false;
    swim_ = MadeAnimation{};
    tread_ = MadeAnimation{};
    row_ = MadeAnimation{};
    ride_ = MadeAnimation{};
    sit_ = nullptr;
    for (Prop& p : props_) {
        for (int i = 0; i < p.model.materialCount; ++i) {
            const Texture2D tex = p.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture;
            if (tex.id != 0 && tex.id != rlGetTextureIdDefault()) UnloadTexture(tex);
            p.model.materials[i].shader = Shader{};
        }
        UnloadModel(p.model);
    }
    props_.clear();
    held_[0] = held_[1] = -1;
    for (const Texture2D& tex : extraTextures_) UnloadTexture(tex);
    extraTextures_.clear();
    meshNames_.clear();
    meshVisible_.clear();
    if (model_.meshCount > 0) {
        // Le shader appartient à cette classe : on le détache avant UnloadModel.
        for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = Shader{};
        UnloadModel(model_);
    }
    model_ = Model{};
    if (shader_.id != 0 && ownsShader_) UnloadShader(shader_);
    shader_ = Shader{};
    ownsShader_ = true;
}

void CharacterModel::shareShader(const Shader& shader) {
    if (shader.id == 0 || model_.meshCount == 0) return;
    if (shader_.id != 0 && ownsShader_) UnloadShader(shader_);
    shader_ = shader;
    ownsShader_ = false;
    locViewPos_ = GetShaderLocation(shader_, "viewPos");
    locClipBelow_ = GetShaderLocation(shader_, "clipBelow");
    locSelfLight_ = GetShaderLocation(shader_, "selfLight");
    locSkinned_ = GetShaderLocation(shader_, "skinned");
    for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = shader_;
    for (Prop& p : props_) {
        for (int i = 0; i < p.model.materialCount; ++i) p.model.materials[i].shader = shader_;
    }
}

const ModelAnimation* CharacterModel::find(const char* name) const {
    for (const auto& set : sets_) {
        for (int i = 0; i < set.second; ++i) {
            if (std::strcmp(set.first[i].name, name) == 0) return &set.first[i];
        }
    }
    return nullptr;
}

void CharacterModel::update(float dt, float speed, float walkSpeed, float runSpeed, bool airborne, float airTime,
                            float timeSinceLanding, bool swimming) {
    if (idle_ == nullptr) return;
    idleTime_ += dt;
    propsHidden_ = swimming;
    // Mort : chute, puis couché (dernière pose tenue).
    if (dead_ && death_ != nullptr && death_->keyframeCount >= 2) {
        deadTime_ += dt;
        const float last = static_cast<float>(death_->keyframeCount - 1);
        UpdateModelAnimation(model_, *death_, std::min(deadTime_ * kAnimFps, last));
        return;
    }
    if (swimming || airborne) {   // pas de coup en l'air ni dans l'eau
        action_ = nullptr;
        queued_ = false;
    }

    // Nage : surplace (cycle de 1,8 s) mêlé au crawl selon la vitesse ; un
    // cycle de bras tous les ~2 m, jamais plus lent qu'un cycle en 2,4 s.
    if (swimming && !swim_.frames.empty() && !tread_.frames.empty()) {
        treadTime_ += dt;
        swimPhase_ += std::max(speed / 2.0f, 0.42f) * dt;
        const float moving = std::clamp(speed / 1.2f, 0.0f, 1.0f);
        UpdateModelAnimationEx(model_, tread_.anim, frameAt(&tread_.anim, treadTime_ / 1.8f), swim_.anim,
                               frameAt(&swim_.anim, swimPhase_), moving);
        return;
    }
    const bool canJump = jumpStart_ != nullptr && jumpAir_ != nullptr && jumpLand_ != nullptr;

    // En l'air : décollage (fin de Jump_Start, accéléré) qui se fond dans la
    // pose en l'air (Jump_Idle, en boucle).
    if (canJump && airborne) {
        constexpr float kTakeoff = 0.25f;   // s
        const float airFrame = frameAt(jumpAir_, airTime * kAnimFps / static_cast<float>(jumpAir_->keyframeCount));
        if (airTime < kTakeoff) {
            const float startLast = static_cast<float>(jumpStart_->keyframeCount - 1);
            const float startFrame = startLast * (0.45f + 0.55f * airTime / kTakeoff);   // saute l'accroupi
            const float blend = std::clamp((airTime - 0.12f) / (kTakeoff - 0.12f), 0.0f, 1.0f);
            UpdateModelAnimationEx(model_, *jumpStart_, startFrame, *jumpAir_, airFrame, blend);
        } else {
            UpdateModelAnimation(model_, *jumpAir_, airFrame);
        }
        return;
    }

    // Longueur d'un cycle de pas (m) : marche ~ walkSpeed x durée de
    // Walking_A, course ~ runSpeed x durée de Running_A. Le cycle avance
    // selon la distance parcourue : les pieds ne glissent pas.
    const float walkCycle = walkSpeed * static_cast<float>(walk_->keyframeCount) / kAnimFps;
    const float runCycle = runSpeed * static_cast<float>(run_->keyframeCount) / kAnimFps;
    const float runBlend = std::clamp((speed - walkSpeed) / (runSpeed - walkSpeed), 0.0f, 1.0f);
    const float cycle = walkCycle + (runCycle - walkCycle) * runBlend;
    stridePhase_ += speed * dt / std::max(cycle, 0.01f);

    const float idlePhase = idleTime_ * kAnimFps / static_cast<float>(idle_->keyframeCount);

    // Coup en cours : l'animation du coup, mêlée en entrant (0,08 s) et en
    // sortant (0,18 s) à ce que font les jambes (repos, marche, course).
    if (action_ != nullptr) {
        actionTime_ += dt;
        if (queued_ && actionTime_ >= kChainAt * actionLength_) {   // coup retenu : il part
            queued_ = false;
            startSwing(queuedArmed_, true);
        }
        if (actionTime_ >= actionLength_) {
            action_ = nullptr;
        } else {
            const float last = static_cast<float>(std::max(action_->keyframeCount - 1, 0));
            const float frame = std::min(actionTime_ / actionLength_ * last, last);
            const ModelAnimation* base = speed < walkSpeed * 0.5f ? idle_ : (speed < walkSpeed * 1.5f ? walk_ : run_);
            const float baseFrame = base == idle_ ? frameAt(idle_, idlePhase) : frameAt(base, stridePhase_);
            const float in = std::clamp(actionTime_ / 0.08f, 0.0f, 1.0f);
            const float out = std::clamp((actionLength_ - actionTime_) / 0.18f, 0.0f, 1.0f);
            if (from_ != nullptr && in < 1.0f) {
                UpdateModelAnimationEx(model_, *from_, fromFrame_, *action_, frame, in);   // d'un coup à l'autre
            } else {
                UpdateModelAnimationEx(model_, *base, baseFrame, *action_, frame, std::min(in, out));
            }
            if (!hitFired_ && actionTime_ >= actionHit_) {
                hitFired_ = true;
                hitPending_ = true;
            }
            return;
        }
    }

    // Réception : Jump_Land joué 1,6 fois plus vite, puis fondu vers la
    // marche (ou le repos) sur la fin.
    constexpr float kLanding = 0.4f;   // s
    if (canJump && timeSinceLanding < kLanding) {
        const float landLast = static_cast<float>(jumpLand_->keyframeCount - 1);
        const float landFrame = std::min(timeSinceLanding * kAnimFps * 1.6f, landLast);
        const float blend = std::clamp((timeSinceLanding - 0.2f) / (kLanding - 0.2f), 0.0f, 1.0f);
        if (speed < walkSpeed * 0.5f) {
            UpdateModelAnimationEx(model_, *jumpLand_, landFrame, *idle_, frameAt(idle_, idlePhase), blend);
        } else {
            const ModelAnimation* moving = speed < walkSpeed * 1.5f ? walk_ : run_;
            UpdateModelAnimationEx(model_, *jumpLand_, landFrame, *moving, frameAt(moving, stridePhase_), blend);
        }
        return;
    }

    if (speed < walkSpeed) {
        // Repos -> marche.
        const float w = std::clamp(speed / walkSpeed, 0.0f, 1.0f);
        UpdateModelAnimationEx(model_, *idle_, frameAt(idle_, idlePhase), *walk_, frameAt(walk_, stridePhase_), w);
    } else {
        // Marche -> course, au même moment du cycle de pas.
        UpdateModelAnimationEx(model_, *walk_, frameAt(walk_, stridePhase_), *run_, frameAt(run_, stridePhase_), runBlend);
    }
}

bool CharacterModel::attack(bool armed) {
    const ModelAnimation* first = armed ? swings_[0] : punch_;
    if (first == nullptr || first->keyframeCount < 2) return false;
    if (action_ == nullptr) {
        startSwing(armed, false);
        return true;
    }
    // Coup en cours : le suivant est retenu et part dès qu'on peut enchaîner
    // (un seul d'avance).
    if (queued_) return false;
    queued_ = true;
    queuedArmed_ = armed;
    if (actionTime_ >= kChainAt * actionLength_) {
        queued_ = false;
        startSwing(armed, true);
    }
    return true;
}

void CharacterModel::startSwing(bool armed, bool chained) {
    // Coups joués 1,35 fois plus vite que dans le pack (~0,75 s) ; instant où
    // le coup porte : quand l'arme passe devant (part de la durée).
    constexpr float kSpeed = 1.35f;
    constexpr float kHitAt[3] = {0.42f, 0.38f, 0.45f};
    const ModelAnimation* anim = punch_;
    float hitAt = 0.35f;
    // Enchaîné : le nouveau coup part de la pose où en était l'ancien.
    from_ = chained ? action_ : nullptr;
    if (from_ != nullptr) {
        const float last = static_cast<float>(std::max(from_->keyframeCount - 1, 0));
        fromFrame_ = std::min(actionTime_ / std::max(actionLength_, 1e-3f) * last, last);
    }
    if (armed) {
        combo_ = chained ? (combo_ + 1) % 3 : 0;   // enchaîné : le coup suivant
        anim = swings_[combo_] != nullptr ? swings_[combo_] : swings_[0];
        hitAt = kHitAt[combo_];
    }
    action_ = anim;
    actionTime_ = 0.0f;
    actionLength_ = static_cast<float>(anim->keyframeCount - 1) / kAnimFps / kSpeed;
    actionHit_ = hitAt * actionLength_;
    hitFired_ = hitPending_ = false;
}

void CharacterModel::pose(float speed, float walkSpeed, float runSpeed, float idleTime, float strideMeters, Act act, float progress) {
    if (idle_ == nullptr) return;
    propsHidden_ = false;
    const float walkCycle = walkSpeed * static_cast<float>(walk_->keyframeCount) / kAnimFps;
    const float runCycle = runSpeed * static_cast<float>(run_->keyframeCount) / kAnimFps;
    const float runBlend = std::clamp((speed - walkSpeed) / std::max(runSpeed - walkSpeed, 0.01f), 0.0f, 1.0f);
    const float phase = strideMeters / std::max(walkCycle + (runCycle - walkCycle) * runBlend, 0.01f);
    const float idleFrame = frameAt(idle_, idleTime * kAnimFps / static_cast<float>(idle_->keyframeCount));

    const ModelAnimation* anim = act == Act::Attack ? swings_[0] : (act == Act::Hurt ? hurt_ : (act == Act::Death ? death_ : nullptr));
    if (anim != nullptr && anim->keyframeCount >= 2) {
        const float last = static_cast<float>(anim->keyframeCount - 1);
        const float frame = std::clamp(progress, 0.0f, 1.0f) * last;
        if (act == Act::Death) {
            UpdateModelAnimation(model_, *anim, frame);   // chute, puis couché
            return;
        }
        // Coup, coup reçu : mêlés aux jambes en entrant et en sortant.
        const ModelAnimation* base = speed < walkSpeed * 0.5f ? idle_ : (speed < walkSpeed * 1.5f ? walk_ : run_);
        const float baseFrame = base == idle_ ? idleFrame : frameAt(base, phase);
        const float w = std::min(std::clamp(progress / 0.1f, 0.0f, 1.0f), std::clamp((1.0f - progress) / 0.2f, 0.0f, 1.0f));
        UpdateModelAnimationEx(model_, *base, baseFrame, *anim, frame, w);
        return;
    }
    if (speed < walkSpeed) {
        UpdateModelAnimationEx(model_, *idle_, idleFrame, *walk_, frameAt(walk_, phase), std::clamp(speed / walkSpeed, 0.0f, 1.0f));
    } else {
        UpdateModelAnimationEx(model_, *walk_, frameAt(walk_, phase), *run_, frameAt(run_, phase), runBlend);
    }
}

void CharacterModel::flinch() {
    if (hurt_ == nullptr || hurt_->keyframeCount < 2 || dead_) return;
    // Comme un coup (mêlé aux jambes), mais qui ne porte pas ; un coup en
    // cours ou retenu est perdu.
    from_ = nullptr;
    queued_ = false;
    action_ = hurt_;
    actionTime_ = 0.0f;
    actionLength_ = static_cast<float>(hurt_->keyframeCount - 1) / kAnimFps / 1.5f;
    actionHit_ = 1.0e9f;
    hitFired_ = true;
    hitPending_ = false;
}

void CharacterModel::die() {
    dead_ = true;
    deadTime_ = 0.0f;
    action_ = nullptr;
    queued_ = false;
}

bool CharacterModel::hitNow() {
    const bool hit = hitPending_;
    hitPending_ = false;
    return hit;
}

void CharacterModel::draw(Vector3 feet, float facing, Vector3 cameraPosition) const {
    if (shader_.id == 0) return;
    SetShaderValue(shader_, locViewPos_, &cameraPosition, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locClipBelow_, &clipBelow, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locSelfLight_, &selfLight, SHADER_UNIFORM_FLOAT);
    // Comme DrawModelEx, pièce par pièce : les pièces cachées (équipement
    // retiré) ne sont pas dessinées.
    const Matrix place = MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale, scale), MatrixRotate(Vector3{0.0f, 1.0f, 0.0f}, facing)),
                                        MatrixTranslate(feet.x, feet.y, feet.z));
    const Matrix transform = MatrixMultiply(model_.transform, place);
    // Pose courante des os pour la déformation sur le GPU (DrawMesh ne
    // l'envoie pas, contrairement à DrawModelEx). Shader partagé : envoyée
    // avant chaque personnage.
    const int locBones = shader_.locs != nullptr ? shader_.locs[SHADER_LOC_MATRIX_BONETRANSFORMS] : -1;
    if (locBones >= 0 && model_.boneMatrices != nullptr) {
        rlEnableShader(shader_.id);
        rlSetUniformMatrices(locBones, model_.boneMatrices, static_cast<int>(std::min(model_.skeleton.boneCount, 64U)));
    }
    for (int i = 0; i < model_.meshCount; ++i) {
        if (static_cast<size_t>(i) < meshVisible_.size() && !meshVisible_[static_cast<size_t>(i)]) continue;
        const float skinned = model_.meshes[i].boneWeights != nullptr ? 1.0f : 0.0f;
        SetShaderValue(shader_, locSkinned_, &skinned, SHADER_UNIFORM_FLOAT);
        DrawMesh(model_.meshes[i], model_.materials[model_.meshMaterial[i]], transform);
    }
    const float rigid = 0.0f;   // objets tenus : sans os
    SetShaderValue(shader_, locSkinned_, &rigid, SHADER_UNIFORM_FLOAT);
    // Objets en main : repère de l'os de la main (pose courante, dans
    // l'espace du modèle), puis comme le corps. Rangés en nageant et en
    // ramant (les mains sont prises).
    if (propsHidden_ || model_.currentPose == nullptr) return;
    for (int hand = 0; hand < 2; ++hand) {
        if (held_[hand] < 0 || handBone_[hand] < 0) continue;
        const Transform& t = model_.currentPose[handBone_[hand]];
        const Matrix bone = MatrixMultiply(MatrixMultiply(MatrixScale(t.scale.x * propScale, t.scale.y * propScale, t.scale.z * propScale),
                                                          QuaternionToMatrix(t.rotation)),
                                           MatrixTranslate(t.translation.x, t.translation.y, t.translation.z));
        const Model& prop = props_[static_cast<size_t>(held_[hand])].model;
        const Matrix at = MatrixMultiply(prop.transform, MatrixMultiply(bone, transform));
        for (int i = 0; i < prop.meshCount; ++i) DrawMesh(prop.meshes[i], prop.materials[prop.meshMaterial[i]], at);
    }
}

void CharacterModel::setMeshVisible(int mesh, bool visible) {
    if (mesh < 0 || mesh >= model_.meshCount) return;
    if (meshVisible_.size() != static_cast<size_t>(model_.meshCount)) meshVisible_.assign(static_cast<size_t>(model_.meshCount), true);
    meshVisible_[static_cast<size_t>(mesh)] = visible;
}

}  // namespace render
