#include "core/quests.h"

#include "core/dialogue.h"
#include "core/ini_file.h"
#include "core/inventory.h"
#include "world/enemies.h"
#include "world/merchants.h"
#include "world/noise.h"
#include "world/places.h"
#include "world/villagers.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace core {

namespace {

constexpr const char* kTrades[] = {"forge", "chapel", "inn", "guard", "herbalist", "clothier", "grocer"};
constexpr std::pair<const char*, Quest::Kind> kKinds[] = {{"camp", Quest::Kind::Camp},
                                                          {"courier", Quest::Kind::Courier},
                                                          {"gather", Quest::Kind::Gather},
                                                          {"fetch", Quest::Kind::Fetch},
                                                          {"bounty", Quest::Kind::Bounty}};
constexpr std::pair<const char*, Trial> kTrials[] = {{"riddle", Trial::Riddle}, {"runner", Trial::Runner},   {"waking", Trial::Waking},
                                                     {"siege", Trial::Siege},   {"unquiet", Trial::Unquiet}, {"keeper", Trial::Keeper}};
constexpr std::pair<const char*, world::Site> kSites[] = {
    {"mine", world::Site::Mine}, {"graves", world::Site::Graves}, {"ruin", world::Site::Ruin}, {"cave", world::Site::Cave}};

// Graine d'un nom de lieu (FNV-1a) : la cible d'un objet à rapporter.
std::uint32_t nameSeed(const std::string& name) {
    std::uint32_t h = 2166136261U;
    for (const char c : name) h = (h ^ static_cast<unsigned char>(c)) * 16777619U;
    return h;
}

const char* kindName(Quest::Kind kind) {
    for (const auto& [name, k] : kKinds) {
        if (k == kind) return name;
    }
    return "camp";
}

const char* siteName(world::Site site) {
    for (const auto& [name, s] : kSites) {
        if (s == site) return name;
    }
    return "";
}

// « le forgeron », « au forgeron », « du forgeron » ; « l'aubergiste », « à
// l'aubergiste », « de l'aubergiste » (titres masculins, h muet).
struct Named {
    std::string le, au, du;
};
Named named(const std::string& title) {
    std::string t = title;
    if (!t.empty() && t[0] >= 'A' && t[0] <= 'Z') t[0] = static_cast<char>(t[0] - 'A' + 'a');
    // Majuscule accentuée (É, È, Ê... : 0xC3 0x80 à 0x9E en UTF-8) -> minuscule.
    if (t.size() >= 2 && static_cast<unsigned char>(t[0]) == 0xC3 && static_cast<unsigned char>(t[1]) >= 0x80 &&
        static_cast<unsigned char>(t[1]) <= 0x9E) {
        t[1] = static_cast<char>(static_cast<unsigned char>(t[1]) + 0x20);
    }
    const bool vowel = !t.empty() && (std::string("aeiouyh").find(t[0]) != std::string::npos || static_cast<unsigned char>(t[0]) == 0xC3);
    if (vowel) return {"l'" + t, "à l'" + t, "de l'" + t};
    return {"le " + t, "au " + t, "du " + t};
}

}  // namespace

