#pragma once

#include "world/enemies.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace world {
struct Merchant;
struct Villager;
struct Place;
}  // namespace world

namespace core {

class ItemCatalog;
class Inventory;

// Épreuve d'un éclat (story.ini, trial) : ce qui attend le joueur à
// l'endroit d'un objet à rapporter (App::updateTrial).
enum class Trial { None, Riddle, Runner, Waking, Siege, Unquiet, Keeper };

// Quête en cours. Sauvegardé : sa sorte, son donneur, sa cible, où elle en
// est, la récompense et ce qu'il faut rapporter ; le reste (noms, positions)
// est retrouvé dans le monde par les graines (le monde est le même à chaque
// chargement).
struct Quest {
    // Camp : tuer tous les ennemis d'un camp. Courier : porter une lettre.
    // Gather : rapporter des objets trouvés en route. Fetch : rapporter
    // l'objet d'un coffre posé à un lieu. Bounty : abattre le chef d'un camp.
    enum class Kind { Camp, Courier, Gather, Fetch, Bounty };
    Kind kind = Kind::Camp;
    bool byGuard = false;          // donneur : un garde (sinon un marchand de métier)
    std::uint32_t giver = 0;       // graine du donneur
    // Cible : graine du camp (Camp, Bounty), du destinataire (Courier), du nom
    // du lieu (Fetch) ; 0 (Gather).
    std::uint32_t target = 0;
    int progress = 0, total = 1;   // ennemis tués, objets rapportés...
    int gold = 0;
    std::string item;              // objet donné en plus (vide : aucun)
    std::string want;              // Gather, Fetch : l'objet à rapporter (id d'items.ini) ; histoire, Courier : l'objet à porter
    int chapter = -1;              // chapitre de l'histoire principale (-1 : quête ordinaire)
    bool tracked = false;          // suivie, choisie dans le journal (aucune : l'histoire)
    // Retrouvé dans le monde (pas sauvegardé).
    std::string giverTitle, giverTown, targetTitle, targetTown;   // Fetch : targetTown = nom du lieu
    float giverX = 0.0f, giverZ = 0.0f, targetX = 0.0f, targetZ = 0.0f;
    int camp = -1;                 // Camp, Bounty, et l'épreuve d'un porteur (Runner, Keeper) : son numéro
    int group = 0;                 // Camp, Bounty : 0 squelettes, 1 loups, 2 araignées
    std::string site;              // Fetch : mine, graves, ruin, cave
    int stage = 0;                 // épreuve : 0 pas commencée, 1 en cours, 2 surmontée (énigme : indice donné)
    int count = 0;                 // épreuve : vague en cours, ou morts qui ne dorment pas encore
    // Reste à revenir voir le donneur (une lettre se remet au destinataire).
    bool ready() const { return kind != Kind::Courier && progress >= total; }
    // Objectif sur les cartes (sauf une récolte pas finie : partout).
    bool marked() const { return kind != Kind::Gather || ready(); }
};

// Celui à qui l'on parle : un marchand de métier ou un garde.
struct QuestGiver {
    bool guard = false;
    std::uint32_t seed = 0;
    std::string trade;             // forge, chapel, inn, herbalist, clothier, guard...
    std::string title, town;
    float x = 0.0f, z = 0.0f;
};

// Ce que les quêtes lisent du monde.
struct QuestWorld {
    const world::EnemyCamps* enemies = nullptr;
    const std::vector<world::Merchant>* merchants = nullptr;
    const std::vector<world::Villager>* villagers = nullptr;
    const std::vector<world::Place>* places = nullptr;
};

// Quêtes (assets/data/quests.ini) : offres des gens de métier et des
// gardes, quêtes en cours, textes. L'offre d'un donneur ne dépend que de sa
// graine et du nombre de quêtes déjà terminées : la même tant qu'on ne l'a
// pas acceptée. Une quête rendue, le donneur se repose `rest` s de jeu.
class QuestBook {
public:
    bool load(const std::string& path);

    // Ce donneur propose-t-il du travail (selon son métier) ?
    bool gives(const std::string& trade) const;
    int questOf(std::uint32_t giver) const;          // sa quête en cours (-1 : aucune)
    int deliveryFor(std::uint32_t merchant) const;   // quête dont ce marchand attend la lettre (-1 : aucune)
    // Travail que propose g (pas encore accepté) et ses paroles. false :
    // rien à proposer (text dit pourquoi). now : temps de jeu (repos).
    bool offer(const QuestGiver& g, const QuestWorld& w, float now, Quest& out, std::string& text) const;
    // Noms et positions retrouvés dans le monde ; false si le donneur ou la
    // cible n'existe plus.
    bool resolve(Quest& q, const QuestWorld& w) const;
    // Un ennemi du camp `camp` est mort (chief : le chef mis à prix) :
    // quêtes qui viennent d'être remplies.
    std::vector<int> onKill(int camp, bool chief);
    // Récoltes et objets à rapporter : où l'on en est d'après ce qu'on
    // porte ; quêtes qui viennent d'être remplies.
    std::vector<int> onBag(const Inventory& inventory, const ItemCatalog& items);
    // Quête rendue : le donneur se repose jusqu'à now + rest.
    void rest(std::uint32_t giver, float now);

