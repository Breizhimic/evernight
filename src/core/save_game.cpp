#include "core/save_game.h"

#include "core/ini_file.h"
#include "core/paths.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace core {

namespace {

// Cases d'objets en une ligne : « id nombre » par case, « - » pour une case
// vide (« longsword 1 - potion 3 »).
std::string encodeStacks(const std::vector<std::pair<std::string, int>>& stacks) {
    std::string out;
    for (const auto& [id, count] : stacks) {
        if (!out.empty()) out += ' ';
        out += id.empty() || count <= 0 ? std::string("-") : id + " " + std::to_string(count);
    }
    return out;
}

std::vector<std::pair<std::string, int>> decodeStacks(const std::string& line) {
    std::vector<std::pair<std::string, int>> out;
    std::istringstream in(line);
    std::string word;
    while (in >> word) {
        if (word == "-") {
            out.emplace_back(std::string{}, 0);
            continue;
        }
        int count = 1;
        if (!(in >> count)) count = 1;
        out.emplace_back(word, count);
    }
    return out;
}

// Plusieurs fiches sur une ligne, séparées par « | » ; une fiche : des mots
// séparés par des espaces. Contenu : « or id nombre id nombre... ».
std::string encodeContents(const SaveGame::Contents& c) {
    std::string out = std::to_string(c.gold);
    for (const auto& [id, count] : c.items) {
        if (!id.empty() && count > 0) out += " " + id + " " + std::to_string(count);
    }
    return out;
}

SaveGame::Contents decodeContents(std::istringstream& in) {
    SaveGame::Contents c;
    if (!(in >> c.gold)) c.gold = 0;
    std::string id;
    int count = 0;
    while (in >> id >> count) {
        if (count > 0) c.items.emplace_back(id, count);
    }
    return c;
}

std::vector<std::string> records(const std::string& line) {
    std::vector<std::string> out;
    std::string current;
    for (const char ch : line + "|") {
        if (ch != '|') {
            current += ch;
            continue;
        }
        if (current.find_first_not_of(' ') != std::string::npos) out.push_back(current);
        current.clear();
    }
    return out;
}

}  // namespace

bool SaveGame::write(const std::string& path) const {
    namespace fs = std::filesystem;
    std::error_code ignored;
    fs::create_directories(fs::path(path).parent_path(), ignored);
    // Écrit à côté puis remplace : un arrêt en pleine écriture ne laisse
    // jamais une partie à moitié écrite.
    const std::string temp = path + ".tmp";
    {
        std::ofstream out(temp, std::ios::binary);
        if (!out) return false;
        out << std::fixed << std::setprecision(3);
        out << "# Partie sauvegardée (Glyphes), écrite par le jeu.\n\n";
        out << "[game]\n";
        out << "version = " << kVersion << "\n";
        out << "map = " << map << "\n";
        out << "date = " << date << "\n";
        out << "play_time = " << playTime << "\n";
        out << "place = \"" << place << "\"\n\n";
        out << "[player]\n";
        out << "position = " << x << " " << z << "\n";
        out << "facing = " << facing << "\n";
        out << "health = " << health << "\n";
        out << "mana = " << mana << "\n";
        out << "stamina = " << stamina << "\n\n";
        out << "[inventory]\n";
        out << "# Une case par « id nombre », « - » : case vide. Équipement dans\n";
        out << "# l'ordre : tête, cape, torse, mains, jambes, pieds, cou, anneaux,\n";
        out << "# main droite, main gauche, raccourcis 1 à 4.\n";
        out << "gold = " << gold << "\n";
        out << "bag = " << encodeStacks(bag) << "\n";
        out << "equipped = " << encodeStacks(slots) << "\n\n";
        out << "[horse]\n";
        out << "index = " << horse << "\n";
        out << "position = " << horseX << " " << horseZ << "\n";
        out << "heading = " << horseHeading << "\n";
        out << "riding = " << (riding ? "true" : "false") << "\n\n";
        out << "[boat]\n";
        out << "index = " << boat << "\n";
        out << "position = " << boatX << " " << boatZ << "\n";
        out << "heading = " << boatHeading << "\n\n";
        out << "[world]\n";
        out << "weather = \"" << weather << "\"\n";
        out << "hour = " << hour << "\n\n";
        out << "[pickups]\n";
        out << "# Fiches séparées par « | ». Sac de butin : « x z secondes or id nombre... »\n";
        out << "# (secondes avant qu'il disparaisse). Coffre ouvert : « graine-du-camp\n";
        out << "# or id nombre... » (ce qui y reste). Herbe cueillie : « graine secondes »\n";
        out << "# (avant qu'elle repousse).\n";
        out << "loot =";
        for (size_t i = 0; i < loot.size(); ++i) {
            out << (i > 0 ? " | " : " ") << loot[i].x << " " << loot[i].z << " " << loot[i].left << " " << encodeContents(loot[i].what);
        }
        out << "\nchests =";
        for (size_t i = 0; i < chests.size(); ++i) out << (i > 0 ? " | " : " ") << chests[i].id << " " << encodeContents(chests[i].what);
        out << "\nherbs =";
        for (const auto& [seed, left] : herbs) out << " " << seed << " " << left;
        out << "\n\n";
        out << "[merchants]\n";
        out << "# Marchands avec qui on a commercé : « graine or id nombre... », séparés\n";
        out << "# par « | ». Les autres ont leur stock de départ.\n";
        out << "stock =";
        for (size_t i = 0; i < merchants.size(); ++i) out << (i > 0 ? " | " : " ") << merchants[i].seed << " " << encodeContents(merchants[i].what);
        out << "\n\n";
        out << "[quests]\n";
        out << "# En cours, séparées par « | » : « sorte donneur(m marchand, g garde)\n";
        out << "# graine-du-donneur graine-de-la-cible fait total or objet à-rapporter\n# chapitre-de-l'histoire (-1 : quête ordinaire) suivie (0, 1) ».\n";
        out << "# rest : donneurs au repos, « graine temps-de-jeu » (s) jusqu'à leur prochain travail.\n";
        out << "# story : chapitre de l'histoire principale où l'on en est (0 : le premier).\n";
        out << "done = " << questsDone << "\n";
        out << "story = " << storyChapter << "\n";
        out << "active =";
        for (size_t i = 0; i < quests.size(); ++i) out << (i > 0 ? " | " : " ") << quests[i];
        out << "\n";
        out << "rest =";
        for (const auto& [giver, until] : questRest) out << " " << giver << " " << until;
        out << "\n\n";
        out << "[codex]\n";
        out << "# Entrées du codex connues (assets/data/lore.ini).\n";
        out << "known =";
        for (const std::string& id : codex) out << " " << id;
        out << "\n";
        out.close();   // vide le tampon : un disque plein se voit ici, avant de remplacer l'ancienne
        if (!out) return false;
    }
    fs::rename(temp, path, ignored);
    if (ignored) {
        fs::remove(temp, ignored);
        return false;
    }
    return true;
}