bool QuestBook::load(const std::string& path) {
    IniFile ini;
    if (!ini.load(path)) return false;
    maxActive = std::max(static_cast<int>(ini.number("quests", "max_active", 6.0f)), 1);
    rest_ = std::max(ini.number("quests", "rest", rest_), 0.0f);
    none = ini.text("quests", "none", "");
    later = ini.text("quests", "later", none);
    busy = ini.text("quests", "busy", "");
    full = ini.text("quests", "full", "");
    hello = ini.text("quests", "hello", "");
    helloGuard = ini.text("quests", "hello_guard", "");
    noticeNew = ini.text("notice", "new", "Nouvelle quête");
    noticeReady = ini.text("notice", "ready", "Objectif rempli");
    noticeDone = ini.text("notice", "done", "Quête terminée");

    // Par métier : les sortes de quêtes ([quests] givers.<métier>), et ce
    // que chaque section en dit (camps, objets, lieux).
    givers_.clear();
    campGivers_.clear();
    gatherGivers_.clear();
    fetchGivers_.clear();
    for (const char* trade : kTrades) {
        std::vector<Quest::Kind> kinds;
        for (const std::string& w : splitWords(ini.text("quests", std::string("givers.") + trade, ""))) {
            for (const auto& [name, k] : kKinds) {
                if (w == name) kinds.push_back(k);
            }
        }
        if (!kinds.empty()) givers_.emplace_back(trade, kinds);
        std::vector<int> groups;
        for (const std::string& w : splitWords(ini.text("camp", trade, ""))) {
            for (int g = 0; g < world::kCampGroups; ++g) {
                if (w == world::kCampNames[g]) groups.push_back(g);
            }
        }
        if (!groups.empty()) campGivers_.emplace_back(trade, groups);
        if (const auto wants = splitWords(ini.text("gather", trade, "")); !wants.empty()) gatherGivers_.emplace_back(trade, wants);
        if (const auto sites = splitWords(ini.text("fetch", trade, "")); !sites.empty()) fetchGivers_.emplace_back(trade, sites);
    }

    campRange_ = ini.number("camp", "range", campRange_);
    const float campGoldBase = ini.number("camp", "gold_base", 20.0f);
    campGoldPerEnemy_ = static_cast<int>(ini.number("camp", "gold_per_enemy", static_cast<float>(campGoldPerEnemy_)));
    campItems_ = splitWords(ini.text("camp", "items", ""));
    for (int g = 0; g < world::kCampGroups; ++g) {
        campName_[g] = ini.text("camp", std::string("name.") + world::kCampNames[g], world::kCampNames[g]);
        campTitle_[g] = ini.text("camp", std::string("title.") + world::kCampNames[g], "Nettoyer le camp");
        campGold_[g] = static_cast<int>(ini.number("camp", std::string("gold_base.") + world::kCampNames[g], campGoldBase));
        campOffer_[g] = ini.text("camp", std::string("offer.") + world::kCampNames[g], "");
        bountyNames_[g] = splitBars(ini.text("bounty", std::string("names.") + world::kCampNames[g], ""));
        bountyCampOf_[g] = ini.text("bounty", std::string("camp_of.") + world::kCampNames[g], "");
    }
    campObjective_ = ini.text("camp", "objective", "");
    campReady_ = ini.text("camp", "ready", "");
    campRemind_ = ini.text("camp", "remind", "");
    campDone_ = ini.text("camp", "done", "");

    courierMin_ = ini.number("courier", "min", courierMin_);
    courierMax_ = ini.number("courier", "max", courierMax_);
    courierGoldBase_ = static_cast<int>(ini.number("courier", "gold_base", static_cast<float>(courierGoldBase_)));
    courierGoldPerKm_ = ini.number("courier", "gold_per_km", courierGoldPerKm_);
    courierItem = ini.text("courier", "item", courierItem);
    courierTitle_ = ini.text("courier", "title", "");
    courierOffer_ = ini.text("courier", "offer", "");
    courierObjective_ = ini.text("courier", "objective", "");
    courierDeliver_ = ini.text("courier", "deliver", "");

    gatherName_.clear();
    gatherTitle_.clear();
    gatherOffer_.clear();
    gatherWhere_.clear();
    gatherCount_.clear();
    gatherGold_.clear();
    for (const auto& [trade, wants] : gatherGivers_) {
        for (const std::string& w : wants) {
            gatherName_.emplace_back(w, ini.text("gather", "name." + w, w));
            gatherTitle_.emplace_back(w, ini.text("gather", "title." + w, "Récolte"));
            gatherOffer_.emplace_back(w, ini.text("gather", "offer." + w, ""));
            gatherWhere_.emplace_back(w, ini.text("gather", "where." + w, ""));
            float count[2] = {3.0f, 5.0f};
            ini.numbers("gather", "count." + w, count, 2);
            gatherCount_.emplace_back(w, std::pair<int, int>{std::max(static_cast<int>(count[0]), 1), std::max(static_cast<int>(count[1]), static_cast<int>(count[0]))});
            gatherGold_.emplace_back(w, static_cast<int>(ini.number("gather", "gold_per_item." + w, 5.0f)));
        }
    }
    gatherGoldBase_ = static_cast<int>(ini.number("gather", "gold_base", static_cast<float>(gatherGoldBase_)));
    gatherObjective_ = ini.text("gather", "objective", "");
    gatherReady_ = ini.text("gather", "ready", "");
    gatherRemind_ = ini.text("gather", "remind", "");
    gatherDone_ = ini.text("gather", "done", "");

    fetchItem_.clear();
    fetchObject_.clear();
    fetchTitle_.clear();
    fetchOffer_.clear();
    for (const auto& [site, kind] : kSites) {
        fetchItem_.emplace_back(site, ini.text("fetch", std::string("item.") + site, ""));
        fetchObject_.emplace_back(site, ini.text("fetch", std::string("object.") + site, "l'objet"));
        fetchTitle_.emplace_back(site, ini.text("fetch", std::string("title.") + site, "Objet perdu"));
        fetchOffer_.emplace_back(site, ini.text("fetch", std::string("offer.") + site, ""));
    }
    fetchRange_ = ini.number("fetch", "range", fetchRange_);
    fetchGoldBase_ = static_cast<int>(ini.number("fetch", "gold_base", static_cast<float>(fetchGoldBase_)));
    fetchGoldPerKm_ = ini.number("fetch", "gold_per_km", fetchGoldPerKm_);
    fetchObjective_ = ini.text("fetch", "objective", "");
    fetchReady_ = ini.text("fetch", "ready", "");
    fetchRemind_ = ini.text("fetch", "remind", "");
    fetchDone_ = ini.text("fetch", "done", "");

    bountyRange_ = ini.number("bounty", "range", bountyRange_);
    bountyHealth_ = std::max(ini.number("bounty", "health", bountyHealth_), 1.0f);
    bountyGoldBase_ = static_cast<int>(ini.number("bounty", "gold_base", static_cast<float>(bountyGoldBase_)));
    bountyItems_ = splitWords(ini.text("bounty", "items", ""));
    bountyTitle_ = ini.text("bounty", "title", "Prime");
    bountyOffer_ = ini.text("bounty", "offer", "");
    bountyObjective_ = ini.text("bounty", "objective", "");
    bountyReady_ = ini.text("bounty", "ready", "");
    bountyRemind_ = ini.text("bounty", "remind", "");
    bountyDone_ = ini.text("bounty", "done", "");
    return true;
}

const std::string& QuestBook::lookup(const Table& table, const std::string& key) const {
    static const std::string empty;
    for (const auto& [k, v] : table) {
        if (k == key) return v;
    }
    return empty;
}

bool QuestBook::gives(const std::string& trade) const {
    for (const auto& [t, kinds] : givers_) {
        if (t == trade) return true;
    }
    return false;
}

