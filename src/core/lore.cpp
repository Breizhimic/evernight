#include "core/lore.h"

#include "core/dialogue.h"
#include "core/ini_file.h"
#include "world/noise.h"

#include <algorithm>
#include <raylib.h>

namespace core {

namespace {

// key1, key2... jusqu'au premier numéro absent.
std::vector<std::string> numbered(const IniFile& ini, const std::string& section, const std::string& key) {
    std::vector<std::string> out;
    for (int i = 1; ini.has(section, key + std::to_string(i)); ++i) out.push_back(ini.text(section, key + std::to_string(i), ""));
    return out;
}

}  // namespace

bool Lore::load(const std::string& path) {
    IniFile ini;
    if (!ini.load(path)) return false;
    *this = Lore{};
    groups = splitBars(ini.text("codex", "groups", "Monde | Royaumes | Fois"));
    start_ = splitWords(ini.text("codex", "start", ""));
    common = splitWords(ini.text("codex", "common", ""));
    rumorChance = ini.number("codex", "rumor_chance", rumorChance);
    for (const std::string& section : ini.sections("codex.")) {
        Entry e;
        e.id = section.substr(6);
        e.group = ini.text(section, "group", groups.empty() ? "" : groups.front());
        e.title = ini.text(section, "title", e.id);
        e.text = ini.text(section, "text", "");
        e.realm = ini.text(section, "realm", "");
        e.faith = ini.text(section, "faith", "");
        e.place = ini.text(section, "place", "");
        const std::vector<std::string> said = numbered(ini, section, "rumor");
        for (size_t i = 0; i < said.size(); ++i) e.rumors.emplace_back(said[i], ini.text(section, "rumor" + std::to_string(i + 1) + "_codex", ""));
        entries.push_back(std::move(e));
    }
    // Par groupe (dans l'ordre de [codex] groups), puis par titre.
    auto rank = [&](const Entry& e) {
        return static_cast<int>(std::find(groups.begin(), groups.end(), e.group) - groups.begin());
    };
    std::stable_sort(entries.begin(), entries.end(), [&](const Entry& a, const Entry& b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : a.title < b.title;
    });
    for (const std::string& section : ini.sections("book.")) {
        Book b;
        b.id = section.substr(5);
        b.title = ini.text(section, "title", b.id);
        b.pages = numbered(ini, section, "page");
        b.unlocks = splitWords(ini.text(section, "codex", ""));
        if (!b.pages.empty()) books.push_back(std::move(b));
    }
    graveTitle = ini.text("inscriptions", "grave_title", "Tombe");
    firstNames_ = splitBars(ini.text("inscriptions", "first_names", ""));
    lastNames_ = splitBars(ini.text("inscriptions", "last_names", ""));
    epitaphs_ = numbered(ini, "inscriptions", "epitaph");
    monumentTitle = ini.text("inscriptions", "monument_title", "Monument");
    monumentText = ini.text("inscriptions", "monument_text", "");
    monumentCodex = ini.text("inscriptions", "monument_codex", "");
    translatedAfter = ini.text("inscriptions", "translated_after", "");
    monumentTranslation = ini.text("inscriptions", "monument_translation", "");
    translationCodex = ini.text("inscriptions", "translation_codex", "");
    {
        int count = 0;
        int* codepoints = LoadCodepoints(ini.text("inscriptions", "runes", "").c_str(), &count);
        for (int i = 0; i < count; ++i) {
            int size = 0;
            const char* sign = CodepointToUTF8(codepoints[i], &size);
            runeSigns_.emplace_back(sign, static_cast<size_t>(size));
        }
        UnloadCodepoints(codepoints);
    }
    reset();
    TraceLog(LOG_INFO, "LORE: %d codex entries, %d books, %d epitaphs", static_cast<int>(entries.size()), static_cast<int>(books.size()),
             static_cast<int>(epitaphs_.size()));
    return true;
}

std::string Lore::epitaph(std::uint32_t seed) const {
    if (epitaphs_.empty() || firstNames_.empty() || lastNames_.empty()) return {};
    const auto pick = [&](const std::vector<std::string>& list, std::uint32_t salt) {
        return list[world::hash32(seed + salt) % list.size()];
    };
    // Mort entre l'an 1 et l'an 287 de l'Evernight.
    const int year = 1 + static_cast<int>(world::hash32(seed + 7U) % 287U);
    return Dialogue::fill(pick(epitaphs_, 3U), {{"prenom", pick(firstNames_, 1U)}, {"nom", pick(lastNames_, 2U)}, {"an", std::to_string(year)}});
}

std::string Lore::runes(std::uint32_t seed) const {
    // Trois lignes de mots de 2 à 6 signes.
    if (runeSigns_.empty()) return {};
    std::string out;
    std::uint32_t h = seed;
    for (int line = 0; line < 3; ++line) {
        if (line > 0) out += "   ";
        for (int word = 0; word < 4; ++word) {
            h = world::hash32(h + 17U);
            const int length = 2 + static_cast<int>(h % 5U);
            for (int i = 0; i < length; ++i) {
                h = world::hash32(h + 31U);
                out += runeSigns_[h % runeSigns_.size()];
            }
            out += ' ';
        }
    }
    return out;
}

int Lore::find(const std::string& id) const {
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

std::vector<int> Lore::about(const std::string& realm, const std::string& faith, const std::string& place) const {
    std::vector<int> out;
    for (size_t i = 0; i < entries.size(); ++i) {
        const Entry& e = entries[i];
        if ((!realm.empty() && e.realm == realm) || (!faith.empty() && e.faith == faith) || (!place.empty() && e.place == place)) {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

const Lore::Book* Lore::book(const std::string& id) const {
    for (const Book& b : books) {
        if (b.id == id) return &b;
    }
    return nullptr;
}

void Lore::reset() {
    known.assign(entries.size(), false);
    for (const std::string& id : start_) {
        if (const int i = find(id); i >= 0) known[static_cast<size_t>(i)] = true;
    }
}

bool Lore::learn(int entry) {
    if (entry < 0 || static_cast<size_t>(entry) >= known.size() || known[static_cast<size_t>(entry)]) return false;
    known[static_cast<size_t>(entry)] = true;
    return true;
}

int Lore::knownCount() const {
    return static_cast<int>(std::count(known.begin(), known.end(), true));
}

std::vector<std::string> Lore::knownIds() const {
    std::vector<std::string> out;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (known[i]) out.push_back(entries[i].id);
    }
    return out;
}

void Lore::setKnown(const std::vector<std::string>& ids) {
    reset();
    for (const std::string& id : ids) learn(find(id));
}

}  // namespace core
