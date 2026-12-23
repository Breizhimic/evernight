#pragma once

#include <raylib.h>

#include <array>
#include <string>
#include <vector>

namespace core {

// Effets courts, par groupe : chaque groupe a plusieurs variantes
// (assets/sounds/<dossier>/<nom>_1.ogg, _2...), jouées au hasard, jamais
// deux fois la même de suite, la hauteur variée de quelques pour cent.
enum class Sfx {
    StepGrass, StepDirt, StepStone, StepSnow, StepWood, StepWater,
    Swing, HitBone, HitFlesh, Punch, Armor, Block, Parry, Burst,        // combat : armes, poings, bouclier, cercles de feu
    HeroHurt, HeroPain, HeroEffort, HeroDeath,                          // voix du héros
    CultistHurt, CultistShout, CultistDeath,                            // voix des fidèles
    SkeletonRattle, SkeletonCollapse,                                   // squelettes
    WolfGrowl, WolfBite, WolfHurt, WolfHowl, WolfDie,                   // loups
    SpiderHiss, SpiderHurt, SpiderLeap, SpiderBite, SpiderDie,          // araignées
    BoarGrunt, BoarSqueal, BearRoar, BearGroan, PantherSnarl, PantherCry,   // sanglier, ours, panthère
    CowMoo, SheepBleat,                                                 // bêtes de ferme
    ChestLock, ChestOpen, Coins, Pickup, Herb, Drink, Eat, EquipWeapon, EquipArmor,   // objets
    UiMove, UiSelect, UiBack, UiOpen, UiClose, UiError,                 // menus et écrans
    Bell,                                                               // cinématiques
    Whistle,                                                            // appeler son cheval
    Count
};

// Musique (assets/sounds/music/) selon ce qui se passe : écran titre, ville,
// combat, exploration (plusieurs morceaux qui alternent, avec des silences).
enum class Mood { None, Title, Explore, Town, Combat };

// Ambiances en boucle (assets/sounds/ambience/<nom>.ogg) : chacune a un
// niveau voulu (0..1) que son volume rejoint en douceur.
enum class Ambience { Crickets, Wind, Water, Rain, Hooves, Crowd, Count };

// Son du jeu (raylib : InitAudioDevice, Sound, Music). Volumes : général x
// effets (ou créatures, ambiance, musique), réglés dans Paramètres > Son.
// Sans carte son (captures, essais) : rien n'est ouvert ni joué, mais tout
// le reste marche (niveaux, compteurs) ; le journal dit ce qui aurait joué.
class Audio {
public:
    // device : ouvrir la carte son (sinon silencieux). dir : assets/sounds/.
    bool load(const std::string& dir, bool device);
    void unload();

    // Volumes de 0 à 1. Créatures : cris des fidèles, cris, morsures et
    // cliquetis des squelettes, bêtes sauvages et de ferme (le reste des effets : effects).
    void setVolumes(float master, float music, float effects, float ambience, float creatures);

    // Un effet : volume 0..1, pan -1 (gauche) .. 0 (milieu) .. 1 (droite).
    void play(Sfx sfx, float volume = 1.0f, float pan = 0.0f, float pitch = 1.0f);
    // Un effet placé dans le monde (x, z) entendu du point d'écoute : plus
    // faible avec la distance (rien au-delà de `range` m), à gauche ou à
    // droite selon qu'il est à l'ouest ou à l'est.
    void playAt(Sfx sfx, float x, float z, float volume = 1.0f, float range = 30.0f, float pitch = 1.0f);
    void setListener(float x, float z) {
        listenerX_ = x;
        listenerZ_ = z;
    }
    void setAmbience(Ambience ambience, float level);
    void setAmbiencePitch(Ambience ambience, float pitch);   // sabots : plus vite au galop
    // Fondus des ambiances, lecture des boucles : une fois par image.
    void update(float dt);

    // Musique : fondu de 4 s vers le morceau de cette humeur. Exploration : un
    // morceau, puis 20 à 60 s de silence, puis un autre (jamais le même).
    void setMood(Mood mood);

    int plays(Sfx sfx) const { return plays_[static_cast<size_t>(sfx)]; }
    float ambienceLevel(Ambience a) const { return level_[static_cast<size_t>(a)]; }
    static const char* name(Sfx sfx);
    static const char* name(Ambience ambience);

private:
    // Une variante : le son chargé et deux alias (même données) : trois
    // voix, pour que trois loups puissent mordre en même temps.
    static constexpr int kVoices = 3;
    struct Variant {
        std::array<Sound, kVoices> voices{};
    };
    struct Group {
        std::vector<Variant> variants;
        int last = -1;
    };
    bool device_ = false;
    float master_ = 0.8f, music_ = 0.7f, effects_ = 0.8f, ambience_ = 0.7f, creatures_ = 0.8f;
    float listenerX_ = 0.0f, listenerZ_ = 0.0f;
    std::array<Group, static_cast<size_t>(Sfx::Count)> groups_{};
    std::array<int, static_cast<size_t>(Sfx::Count)> plays_{};
    std::array<Music, static_cast<size_t>(Ambience::Count)> loops_{};
    std::array<bool, static_cast<size_t>(Ambience::Count)> loaded_{};
    std::array<float, static_cast<size_t>(Ambience::Count)> target_{}, level_{}, pitch_{};
    unsigned int random_ = 0x9e3779b9U;
    unsigned int nextRandom();

    // Morceaux : titre, exploration 1 à 3, ville, combat.
    static constexpr int kTracks = 6;
    struct Track {
        Music stream{};
        bool loaded = false;
        bool playing = false;               // flux en cours
        bool paused = false;                // mis en pause en fin de fondu (reprend où il en était)
        float gain = 0.0f, target = 0.0f;   // fondu
    };
    std::array<Track, kTracks> tracks_{};
    Mood mood_ = Mood::None;
    int current_ = -1;            // morceau voulu (-1 : silence)
    int lastExplore_ = -1;
    float silence_ = 0.0f;        // exploration : s de silence avant le prochain morceau
    void startTrack(int track);
    void updateMusic(float dt);
};

}  // namespace core