int QuestBook::questOf(std::uint32_t giver) const {
    for (size_t i = 0; i < active.size(); ++i) {
        if (active[i].giver == giver && active[i].chapter < 0) return static_cast<int>(i);
    }
    return -1;
}

int QuestBook::deliveryFor(std::uint32_t merchant) const {
    for (size_t i = 0; i < active.size(); ++i) {
        if (active[i].kind == Quest::Kind::Courier && active[i].target == merchant) return static_cast<int>(i);
    }
    return -1;
}

void QuestBook::rest(std::uint32_t giver, float now) {
    resting.erase(std::remove_if(resting.begin(), resting.end(), [&](const auto& r) { return r.first == giver || r.second <= now; }), resting.end());
    if (rest_ > 0.0f) resting.emplace_back(giver, now + rest_);
}

bool QuestBook::offer(const QuestGiver& g, const QuestWorld& w, float now, Quest& out, std::string& text) const {
    text = none;
    const std::vector<Quest::Kind>* kinds = nullptr;
    for (const auto& [t, list] : givers_) {
        if (t == g.trade) kinds = &list;
    }
    if (kinds == nullptr || kinds->empty()) return false;
    for (const auto& [giver, until] : resting) {
        if (giver == g.seed && until > now) {
            text = later;
            return false;
        }
    }
    if (static_cast<int>(active.size()) >= maxActive) {
        text = busy;
        return false;
    }
    const std::uint32_t h = world::hash32(g.seed ^ (static_cast<std::uint32_t>(finished) * 0x9e3779b9U) ^ 0x51edU);
    Quest q;
    q.byGuard = g.guard;
    q.giver = g.seed;
    q.giverTitle = g.title;
    q.giverTown = g.town;
    q.giverX = g.x;
    q.giverZ = g.z;
    // Une sorte tirée avec la graine ; si elle n'a rien à proposer (pas de
    // camp, de lieu ou de destinataire à portée), la suivante.
    const size_t n = kinds->size();
    for (size_t i = 0; i < n; ++i) {
        Quest candidate = q;
        bool ok = false;
        switch ((*kinds)[(h + i) % n]) {
            case Quest::Kind::Camp: ok = offerCamp(g, w, h, false, candidate, text); break;
            case Quest::Kind::Bounty: ok = offerCamp(g, w, h, true, candidate, text); break;
            case Quest::Kind::Courier: ok = offerCourier(g, w, h, candidate, text); break;
            case Quest::Kind::Gather: ok = offerGather(g, h, candidate, text); break;
            case Quest::Kind::Fetch: ok = offerFetch(g, w, h, candidate, text); break;
        }
        if (ok) {
            out = candidate;
            return true;
        }
    }
    text = none;
    return false;
}

bool QuestBook::offerCamp(const QuestGiver& g, const QuestWorld& w, std::uint32_t h, bool bounty, Quest& q, std::string& text) const {
    const std::vector<int>* groups = nullptr;
    for (const auto& [t, list] : campGivers_) {
        if (t == g.trade) groups = &list;
    }
    if (groups == nullptr || w.enemies == nullptr) return false;
    // Un des 3 camps les plus proches (de ses sortes, à portée, pas déjà visé).
    const float range = bounty ? bountyRange_ : campRange_;
    std::vector<std::pair<float, int>> near;
    const auto& camps = w.enemies->camps();
    for (size_t c = 0; c < camps.size(); ++c) {
        // (une prime vise un chef : il lui faut une bande, pas un ours seul)
        if (std::find(groups->begin(), groups->end(), camps[c].group) == groups->end() || w.enemies->campSize(static_cast<int>(c)) < (bounty ? 2 : 1)) continue;
        const float d = std::hypot(camps[c].x - g.x, camps[c].z - g.z);
        if (d > range) continue;
        bool taken = false;
        for (const Quest& a : active) taken = taken || ((a.kind == Quest::Kind::Camp || a.kind == Quest::Kind::Bounty) && a.target == camps[c].seed);
        if (!taken) near.emplace_back(d, static_cast<int>(c));
    }
    if (near.empty()) return false;
    std::sort(near.begin(), near.end());
    const int c = near[world::hash32(h + 1U) % std::min<size_t>(near.size(), 3)].second;
    const world::EnemyCamp& camp = camps[static_cast<size_t>(c)];
    q.kind = bounty ? Quest::Kind::Bounty : Quest::Kind::Camp;
    q.target = camp.seed;
    q.camp = c;
    q.group = std::clamp(camp.group, 0, world::kCampGroups - 1);
    q.total = bounty ? 1 : w.enemies->campSize(c);
    q.targetX = camp.x;
    q.targetZ = camp.z;
    q.gold = bounty ? bountyGoldBase_ : campGold_[q.group] + campGoldPerEnemy_ * q.total;
    const std::vector<std::string>& items = bounty ? bountyItems_ : campItems_;
    if (!items.empty()) {
        const std::string& item = items[world::hash32(h + 2U) % items.size()];
        if (item != "-") q.item = item;
    }
    text = Dialogue::fill(bounty ? bountyOffer_ : campOffer_[q.group], words(q));
    return true;
}

