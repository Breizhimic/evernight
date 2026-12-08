#pragma once

#include <raylib.h>

#include <string>
#include <utility>
#include <vector>

namespace render {

// Modèle 3D animé (glTF) : repos, marche et course mélangés selon la vitesse.
// Il n'est jamais affiché tel quel : il est rendu dans une image cachée que la
// passe ASCII convertit en symboles.
class CharacterModel {
public:
    CharacterModel() = default;
    CharacterModel(const CharacterModel&) = delete;
    CharacterModel& operator=(const CharacterModel&) = delete;
    ~CharacterModel();

    // Les fichiers d'animation peuvent avoir leurs os dans un autre ordre que
    // le modèle : ils sont réordonnés par nom d'os.
    bool load(const std::string& modelPath, const std::vector<std::string>& animationPaths,
              const std::string& vertexShader, const std::string& fragmentShader);
    void unload();

    // speed (m/s) choisit le mélange repos / marche / course.
    // Saut : airborne + airTime (s depuis le décollage) ; timeSinceLanding
    // (s) joue la réception puis revient à la marche.
    // Nage (swimming) : surplace à l'arrêt, crawl en avançant.
    void update(float dt, float speed, float walkSpeed, float runSpeed, bool airborne, float airTime,
                float timeSinceLanding, bool swimming = false);
    // Assis dans une barque (Sit_Chair_Idle de KayKit) : coups de rame
    // (strokePhase : 1 = un coup) mêlés à la pose assise selon l'effort (0..1).
    void updateSeated(float dt, float strokePhase, float effort);
    // À cheval : assis jambes écartées, mains aux rênes (pose fixe).
    void updateRiding(float dt);

    // Coup : arme en main (trois coups qui s'enchaînent : de haut, en
    // diagonale, de côté) ou poing. Joué une fois par update(), mêlé à la
    // marche au début et à la fin ; annulé en sautant ou en nageant.
    // Pendant un coup, l'appui est retenu : le coup suivant part dès 55 % du
    // coup en cours. false : rien de lancé ni de retenu (déjà un d'avance).
    bool attack(bool armed);
    bool attacking() const { return action_ != nullptr; }
    // Vrai une seule fois par coup, au moment où il porte.
    bool hitNow();
    // Coup reçu : un sursaut bref (Hit_A, ~0,45 s) qui interrompt un coup.
    void flinch();
    // Mort : chute (Death_A) puis couché, jusqu'à revive().
    void die();
    void revive() { dead_ = false; }
    bool dead() const { return dead_; }

    // Pose d'un personnage mené de l'extérieur (un modèle partagé par tous
    // les ennemis d'une sorte, posé juste avant d'être dessiné) : repos,
    // marche, course selon la vitesse (foulée : m parcourus), plus une action
    // à un moment donné (0..1 de sa durée) : coup, coup reçu, chute (la
    // dernière pose est tenue au-delà de 1).
    enum class Act { None, Attack, Hurt, Death };
    void pose(float speed, float walkSpeed, float runSpeed, float idleTime, float strideMeters, Act act, float progress);

    // À appeler entre BeginMode3D() et EndMode3D().
    // Lumières et brouillard : uniformes d'éclairage (LightingUniforms), envoyés avant.
    void draw(Vector3 feet, float facing, Vector3 cameraPosition) const;
    const Shader& shader() const { return shader_; }
    // Utiliser le shader d'un autre modèle (même éclairage, uniformes envoyés
    // une fois) au lieu du sien, qui est libéré.
    void shareShader(const Shader& shader);

    float scale = 0.78f;          // modèle de 2,5 unités -> ~1,7 m avec la tête réduite
    float clipBelow = -1.0e6f;    // m : rien n'est dessiné sous cette hauteur (reflet d'un nageur)
    float selfLight = 0.0f;       // lumière propre (ennemis lisibles la nuit), shader character.fs