bool SaveGame::read(const std::string& path) {
    IniFile ini;
    if (!ini.load(path)) return false;
    if (static_cast<int>(ini.number("game", "version", 0.0f)) != kVersion) return false;
    *this = SaveGame{};
    map = ini.text("game", "map", "");
    date = std::atoll(ini.text("game", "date", "0").c_str());
    playTime = ini.number("game", "play_time", 0.0f);
    place = ini.text("game", "place", "");
    float v[2] = {0.0f, 0.0f};
    if (ini.numbers("player", "position", v, 2) != 2) return false;
    x = v[0];
    z = v[1];
    facing = ini.number("player", "facing", 0.0f);
    health = ini.number("player", "health", health);
    mana = ini.number("player", "mana", mana);
    stamina = ini.number("player", "stamina", stamina);
    gold = static_cast<int>(ini.number("inventory", "gold", 0.0f));
    bag = decodeStacks(ini.text("inventory", "bag", ""));
    slots = decodeStacks(ini.text("inventory", "equipped", ""));
    horse = static_cast<int>(ini.number("horse", "index", -1.0f));
    if (ini.numbers("horse", "position", v, 2) == 2) {
        horseX = v[0];
        horseZ = v[1];
    }
    horseHeading = ini.number("horse", "heading", 0.0f);
    riding = ini.flag("horse", "riding", false);
    boat = static_cast<int>(ini.number("boat", "index", -1.0f));
    if (ini.numbers("boat", "position", v, 2) == 2) {
        boatX = v[0];
        boatZ = v[1];
    }
    boatHeading = ini.number("boat", "heading", 0.0f);
    weather = ini.text("world", "weather", "");
    hour = ini.number("world", "hour", -1.0f);
    for (const std::string& r : records(ini.text("pickups", "loot", ""))) {
        std::istringstream in(r);
        Loot l;
        if (!(in >> l.x >> l.z >> l.left)) continue;
        l.what = decodeContents(in);
        loot.push_back(std::move(l));
    }
    for (const std::string& r : records(ini.text("pickups", "chests", ""))) {
        std::istringstream in(r);
        unsigned long long id = 0;
        if (!(in >> id)) continue;
        chests.push_back(Chest{static_cast<std::uint32_t>(id), decodeContents(in)});
    }
    {
        // Parties d'avant [pickups] : « [world] chests = graine graine... » (vidés).
        std::istringstream old(ini.text("world", "chests", ""));
        unsigned long long id = 0;
        while (old >> id) chests.push_back(Chest{static_cast<std::uint32_t>(id), Contents{}});
    }
    {
        std::istringstream in(ini.text("pickups", "herbs", ""));
        unsigned long long seed = 0;
        float left = 0.0f;
        while (in >> seed >> left) herbs.emplace_back(static_cast<std::uint32_t>(seed), left);
    }
    for (const std::string& r : records(ini.text("merchants", "stock", ""))) {
        std::istringstream in(r);
        unsigned long long seed = 0;
        if (!(in >> seed)) continue;
        merchants.push_back(Stock{static_cast<std::uint32_t>(seed), decodeContents(in)});
    }
    questsDone = static_cast<int>(ini.number("quests", "done", 0.0f));
    storyChapter = static_cast<int>(ini.number("quests", "story", 0.0f));
    quests = records(ini.text("quests", "active", ""));
    {
        std::istringstream in(ini.text("quests", "rest", ""));
        unsigned long long giver = 0;
        float until = 0.0f;
        while (in >> giver >> until) questRest.emplace_back(static_cast<std::uint32_t>(giver), until);
    }
    {
        std::istringstream in(ini.text("codex", "known", ""));
        for (std::string id; in >> id;) codex.push_back(id);
    }
    return true;
}

std::string saveSlotPath(int slot) {
    if (slot < 0) return savePath("partie_neuve.ini");
    return savePath(slot <= 0 ? std::string("partie_auto.ini") : "partie_" + std::to_string(slot) + ".ini");
}

std::string saveExplorationPath(int slot) {
    if (slot < 0) return savePath("partie_neuve_explored.bin");
    return savePath(slot <= 0 ? std::string("partie_auto_explored.bin") : "partie_" + std::to_string(slot) + "_explored.bin");
}

std::string saveSlotName(int slot) {
    if (slot < 0) return "Partie neuve";
    return slot <= 0 ? std::string("Sauvegarde automatique") : "Partie " + std::to_string(slot);
}

}  // namespace core
