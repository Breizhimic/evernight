#pragma once

#include "render/coat.h"

#include <raylib.h>

#include <algorithm>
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
    // le modèle : ils sont réordonnés par nom d'os. shader : le même pour tous
    // les personnages (uniformes d'éclairage envoyés une fois) ; owns : celui
    // qui le libère.
    bool load(const std::string& modelPath, const std::vector<std::string>& animationPaths, const Shader& shader, bool owns);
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
    // riposte : deux coups vifs d'affilée, pour un seul appui.
    bool attack(bool armed, bool riposte = false);
    bool attacking() const { return action_ != nullptr; }
    bool riposting() const { return action_ != nullptr && quick_; }
    // Coup chargé : tant que `raise`, l'arme reste levée avant de tomber ;
    // charge() : 0..1, gardée jusqu'à la fin du coup.
    static constexpr float kChargeTime = 0.6f;   // s
    bool raise = false;
    bool charging() const { return action_ != nullptr && raised_; }
    float charge() const { return action_ != nullptr ? std::min(raisedTime_ / kChargeTime, 1.0f) : 0.0f; }
    // Vrai une seule fois par coup, au moment où il porte.
    bool hitNow();
    void stopAction() {   // coup, sursaut ou cloche abandonné (esquive)
        action_ = nullptr;
        queued_ = false;
        ringTime_ = kRingTime;
    }
    // Cloche à main (objet `prop`, à la place de l'arme) : bras droit levé, elle se balance.
    static constexpr float kRingTime = 0.9f;   // s
    void ringBell(const std::string& prop);
    bool ringing() const { return ringTime_ < kRingTime; }
    // Esquive, une roulade vers l'avant (posée par update()) : où elle en est
    // (0..1 ; 1 : aucune).
    float dodge = 1.0f;
    // Bouclier levé devant la poitrine pendant que les jambes marchent (à
    // reculons si `backwards`). shieldHit() : il encaisse un coup.
    bool guard = false;
    bool backwards = false;
    void shieldHit() { shieldHitTime_ = 0.0f; }
    // Coup reçu : un sursaut bref (Hit_A, ~0,45 s) qui interrompt un coup.
    void flinch();
    // Mort : chute (Death_A) puis couché, jusqu'à revive().
    void die();
    void revive() { dead_ = false; }
    bool dead() const { return dead_; }

    // Pose d'un personnage mené de l'extérieur (un modèle partagé par tous
    // les ennemis d'une sorte, posé juste avant d'être dessiné) : repos,
    // marche, course selon la vitesse (stride : foulées cumulées, 1 = un
    // cycle), plus une action à un moment donné (0..1 de sa durée) : coup,
    // coup reçu, chute (la dernière pose est tenue au-delà de 1).
    enum class Act { None, Attack, Hurt, Death, Jump };
    void pose(float speed, float walkSpeed, float runSpeed, float idleTime, float stride, Act act, float progress);
    // Longueur d'une foulée (m) à cette vitesse : la foulée avance de la
    // distance parcourue divisée par elle, les pieds ne glissent pas.
    float strideLength(float speed, float walkSpeed, float runSpeed) const;

    // À appeler entre BeginMode3D() et EndMode3D().
    // Lumières et brouillard : uniformes d'éclairage (LightingUniforms), envoyés avant.
    void draw(Vector3 feet, float facing, Vector3 cameraPosition) const;
    const Shader& shader() const { return shader_; }

    float scale = 0.78f;          // modèle de 2,5 unités -> ~1,7 m avec la tête réduite
    float clipBelow = -1.0e6f;    // m : rien n'est dessiné sous cette hauteur (reflet d'un nageur)
    float selfLight = 0.0f;       // lumière propre (ennemis lisibles la nuit), shader character.fs
    // Morts (pose()) : dos voûté (degrés, buste penché en avant) ; pas
    // saccadés (poses par cycle de marche et par seconde, 0 = fluide).
    // Pièce qui brille (yeux des morts, shader character.fs) : -1 = aucune.
    int glowMesh = -1;
    Vector3 glowColor{0.0f, 0.0f, 0.0f};
    float hunch = 0.0f;
    int jerkSteps = 0;
    const Dyes* dyes = nullptr;   // peau, cheveux et étoffes de celui qu'on dessine (nullptr : la texture telle quelle)
    // Gestes en plus de pose() : bouclier levé (0..1), cloche à main (s depuis
    // qu'elle sonne ; < 0 : aucune), bras au ciel (0..1).
    float posedGuard = 0.0f, posedBell = -1.0f, posedCall = 0.0f;

    // Pièces du modèle (maillages, dans l'ordre du fichier) montrées ou non :
    // équipement (casque, cape, corps, bras, jambes).
    void setMeshVisible(int mesh, bool visible);
    // Teinte de tous ses matériaux (multipliée à la texture ; blanc : aucune).
    void tint(Color color);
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
    void poseClips(float speed, float walkSpeed, float runSpeed, float idleTime, float stride, Act act, float progress);
    void bend();   // dos voûté (hunch) sur la pose courante
    void applyPose(const std::vector<Transform>& pose);   // pose retouchée -> matrices des os
    void updateClips(float dt, float speed, float walkSpeed, float runSpeed, bool airborne, float airTime, float timeSinceLanding, bool swimming);
    void raiseShield(float dt);   // garde, par-dessus la pose courante
    void poseShield(float recoil);   // ... au poids guardWeight_
    void raiseBell(float dt);     // cloche à main, par-dessus la pose courante
    void raiseWeapon();           // coup chargé, par-dessus la pose courante
    void raiseArms(float weight);   // bras au ciel, par-dessus la pose courante
    void tumble();                // esquive, par-dessus la pose courante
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
    int locViewPos_ = -1, locClipBelow_ = -1, locSelfLight_ = -1, locSkinned_ = -1, locGlow_ = -1, locDyed_ = -1, locDyes_ = -1;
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
    float guardWeight_ = 0.0f;                   // 0 bouclier baissé .. 1 levé
    float shieldHitTime_ = 10.0f;                // s depuis le dernier coup encaissé
    int bell_ = -1;                              // la cloche (indice dans props_)
    float ringTime_ = kRingTime;                 // s depuis qu'elle sonne
    bool dead_ = false;
    float deadTime_ = 0.0f;
    const ModelAnimation* action_ = nullptr;
    float actionTime_ = 0.0f, actionLength_ = 0.0f, actionHit_ = 0.0f;
    bool hitFired_ = false, hitPending_ = false;
    bool queued_ = false, queuedArmed_ = false;   // coup suivant demandé pendant celui-ci
    const ModelAnimation* from_ = nullptr;        // coup précédent (enchaînement), et sa pose
    float fromFrame_ = 0.0f;
    int combo_ = 0;
    int quickLeft_ = 0;                           // coups de la riposte encore à partir
    bool quick_ = false;                          // le coup en cours en est un
    static constexpr float kRaiseAt = 0.6f;       // part de l'élan où l'arme est en haut
    bool raised_ = false;                         // arme retenue en l'air (raise)
    float raisedTime_ = 0.0f;                     // depuis combien de temps
    static constexpr float kChainAt = 0.55f;      // part du coup après laquelle le suivant peut partir
    void startSwing(bool armed, bool chained);
    float idleTime_ = 0.0f;       // secondes dans l'animation de repos
    float stridePhase_ = 0.0f;    // 0..1 dans le cycle de pas (commun marche/course)
};

}  // namespace render