    // Pièces du modèle (maillages, dans l'ordre du fichier) montrées ou non :
    // équipement (casque, cape, corps, bras, jambes).
    void setMeshVisible(int mesh, bool visible);
    int meshCount() const { return model_.meshCount; }
    // Maillage d'après le nom de son nœud glTF (« Knight_Helmet ») ; -1 : aucun.
    int findMesh(const std::string& name) const;
    // Ajoute au modèle les maillages d'un autre personnage du même squelette
    // (KayKit : Barbarian.glb, Ranger.glb...), cachés au départ : on les
    // montre selon l'équipement. Leurs os sont renumérotés par nom.
    bool addPieces(const std::string& path);

    // Objets tenus en main (armes, boucliers) : modèles glTF fixes, posés sur
    // l'os handslot.r (main droite, hand 0) ou handslot.l (main gauche, 1).
    bool loadProp(const std::string& id, const std::string& path);
    void hold(int hand, const std::string& id);   // "" : main vide
    float propScale = 0.7f;       // les armes KayKit sont faites pour une tête deux fois plus grosse

    float headScale = 0.62f;      // proportions moins « chibi »

private:
    const ModelAnimation* find(const char* name) const;

    // Animation fabriquée par le code (KayKit n'a pas de nage) : ses poses
    // restent ici (raylib ne doit pas les libérer).
    struct MadeAnimation {
        std::vector<std::vector<Transform>> frames;
        std::vector<ModelAnimPose> poses;
        ModelAnimation anim{};
    };
    void makeSwimAnimations();
    void makeRowAnimation();
    void makeRideAnimation();
    MadeAnimation swim_, tread_;   // crawl ; surplace
    MadeAnimation row_;            // coup de rame, assis
    MadeAnimation ride_;           // à cheval
    const ModelAnimation* sit_ = nullptr;
    float swimPhase_ = 0.0f;       // cycle de bras (0..1, cumulé)
    float treadTime_ = 0.0f;

    Model model_{};
    Shader shader_{};
    bool ownsShader_ = true;
    int locViewPos_ = -1, locClipBelow_ = -1, locSelfLight_ = -1, locSkinned_ = -1;
    std::vector<bool> meshVisible_;
    std::vector<std::string> meshNames_;
    std::vector<Texture2D> extraTextures_;   // textures des pièces ajoutées (à libérer)
    struct Prop {
        std::string id;
        Model model{};
    };
    std::vector<Prop> props_;
    int held_[2] = {-1, -1};                 // objet de chaque main (indice dans props_)
    int handBone_[2] = {-1, -1};             // handslot.r, handslot.l
    bool propsHidden_ = false;               // en nageant, en ramant
    std::vector<std::pair<ModelAnimation*, int>> sets_;   // tableaux chargés (pour les libérer)
    const ModelAnimation* idle_ = nullptr;
    const ModelAnimation* walk_ = nullptr;
    const ModelAnimation* run_ = nullptr;
    const ModelAnimation* jumpStart_ = nullptr;   // décollage
    const ModelAnimation* jumpAir_ = nullptr;     // en l'air (boucle)
    const ModelAnimation* jumpLand_ = nullptr;    // réception
    // Coups (Rig_Medium_CombatMelee) : animation en cours, temps (s), durée,
    // instant où il porte.
    const ModelAnimation* swings_[3] = {nullptr, nullptr, nullptr};
    const ModelAnimation* punch_ = nullptr;
    const ModelAnimation* hurt_ = nullptr;    // Hit_A
    const ModelAnimation* death_ = nullptr;   // Death_A
    bool dead_ = false;
    float deadTime_ = 0.0f;
    const ModelAnimation* action_ = nullptr;
    float actionTime_ = 0.0f, actionLength_ = 0.0f, actionHit_ = 0.0f;
    bool hitFired_ = false, hitPending_ = false;
    bool queued_ = false, queuedArmed_ = false;   // coup suivant demandé pendant celui-ci
    const ModelAnimation* from_ = nullptr;        // coup précédent (enchaînement), et sa pose
    float fromFrame_ = 0.0f;
    int combo_ = 0;
    static constexpr float kChainAt = 0.55f;      // part du coup après laquelle le suivant peut partir
    void startSwing(bool armed, bool chained);
    float idleTime_ = 0.0f;       // secondes dans l'animation de repos
    float stridePhase_ = 0.0f;    // 0..1 dans le cycle de pas (commun marche/course)
};

}  // namespace render