bool QuestBook::offerCourier(const QuestGiver& g, const QuestWorld& w, std::uint32_t h, Quest& q, std::string& text) const {
    if (w.merchants == nullptr) return false;
    // Pour un marchand d'une autre ville, à bonne distance, qui n'attend
    // pas déjà une lettre.
    std::vector<int> candidates;
    const auto& merchants = *w.merchants;
    for (size_t m = 0; m < merchants.size(); ++m) {
        const world::Merchant& r = merchants[m];
        const float d = std::hypot(r.x - g.x, r.z - g.z);
        if (r.walker >= 0 || r.place == g.town || d < courierMin_ || d > courierMax_ || deliveryFor(r.seed) >= 0) continue;
        candidates.push_back(static_cast<int>(m));
    }
    if (candidates.empty()) return false;
    const world::Merchant& r = merchants[static_cast<size_t>(candidates[world::hash32(h + 3U) % candidates.size()])];
    q.kind = Quest::Kind::Courier;
    q.target = r.seed;
    q.targetTitle = r.title;
    q.targetTown = r.place;
    q.targetX = r.x;
    q.targetZ = r.z;
    q.total = 1;
    q.gold = courierGoldBase_ + static_cast<int>(std::lround(courierGoldPerKm_ * std::hypot(r.x - g.x, r.z - g.z) / 1000.0f));
    text = Dialogue::fill(courierOffer_, words(q));
    return true;
}

bool QuestBook::offerGather(const QuestGiver& g, std::uint32_t h, Quest& q, std::string& text) const {
    for (const auto& [t, wants] : gatherGivers_) {
        if (t != g.trade || wants.empty()) continue;
        q.kind = Quest::Kind::Gather;
        q.want = wants[world::hash32(h + 4U) % wants.size()];
        std::pair<int, int> count{3, 5};
        for (const auto& [w, c] : gatherCount_) {
            if (w == q.want) count = c;
        }
        q.total = count.first + static_cast<int>(world::hash32(h + 5U) % static_cast<std::uint32_t>(count.second - count.first + 1));
        int perItem = 5;
        for (const auto& [w, gold] : gatherGold_) {
            if (w == q.want) perItem = gold;
        }
        q.gold = gatherGoldBase_ + perItem * q.total;
        q.targetX = g.x;
        q.targetZ = g.z;
        text = Dialogue::fill(lookup(gatherOffer_, q.want), words(q));
        return true;
    }
    return false;
}

bool QuestBook::offerFetch(const QuestGiver& g, const QuestWorld& w, std::uint32_t h, Quest& q, std::string& text) const {
    if (w.places == nullptr) return false;
    const std::vector<std::string>* sites = nullptr;
    for (const auto& [t, list] : fetchGivers_) {
        if (t == g.trade) sites = &list;
    }
    if (sites == nullptr) return false;
    // Un des 3 lieux les plus proches (de ses sortes, à portée, hors des
    // villes, pas déjà visé).
    std::vector<std::pair<float, int>> near;
    const auto& places = *w.places;
    for (size_t p = 0; p < places.size(); ++p) {
        const std::string site = siteName(world::siteOf(places[p].kind));
        if (site.empty() || std::find(sites->begin(), sites->end(), site) == sites->end() || lookup(fetchItem_, site).empty()) continue;
        const float d = std::hypot(places[p].x - g.x, places[p].z - g.z);
        if (d > fetchRange_ || world::nearTown(places, places[p].x, places[p].z, 0.0f)) continue;
        bool taken = false;
        // (ni le même objet qu'une autre quête : un seul médaillon remplirait les deux)
        for (const Quest& a : active) taken = taken || (a.kind == Quest::Kind::Fetch && (a.target == nameSeed(places[p].name) || a.want == lookup(fetchItem_, site)));
        if (!taken) near.emplace_back(d, static_cast<int>(p));
    }
    if (near.empty()) return false;
    std::sort(near.begin(), near.end());
    const world::Place& place = places[static_cast<size_t>(near[world::hash32(h + 6U) % std::min<size_t>(near.size(), 3)].second)];
    q.kind = Quest::Kind::Fetch;
    q.target = nameSeed(place.name);
    q.site = siteName(world::siteOf(place.kind));
    q.want = lookup(fetchItem_, q.site);
    q.targetTown = place.name;
    q.targetX = place.x;
    q.targetZ = place.z;
    q.total = 1;
    q.gold = fetchGoldBase_ + static_cast<int>(std::lround(fetchGoldPerKm_ * std::hypot(place.x - g.x, place.z - g.z) / 1000.0f));
    text = Dialogue::fill(lookup(fetchOffer_, q.site), words(q));
    return true;
}

