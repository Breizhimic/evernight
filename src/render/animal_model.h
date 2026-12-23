#pragma once

#include "render/coat.h"

#include <raylib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace render {

// Animal animé (glTF de Quaternius : cheval, loup, et les bêtes que
// tools/beasts.py en tire) : repos, broutage, pas et
// galop. Comme le personnage, il n'est jamais affiché tel quel : il est
// rendu dans une image cachée que la passe ASCII convertit en symboles.
// Un seul modèle sert à plusieurs bêtes : on pose l'animation de l'une,
// on la dessine, puis la suivante. Shader : celui du personnage (mêmes
// lumières), prêté.
class AnimalModel {
public:
    AnimalModel() = default;
    AnimalModel(const AnimalModel&) = delete;
    AnimalModel& operator=(const AnimalModel&) = delete;
    ~AnimalModel();

    // Noms des animations (sans le préfixe « Armature| » de l'export) ; vide :
    // absente. Pas de galop : la marche accélérée ; pas de broutage ni de
    // tête basse : le repos.
    struct Names {
        std::string idle = "Idle", graze = "Eating", headLow = "Idle_Headlow";
        std::string walk = "Walk", gallop = "Gallop";
        std::string attack = "Attack", hurt = "Idle_HitReact_Left", death = "Death";
        std::string leap = "Leap";   // bond (araignée, panthère)
    };
    // length : longueur voulue du corps (m), le modèle est mis à l'échelle.
    bool load(const std::string& path, const Shader& shader, float length, const Names& names = Names{});
    void unload();
    bool ready() const { return model_.meshCount > 0 && walk_ != nullptr; }

    enum class Rest { Stand, Graze, HeadLow };
    // Pose une bête : repos (rest, restTime en s) à l'arrêt, puis pas, puis
    // galop selon speed (m/s) ; stride : foulées cumulées (1 = un cycle).
    void pose(float speed, float walkSpeed, float gallopSpeed, Rest rest, float restTime, float stride);
    // Idem, plus une action à un moment donné (0..1 de sa durée) : morsure,
    // coup reçu (mêlés à l'allure en entrant et en sortant), chute (la
    // dernière pose est tenue au-delà de 1).
    enum class Act { None, Attack, Hurt, Death, Leap };
    void poseAction(Act act, float progress, float speed, float walkSpeed, float gallopSpeed, float restTime, float stride);
    // Longueur d'une foulée (m) à cette vitesse : le cycle avance selon la
    // distance parcourue, les sabots ne glissent pas.
    float strideLength(float speed, float walkSpeed, float gallopSpeed) const;
    // Entre BeginMode3D() et EndMode3D() ; facing : 0 = vers +z. coat : sa robe
    // (nullptr : couleurs du modèle), seed : la place de ses taches.
    void draw(Vector3 feet, float facing, Vector3 cameraPosition, float clipBelow, const Coat* coat, std::uint32_t seed) const;

    float saddleHeight() const { return saddle_; }   // m : dos de la bête, pour le cavalier
    float selfLight = 0.0f;   // lumière propre (ennemis lisibles la nuit), shader character.fs
    float length() const { return length_; }

private:
    const ModelAnimation* find(const std::string& name) const;
    // Partie du corps de chaque matériau, d'après son nom dans le fichier.
    enum class Part { Body, Belly, Mane, Muzzle, Hooves, Horn, Antler, Other };
    // Pose d'une animation à une image fractionnaire, mélange de deux poses,
    // envoi d'une pose à raylib (une seule image).
    void sample(const ModelAnimation& anim, float frame, std::vector<Transform>& out) const;
    static void mix(std::vector<Transform>& a, const std::vector<Transform>& b, float t);
    void apply(const std::vector<Transform>& pose);
    void basePose(float speed, float walkSpeed, float gallopSpeed, Rest rest, float restTime, float stride, std::vector<Transform>& out);

    Model model_{};
    std::vector<Part> parts_;   // par matériau
    std::vector<Color> colors_; // ... et sa couleur d'origine
    Shader shader_{};            // prêté (celui du personnage)
    ModelAnimation* anims_ = nullptr;
    int animCount_ = 0;
    const ModelAnimation* idle_ = nullptr;
    const ModelAnimation* graze_ = nullptr;
    const ModelAnimation* headLow_ = nullptr;
    const ModelAnimation* walk_ = nullptr;
    const ModelAnimation* gallop_ = nullptr;
    const ModelAnimation* attack_ = nullptr;
    const ModelAnimation* hurt_ = nullptr;
    const ModelAnimation* death_ = nullptr;
    const ModelAnimation* leap_ = nullptr;
    std::vector<Transform> poseA_, poseB_;   // poses de travail (allure, action)
    float scale_ = 1.0f;
    Vector3 center_{};           // milieu de la boîte du modèle (unités du modèle)
    std::vector<Transform> blended_;   // pose mélangée (apply)
    Transform* blendedPose_ = nullptr;
    float saddle_ = 1.2f;
    float length_ = 2.4f;
    int locViewPos_ = -1, locClipBelow_ = -1, locSelfLight_ = -1, locSkinned_ = -1;
    int locLegs_ = -1, locSpots_ = -1, locGrain_ = -1;
};

}  // namespace render