    // Textes (journal, paroles).
    std::string title(const Quest& q) const;
    std::string objective(const Quest& q) const;
    std::string remind(const Quest& q) const;
    std::string done(const Quest& q) const;      // quête rendue, lettre remise
    std::string reward(const Quest& q, const ItemCatalog& items) const;   // « 80 or + Potion de soin » (vide : rien)
    std::string where(const Quest& q) const;     // récolte pas finie : où en trouver (sinon vide)
    std::string chiefName(const Quest& q) const; // prime, épreuve : nom du chef
    std::string chiefMove(const Quest& q) const;   // prime de l'histoire : coup propre au chef (vide : aucun)
    int chiefHealth(const Quest& q, int base) const;   // vie du chef ; base : celle de sa sorte

    // Histoire principale (assets/data/story.ini) : des chapitres qui se
    // suivent, chacun donné par une personne précise d'une ville précise.
    bool loadStory(const std::string& path);
    int chapterCount() const { return static_cast<int>(chapters_.size()); }
    // La grande cloche ([story] great_bell : chapitre après lequel elle sonne de nouveau).
    bool greatBellRings() const { return greatBellAfter_ >= 0 && storyChapter > greatBellAfter_; }
    // La cloche à main ([story] hand_bell : chapitre après lequel on la porte).
    bool handBell() const { return handBellAfter_ >= 0 && storyChapter > handBellAfter_; }
    // Ce que les chapitres finis ont donné au héros (story.ini, gain) : vie,
    // endurance et mana en plus ; cloche à main : mana en moins, portée (m) en plus.
    struct Gains {
        int health = 0, stamina = 0, mana = 0, bellMana = 0, bellRange = 0;
    };
    Gains gains() const;
    std::string gainText(int chapter) const;   // « vie + 10 » (vide : ce chapitre n'en donne pas)
    // L'aube ([story] dawn : chapitre après lequel le soleil repart).
    bool dawnRisen() const { return dawnAfter_ >= 0 && storyChapter > dawnAfter_; }
    // Chapitre qui finit sur place (ring = true) : sa cible atteinte, la quête
    // remplie, il se termine là, sans retour au donneur.
    bool chapterRings(int chapter) const { return chapter >= 0 && chapter < chapterCount() && chapters_[static_cast<size_t>(chapter)].ring; }
    // Le chapitre `id` (story.ini) est-il fini ? (faux s'il n'existe pas)
    bool chapterDone(const std::string& id) const;
    int storyActive() const;       // quête du chapitre en cours (-1 : aucune)
    // Épreuve de son chapitre (Trial::None : aucune) ; combien se relèvent ou
    // arrivent, par vague ; ce que dit la pierre ; ce qui l'annonce.
    Trial trial(const Quest& q) const;
    std::vector<int> trialWaves(const Quest& q) const;
    std::string trialRiddle(const Quest& q) const;
    std::string trialStart(const Quest& q) const;
    // Donneur du chapitre (false : introuvable dans le monde).
    bool storyGiver(int chapter, const QuestWorld& w, QuestGiver& g) const;
    // Quête du chapitre (donneur, cible, récompense) et l'offre du donneur.
    bool storyQuest(int chapter, const QuestWorld& w, Quest& q, std::string& offer) const;
    std::string storyNext(const QuestGiver& g) const;   // « Parler au prêtre de Bolceston. »
    std::string chapterTitle(int chapter) const;
    std::string chapterReward(int chapter, const ItemCatalog& items) const;
    // Cinématique du chapitre (scenes.ini) quand on l'accepte ou quand il
    // est fini ; vide : aucune.
    std::string chapterScene(int chapter, bool done) const;
    int storyChapter = 0;          // prochain chapitre à faire (chapterCount() : histoire finie)
    std::string storyTitle, storyLabel = "Histoire", storyEnd = "Histoire terminée";
    std::string storyOpening;   // [story] opening : cinématique de Nouvelle partie (scenes.ini ; vide : aucune)
    std::string storyFinale;   // [story] finale : sous le menu de l'écran titre, après la fin du jeu

    // Sauvegarde : une fiche par quête (« camp m 123 456 3 5 80 potion - »).
    static std::string encode(const Quest& q);
    static bool decode(const std::string& record, Quest& q);