bool QuestBook::resolve(Quest& q, const QuestWorld& w) const {
    bool giver = false;
    if (q.byGuard && w.villagers != nullptr && w.places != nullptr) {
        for (const world::Villager& v : *w.villagers) {
            if (v.seed != q.giver || v.role != world::VillagerRole::Guard || v.place < 0 || static_cast<size_t>(v.place) >= w.places->size()) continue;
            q.giverTitle = "Garde";
            q.giverTown = (*w.places)[static_cast<size_t>(v.place)].name;
            q.giverX = v.homeX;
            q.giverZ = v.homeZ;
            giver = true;
            break;
        }
    } else if (!q.byGuard && w.merchants != nullptr) {
        for (const world::Merchant& m : *w.merchants) {
            if (m.seed != q.giver) continue;
            q.giverTitle = m.title;
            q.giverTown = m.place;
            q.giverX = m.x;
            q.giverZ = m.z;
            giver = true;
            break;
        }
    }
    if (!giver) return false;
    switch (q.kind) {
        case Quest::Kind::Camp:
        case Quest::Kind::Bounty: {
            if (w.enemies == nullptr) return false;
            const auto& camps = w.enemies->camps();
            for (size_t c = 0; c < camps.size(); ++c) {
                if (camps[c].seed != q.target) continue;
                q.camp = static_cast<int>(c);
                q.group = std::clamp(camps[c].group, 0, world::kCampGroups - 1);
                q.targetX = camps[c].x;
                q.targetZ = camps[c].z;
                return true;
            }
            return false;
        }
        case Quest::Kind::Courier:
            if (w.merchants == nullptr) return false;
            for (const world::Merchant& m : *w.merchants) {
                if (m.seed != q.target) continue;
                q.targetTitle = m.title;
                q.targetTown = m.place;
                q.targetX = m.x;
                q.targetZ = m.z;
                return true;
            }
            return false;
        case Quest::Kind::Gather:
            q.targetX = q.giverX;
            q.targetZ = q.giverZ;
            return !q.want.empty();
        case Quest::Kind::Fetch: {
            if (w.places == nullptr || q.want.empty()) return false;
            // Une partie d'avant peut viser un lieu par son ancien nom : la
            // mine de Berton, et trois « Dungeon » (le plus proche, comme à l'offre).
            const world::Place* site = nullptr;
            float nearest = 1e9f;
            for (const world::Place& p : *w.places) {
                if (nameSeed(p.name) != q.target && !(p.name == "Berton" && q.target == nameSeed("Berton — silver mining town")) &&
                    !(p.kind == "dungeons" && q.target == nameSeed("Dungeon"))) continue;
                if (const float d = std::hypot(p.x - q.giverX, p.z - q.giverZ); d < nearest) {
                    nearest = d;
                    site = &p;
                }
            }
            if (site == nullptr) return false;
            q.site = siteName(world::siteOf(site->kind));
            q.targetTown = site->name;
            q.targetX = site->x;
            q.targetZ = site->z;
            return !q.site.empty();
        }
    }
    return false;
}

std::vector<int> QuestBook::onKill(int camp, bool chief) {
    std::vector<int> filled;
    for (size_t i = 0; i < active.size(); ++i) {
        Quest& q = active[i];
        if (q.camp != camp || q.ready()) continue;
        if (q.kind == Quest::Kind::Camp) ++q.progress;
        else if (q.kind == Quest::Kind::Bounty && chief) q.progress = q.total;
        else continue;
        if (q.ready()) filled.push_back(static_cast<int>(i));
    }
    return filled;
}

std::vector<int> QuestBook::onBag(const Inventory& inventory, const ItemCatalog& items) {
    std::vector<int> filled;
    for (size_t i = 0; i < active.size(); ++i) {
        Quest& q = active[i];
        if (q.kind != Quest::Kind::Gather && q.kind != Quest::Kind::Fetch) continue;
        const bool was = q.ready();
        q.progress = std::min(inventory.countOf(items.find(q.want)), q.total);
        if (!was && q.ready()) filled.push_back(static_cast<int>(i));
    }
    return filled;
}

std::vector<std::pair<std::string, std::string>> QuestBook::words(const Quest& q) const {
    const Named from = named(q.giverTitle), to = named(q.targetTitle);
    // Direction de la cible depuis le donneur (dans sa ville).
    const float dx = q.targetX - q.giverX, dz = q.targetZ - q.giverZ;
    std::string object;
    if (q.kind == Quest::Kind::Gather) object = lookup(gatherName_, q.want);
    else if (q.kind == Quest::Kind::Fetch) object = lookup(fetchObject_, q.site);
    return {{"donneur", from.le},
            {"du_donneur", from.du},
            {"au_donneur", from.au},
            {"ville", q.giverTown},
            {"camp", campName_[q.group]},
            {"camp_de", bountyCampOf_[q.group]},
            {"chef", q.kind == Quest::Kind::Bounty || trial(q) == Trial::Keeper ? chiefName(q) : std::string()},
            {"nombre", std::to_string(q.total)},
            {"fait", std::to_string(std::min(q.progress, q.total))},
            {"compte", std::to_string(std::max(q.count, 1))},   // la première vague va venir
            {"vagues", std::to_string(trialWaves(q).size())},
            {"objet", object},
            {"direction", Dialogue::direction(dx, dz)},
            {"distance", Dialogue::distance(std::hypot(dx, dz))},
            {"destinataire", to.le},
            {"au_destinataire", to.au},
            {"lieu", q.targetTown},
            {"or", std::to_string(q.gold)}};
}

std::string QuestBook::chiefName(const Quest& q) const {
    if (const Chapter* c = chapterOf(q)) return c->chief;
    const std::vector<std::string>& names = bountyNames_[std::clamp(q.group, 0, world::kCampGroups - 1)];
    if (names.empty()) return "le chef";
    return names[world::hash32(q.target ^ 0xc41efU) % names.size()];
}

std::string QuestBook::chiefMove(const Quest& q) const {
    const Chapter* c = chapterOf(q);
    return c != nullptr ? c->move : std::string();
}

int QuestBook::chiefHealth(const Quest& q, int base) const {
    if (const Chapter* c = chapterOf(q); c != nullptr && c->health > 0) return c->health;
    return static_cast<int>(std::lround(static_cast<float>(base) * bountyHealth_));
}

std::string QuestBook::title(const Quest& q) const {
    if (const Chapter* c = chapterOf(q)) return c->title;
    switch (q.kind) {
        case Quest::Kind::Camp: return campTitle_[q.group];
        case Quest::Kind::Courier: return Dialogue::fill(courierTitle_, words(q));
        case Quest::Kind::Gather: return lookup(gatherTitle_, q.want);
        case Quest::Kind::Fetch: return Dialogue::fill(lookup(fetchTitle_, q.site), words(q));
        case Quest::Kind::Bounty: return Dialogue::fill(bountyTitle_, words(q));
    }
    return {};
}

