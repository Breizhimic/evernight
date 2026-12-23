#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace core {

// Partie sauvegardée : un fichier texte lisible par emplacement
// (saves/partie_1.ini à partie_3.ini, partie_auto.ini pour la sauvegarde
// automatique), lu avec IniFile comme les réglages. Le monde lui-même
// (relief, objets, chevaux sauvages, barques) est recréé à l'identique au
// chargement : seul ce qui change en jouant est gardé ici. L'exploration de
// la carte est à côté, dans partie_<n>_explored.bin (world::Exploration).
struct SaveGame {
    static constexpr int kVersion = 1;
    static constexpr int kSlots = 3;   // emplacements manuels (1 à 3) ; 0 = automatique

    std::string map;            // carte (« tivia ») : une partie d'une autre carte est refusée
    long long date = 0;         // écriture (secondes depuis 1970)
    float playTime = 0.0f;      // s de jeu
    std::string place;          // lieu où l'on était (liste des parties)

    float x = 0.0f, z = 0.0f, facing = 0.0f;
    float health = 100.0f, mana = 100.0f, stamina = 100.0f;

    // Inventaire : (id de l'objet, nombre) par case ; id vide = case vide.
    int gold = 0;
    std::vector<std::pair<std::string, int>> bag;
    std::vector<std::pair<std::string, int>> slots;   // dans l'ordre de core::Slot

    // Son cheval (-1 : aucun) : numéro parmi les chevaux posés au chargement
    // (même tirage), où il est ; et si on le monte.
    int horse = -1;
    float horseX = 0.0f, horseZ = 0.0f, horseHeading = 0.0f;
    bool riding = false;
    // Barque où l'on est assis (-1 : à pied), et où elle est.
    int boat = -1;
    float boatX = 0.0f, boatZ = 0.0f, boatHeading = 0.0f;

    std::string weather;        // temps qu'il fait (nom de world::Weather)
    float hour = -1.0f;         // heure du jour (0 à 24) ; -1 : partie d'avant l'heure

    // Ce qui a changé dans le monde (le reste est recréé à l'identique) :
    // sacs de butin au sol, touffes d'herbe cueillies, coffres ouverts (ce
    // qui y reste), marchands avec qui on a commercé (leur or, leur stock).
    struct Contents {
        int gold = 0;
        std::vector<std::pair<std::string, int>> items;
    };
    struct Loot {
        float x = 0.0f, z = 0.0f;
        float left = 0.0f;      // s avant que le sac disparaisse
        Contents what;
    };
    struct Chest {
        std::uint32_t id = 0;   // graine de son camp
        Contents what;          // ce qui y reste (rien : vidé)
    };
    struct Stock {
        std::uint32_t seed = 0;   // graine du marchand
        Contents what;
    };
    std::vector<Loot> loot;
    std::vector<std::pair<std::uint32_t, float>> herbs;   // touffe cueillie (graine), s avant qu'elle repousse
    std::vector<Chest> chests;
    std::vector<Stock> merchants;
    // Quêtes en cours (une fiche par quête, core::QuestBook::encode) et
    // nombre de quêtes terminées. Absentes des parties d'avant les quêtes.
    std::vector<std::string> quests;
    int questsDone = 0;
    // Donneurs au repos : graine, temps de jeu où ils ont de nouveau du travail.
    std::vector<std::pair<std::uint32_t, float>> questRest;
    int storyChapter = 0;   // histoire principale : prochain chapitre
    // Entrées du codex connues (lore.ini) ; absentes des parties d'avant le
    // codex : celles du départ.
    std::vector<std::string> codex;

    bool write(const std::string& path) const;
    // false : fichier absent, illisible, ou d'une autre version.
    bool read(const std::string& path);
};

// Fichier d'un emplacement (0 : automatique ; -1 : la partie neuve, écrite au
// lancement, jamais listée) et de son exploration.
std::string saveSlotPath(int slot);
std::string saveExplorationPath(int slot);
// Nom affiché : « Sauvegarde automatique », « Partie 2 ».
std::string saveSlotName(int slot);

}  // namespace core