    std::vector<Quest> active;
    int finished = 0;              // quêtes terminées
    std::vector<std::pair<std::uint32_t, float>> resting;   // donneur, temps de jeu où il a de nouveau du travail
    int maxActive = 6;
    std::string none, later, busy, full;   // pas de travail, repos, trop de quêtes, sac plein
    std::string hello, helloGuard; // premiers mots (marchand, garde)
    std::string courierItem = "letter";
    std::string noticeNew, noticeReady, noticeDone;   // avis à l'écran

private:
    bool offerCamp(const QuestGiver& g, const QuestWorld& w, std::uint32_t h, bool bounty, Quest& q, std::string& text) const;
    bool offerCourier(const QuestGiver& g, const QuestWorld& w, std::uint32_t h, Quest& q, std::string& text) const;
    bool offerGather(const QuestGiver& g, std::uint32_t h, Quest& q, std::string& text) const;
    bool offerFetch(const QuestGiver& g, const QuestWorld& w, std::uint32_t h, Quest& q, std::string& text) const;
    std::vector<std::pair<std::string, std::string>> words(const Quest& q) const;
    const std::string& lookup(const std::vector<std::pair<std::string, std::string>>& table, const std::string& key) const;

    std::vector<std::pair<std::string, std::vector<Quest::Kind>>> givers_;   // métier -> sortes de quêtes
    float rest_ = 600.0f;
    using Table = std::vector<std::pair<std::string, std::string>>;   // clé -> texte (par objet, par lieu...)
    using Lists = std::vector<std::pair<std::string, std::vector<std::string>>>;   // métier -> mots
    // Camp (et prime : mêmes camps, un chef).
    std::vector<std::pair<std::string, std::vector<int>>> campGivers_;
    float campRange_ = 1500.0f;
    int campGoldPerEnemy_ = 12;
    int campGold_[world::kCampGroups] = {};   // or de base, par sorte de camp
    std::vector<std::string> campItems_;
    std::string campName_[world::kCampGroups], campTitle_[world::kCampGroups], campOffer_[world::kCampGroups];   // par sorte de camp
    std::string campObjective_, campReady_, campRemind_, campDone_;
    // Lettre.
    float courierMin_ = 400.0f, courierMax_ = 3000.0f;
    int courierGoldBase_ = 15;
    float courierGoldPerKm_ = 12.0f;
    std::string courierTitle_, courierOffer_, courierObjective_, courierDeliver_;
    // Récolte.
    Lists gatherGivers_;
    Table gatherName_, gatherTitle_, gatherOffer_, gatherWhere_;
    std::vector<std::pair<std::string, std::pair<int, int>>> gatherCount_;
    std::vector<std::pair<std::string, int>> gatherGold_;
    int gatherGoldBase_ = 10;
    std::string gatherObjective_, gatherReady_, gatherRemind_, gatherDone_;
    // Objet à rapporter.
    Lists fetchGivers_;
    float fetchRange_ = 8000.0f;
    int fetchGoldBase_ = 30;
    float fetchGoldPerKm_ = 10.0f;
    Table fetchItem_, fetchObject_, fetchTitle_, fetchOffer_;
    std::string fetchObjective_, fetchReady_, fetchRemind_, fetchDone_;
    // Histoire.
    struct Chapter {
        std::string id, title, giver, target, item, chief, reward;
        Quest::Kind kind = Quest::Kind::Courier;
        int gold = 0;
        int foes = -1;   // camp visé (bounty, camp) : seulement cette sorte (world::CampGroup) ; -1 : n'importe lequel
        bool ring = false;
        std::string move;     // bounty : coup propre au chef (glas, sermon, voix)
        int health = 0;       // bounty : vie du chef (0 : comme une prime ordinaire)
        Gains gain;
        std::string offer, objective, ready, remind, done;
        Trial trial = Trial::None;
        std::vector<int> waves;
        std::string riddle, trialStart, trialObjective, trialDone;
        std::string sceneStart, sceneDone;   // cinématiques (scenes.ini) : chapitre accepté, chapitre fini
    };
    std::vector<Chapter> chapters_;
    std::string storyNext_;
    int greatBellAfter_ = -1, handBellAfter_ = -1, dawnAfter_ = -1;
    const Chapter* chapterOf(const Quest& q) const;
    // Prime.
    float bountyRange_ = 2500.0f, bountyHealth_ = 3.0f;
    int bountyGoldBase_ = 90;
    std::vector<std::string> bountyItems_;
    std::vector<std::string> bountyNames_[world::kCampGroups];
    std::string bountyCampOf_[world::kCampGroups];
    std::string bountyTitle_, bountyOffer_, bountyObjective_, bountyReady_, bountyRemind_, bountyDone_;
};

}  // namespace core