std::string QuestBook::objective(const Quest& q) const {
    const auto w = words(q);
    if (const Chapter* c = chapterOf(q)) {
        const std::string& now = q.ready() ? c->ready : q.stage == 1 ? c->trialObjective : q.stage == 2 ? c->trialDone : c->objective;
        return Dialogue::fill(now.empty() ? c->objective : now, w);
    }
    switch (q.kind) {
        case Quest::Kind::Camp: return Dialogue::fill(q.ready() ? campReady_ : campObjective_, w);
        case Quest::Kind::Courier: return Dialogue::fill(courierObjective_, w);
        case Quest::Kind::Gather: return Dialogue::fill(q.ready() ? gatherReady_ : gatherObjective_, w);
        case Quest::Kind::Fetch: return Dialogue::fill(q.ready() ? fetchReady_ : fetchObjective_, w);
        case Quest::Kind::Bounty: return Dialogue::fill(q.ready() ? bountyReady_ : bountyObjective_, w);
    }
    return {};
}

std::string QuestBook::remind(const Quest& q) const {
    const auto w = words(q);
    if (const Chapter* c = chapterOf(q)) return c->remind.empty() ? objective(q) : Dialogue::fill(c->remind, w);
    switch (q.kind) {
        case Quest::Kind::Camp: return Dialogue::fill(campRemind_, w);
        case Quest::Kind::Courier: return objective(q);
        case Quest::Kind::Gather: return Dialogue::fill(gatherRemind_, w);
        case Quest::Kind::Fetch: return Dialogue::fill(fetchRemind_, w);
        case Quest::Kind::Bounty: return Dialogue::fill(bountyRemind_, w);
    }
    return {};
}

std::string QuestBook::done(const Quest& q) const {
    const auto w = words(q);
    if (const Chapter* c = chapterOf(q)) return Dialogue::fill(c->done, w);
    switch (q.kind) {
        case Quest::Kind::Camp: return Dialogue::fill(campDone_, w);
        case Quest::Kind::Courier: return Dialogue::fill(courierDeliver_, w);
        case Quest::Kind::Gather: return Dialogue::fill(gatherDone_, w);
        case Quest::Kind::Fetch: return Dialogue::fill(fetchDone_, w);
        case Quest::Kind::Bounty: return Dialogue::fill(bountyDone_, w);
    }
    return {};
}

std::string QuestBook::where(const Quest& q) const {
    return q.kind == Quest::Kind::Gather && !q.ready() ? lookup(gatherWhere_, q.want) : std::string();
}

std::string QuestBook::reward(const Quest& q, const ItemCatalog& items) const {
    std::string out = q.gold > 0 ? std::to_string(q.gold) + " or" : std::string();   // le dernier chapitre ne donne rien
    if (const int id = items.find(q.item); !q.item.empty() && id >= 0) out += (out.empty() ? "" : " + ") + items[id].name;
    if (const std::string gain = gainText(q.chapter); !gain.empty()) out += (out.empty() ? "" : ", ") + gain;
    return out;
}

std::string QuestBook::encode(const Quest& q) {
    std::ostringstream out;
    out << kindName(q.kind) << ' ' << (q.byGuard ? 'g' : 'm') << ' ' << q.giver << ' ' << q.target << ' ' << q.progress << ' ' << q.total << ' '
        << q.gold << ' ' << (q.item.empty() ? std::string("-") : q.item) << ' ' << (q.want.empty() ? std::string("-") : q.want) << ' '
        << q.chapter << ' ' << (q.tracked ? 1 : 0);
    return out.str();
}

bool QuestBook::decode(const std::string& record, Quest& q) {
    std::istringstream in(record);
    std::string kind, by, item, want;
    unsigned long long giver = 0, target = 0;
    q = Quest{};
    if (!(in >> kind >> by >> giver >> target >> q.progress >> q.total >> q.gold >> item)) return false;
    if (!(in >> want)) want = "-";   // fiches de l'étape 1 : sans objet à rapporter
    int chapter = -1;
    if (in >> chapter) q.chapter = chapter;   // fiches d'avant l'histoire : sans chapitre
    if (int tracked = 0; in >> tracked) q.tracked = tracked != 0;   // fiches d'avant la quête suivie
    bool known = false;
    for (const auto& [name, k] : kKinds) {
        if (kind == name) {
            q.kind = k;
            known = true;
        }
    }
    if (!known) return false;
    q.byGuard = by == "g";
    q.giver = static_cast<std::uint32_t>(giver);
    q.target = static_cast<std::uint32_t>(target);
    q.total = std::max(q.total, 1);
    q.item = item == "-" ? std::string{} : item;
    q.want = want == "-" ? std::string{} : want;
    return true;
}

// --- Histoire ------------------------------------------------------------------

namespace {

// « chapel @ Bolceston » -> qui c'est : le premier marchand de ce métier de
// la ville, ou le premier de ses gardes.
bool whoIs(const std::string& spec, const QuestWorld& w, QuestGiver& g) {
    const size_t at = spec.find('@');
    if (at == std::string::npos) return false;
    auto trim = [](std::string t) {
        const size_t a = t.find_first_not_of(' '), b = t.find_last_not_of(' ');
        return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
    };
    const std::string trade = trim(spec.substr(0, at)), town = trim(spec.substr(at + 1));
    g = QuestGiver{};
    g.trade = trade;
    g.town = town;
    if (trade == "guard") {
        if (w.villagers == nullptr || w.places == nullptr) return false;
        for (const world::Villager& v : *w.villagers) {
            if (v.role != world::VillagerRole::Guard || v.place < 0 || static_cast<size_t>(v.place) >= w.places->size() ||
                (*w.places)[static_cast<size_t>(v.place)].name != town) {
                continue;
            }
            g.guard = true;
            g.seed = v.seed;
            g.title = "Garde";
            g.x = v.homeX;
            g.z = v.homeZ;
            return true;
        }
        return false;
    }
    if (w.merchants == nullptr) return false;
    for (const world::Merchant& m : *w.merchants) {
        if (m.place != town || m.kind != trade) continue;
        g.seed = m.seed;
        g.title = m.title;
        g.x = m.x;
        g.z = m.z;
        return true;
    }
    return false;
}

}  // namespace

bool QuestBook::loadStory(const std::string& path) {
    IniFile ini;
    chapters_.clear();
    greatBellAfter_ = handBellAfter_ = dawnAfter_ = -1;
    if (!ini.load(path)) return false;
    storyTitle = ini.text("story", "title", "");
    storyLabel = ini.text("story", "label", storyLabel);
    storyEnd = ini.text("story", "end", storyEnd);
    storyFinale = ini.text("story", "finale", "");
    storyOpening = ini.text("story", "opening", "");
    storyNext_ = ini.text("story", "next", "");
    const std::string greatBell = ini.text("story", "great_bell", "");
    const std::string handBell = ini.text("story", "hand_bell", "");
    const std::string dawn = ini.text("story", "dawn", "");
    for (const std::string& id : splitWords(ini.text("story", "chapters", ""))) {
        if (id == greatBell) greatBellAfter_ = static_cast<int>(chapters_.size());
        if (id == handBell) handBellAfter_ = static_cast<int>(chapters_.size());
        if (id == dawn) dawnAfter_ = static_cast<int>(chapters_.size());
        const std::string s = "chapter." + id;
        Chapter c;
        c.id = id;
        c.title = ini.text(s, "title", id);
        c.giver = ini.text(s, "giver", "");
        c.target = ini.text(s, "target", "");
        c.item = ini.text(s, "item", "");
        c.chief = ini.text(s, "chief", "le chef");
        const std::string foes = ini.text(s, "foes", "");
        for (int g = 0; g < world::kCampGroups; ++g) {
            if (foes == world::kCampNames[g]) c.foes = g;
        }
        c.reward = ini.text(s, "reward", "-");
        if (c.reward == "-") c.reward.clear();
        c.ring = ini.flag(s, "ring", false);
        c.move = ini.text(s, "move", "");
        c.health = static_cast<int>(ini.number(s, "health", 0.0f));
        bool known = false;
        const std::string kind = ini.text(s, "kind", "");
        for (const auto& [name, k] : kKinds) {
            if (kind == name && k != Quest::Kind::Gather) {
                c.kind = k;
                known = true;
            }
        }
        c.gold = static_cast<int>(ini.number(s, "gold", 0.0f));
        std::istringstream gain(ini.text(s, "gain", ""));
        int amount = 0;
        for (std::string what; gain >> what >> amount;) {
            if (what == "health") c.gain.health = amount;
            else if (what == "stamina") c.gain.stamina = amount;
            else if (what == "mana") c.gain.mana = amount;
            else if (what == "bell_mana") c.gain.bellMana = amount;
            else if (what == "bell_range") c.gain.bellRange = amount;
        }
        c.offer = ini.text(s, "offer", "");
        c.objective = ini.text(s, "objective", "");
        c.ready = ini.text(s, "ready", "");
        c.remind = ini.text(s, "remind", "");
        c.done = ini.text(s, "done", "");
        const std::string trial = ini.text(s, "trial", "");
        for (const auto& [name, t] : kTrials) {
            if (trial == name && c.kind == Quest::Kind::Fetch) c.trial = t;
        }
        for (const std::string& n : splitWords(ini.text(s, "waves", ""))) c.waves.push_back(std::clamp(std::atoi(n.c_str()), 0, 12));
        c.riddle = ini.text(s, "riddle", "");
        c.trialStart = ini.text(s, "trial_start", "");
        c.trialObjective = ini.text(s, "trial_objective", "");
        c.trialDone = ini.text(s, "trial_done", "");
        c.sceneStart = ini.text(s, "scene_start", "");
        c.sceneDone = ini.text(s, "scene_done", "");
        if (known && !c.giver.empty() && !c.target.empty()) chapters_.push_back(c);
    }
    return !chapters_.empty();
}

QuestBook::Gains QuestBook::gains() const {
    Gains sum;
    for (int i = 0; i < std::min(storyChapter, chapterCount()); ++i) {
        const Gains& g = chapters_[static_cast<size_t>(i)].gain;
        sum.health += g.health;
        sum.stamina += g.stamina;
        sum.mana += g.mana;
        sum.bellMana += g.bellMana;
        sum.bellRange += g.bellRange;
    }
    return sum;
}

std::string QuestBook::gainText(int chapter) const {
    if (chapter < 0 || chapter >= chapterCount()) return {};
    const Gains& g = chapters_[static_cast<size_t>(chapter)].gain;
    std::string out;
    const auto add = [&out](int amount, const std::string& text) {
        if (amount > 0) out += (out.empty() ? "" : ", ") + text;
    };
    add(g.health, "vie + " + std::to_string(g.health));
    add(g.stamina, "endurance + " + std::to_string(g.stamina));
    add(g.mana, "mana + " + std::to_string(g.mana));
    add(g.bellMana, "cloche à main : " + std::to_string(g.bellMana) + " de mana en moins");
    add(g.bellRange, "cloche à main : " + std::to_string(g.bellRange) + " m de portée en plus");
    return out;
}

std::string QuestBook::chapterScene(int chapter, bool done) const {
    if (chapter < 0 || chapter >= chapterCount()) return {};
    const Chapter& c = chapters_[static_cast<size_t>(chapter)];
    return done ? c.sceneDone : c.sceneStart;
}

const QuestBook::Chapter* QuestBook::chapterOf(const Quest& q) const {
    return q.chapter >= 0 && q.chapter < chapterCount() ? &chapters_[static_cast<size_t>(q.chapter)] : nullptr;
}

int QuestBook::storyActive() const {
    for (size_t i = 0; i < active.size(); ++i) {
        if (active[i].chapter >= 0) return static_cast<int>(i);
    }
    return -1;
}

Trial QuestBook::trial(const Quest& q) const {
    const Chapter* c = chapterOf(q);
    return c != nullptr ? c->trial : Trial::None;
}

std::vector<int> QuestBook::trialWaves(const Quest& q) const {
    const Chapter* c = chapterOf(q);
    return c != nullptr ? c->waves : std::vector<int>{};
}

std::string QuestBook::trialRiddle(const Quest& q) const {
    const Chapter* c = chapterOf(q);
    return c != nullptr ? c->riddle : std::string();
}

std::string QuestBook::trialStart(const Quest& q) const {
    const Chapter* c = chapterOf(q);
    return c != nullptr ? c->trialStart : std::string();
}

bool QuestBook::storyGiver(int chapter, const QuestWorld& w, QuestGiver& g) const {
    return chapter >= 0 && chapter < chapterCount() && whoIs(chapters_[static_cast<size_t>(chapter)].giver, w, g);
}

bool QuestBook::storyQuest(int chapter, const QuestWorld& w, Quest& q, std::string& offerText) const {
    QuestGiver g;
    if (!storyGiver(chapter, w, g)) return false;
    const Chapter& c = chapters_[static_cast<size_t>(chapter)];
    q = Quest{};
    q.chapter = chapter;
    q.kind = c.kind;
    q.byGuard = g.guard;
    q.giver = g.seed;
    q.giverTitle = g.title;
    q.giverTown = g.town;
    q.giverX = g.x;
    q.giverZ = g.z;
    q.gold = c.gold;
    q.item = c.reward;
    q.want = c.item;
    q.total = 1;
    if (c.kind == Quest::Kind::Courier) {
        QuestGiver to;
        if (!whoIs(c.target, w, to) || to.guard) return false;
        q.target = to.seed;
        q.targetTitle = to.title;
        q.targetTown = to.town;
        q.targetX = to.x;
        q.targetZ = to.z;
    } else {
        // Un lieu : le coffre y est posé, ou le camp le plus proche (300 m au plus) ; les deux si l'un des siens porte l'objet.
        const world::Place* place = w.places != nullptr ? world::findPlace(*w.places, c.target) : nullptr;
        if (place == nullptr) return false;
        q.targetTown = place->name;
        q.targetX = place->x;
        q.targetZ = place->z;
        const bool fetch = c.kind == Quest::Kind::Fetch;
        if (fetch) {
            q.target = nameSeed(place->name);
            q.site = siteName(world::siteOf(place->kind));
        }
        if (!fetch || c.trial == Trial::Runner || c.trial == Trial::Keeper) {
            if (w.enemies == nullptr) return false;
            int best = -1;
            float bestD = 300.0f;
            const auto& camps = w.enemies->camps();
            for (size_t i = 0; i < camps.size(); ++i) {
                const float d = std::hypot(camps[i].x - place->x, camps[i].z - place->z);
                if (d < bestD && w.enemies->campSize(static_cast<int>(i)) > 0 && (c.foes < 0 || camps[i].group == c.foes)) {
                    bestD = d;
                    best = static_cast<int>(i);
                }
            }
            if (best < 0) return false;
            const world::EnemyCamp& camp = camps[static_cast<size_t>(best)];
            if (!fetch) q.target = camp.seed;
            q.camp = best;
            q.group = std::clamp(camp.group, 0, world::kCampGroups - 1);
            q.targetX = camp.x;
            q.targetZ = camp.z;
            if (c.kind == Quest::Kind::Camp) q.total = w.enemies->campSize(best);
        }
    }
    offerText = Dialogue::fill(c.offer, words(q));
    return true;
}

std::string QuestBook::storyNext(const QuestGiver& g) const {
    const Named who = named(g.title);
    return Dialogue::fill(storyNext_, {{"donneur", who.le}, {"au_donneur", who.au}, {"du_donneur", who.du}, {"ville", g.town}});
}

bool QuestBook::chapterDone(const std::string& id) const {
    for (size_t i = 0; i < chapters_.size(); ++i) {
        if (chapters_[i].id == id) return storyChapter > static_cast<int>(i);
    }
    return false;
}

std::string QuestBook::chapterTitle(int chapter) const {
    return chapter >= 0 && chapter < chapterCount() ? chapters_[static_cast<size_t>(chapter)].title : std::string();
}

std::string QuestBook::chapterReward(int chapter, const ItemCatalog& items) const {
    if (chapter < 0 || chapter >= chapterCount()) return {};
    Quest q;
    q.gold = chapters_[static_cast<size_t>(chapter)].gold;
    q.item = chapters_[static_cast<size_t>(chapter)].reward;
    q.chapter = chapter;
    return reward(q, items);
}

}  // namespace core
