#include "core/inventory.h"

#include "core/ini_file.h"

#include <algorithm>
#include <cstdlib>

namespace core {

namespace {

bool isCount(const std::string& w) {
    return !w.empty() && std::all_of(w.begin(), w.end(), [](char c) { return c >= '0' && c <= '9'; });
}

ItemCategory parseCategory(const std::string& s) {
    if (s == "weapon") return ItemCategory::Weapon;
    if (s == "armor") return ItemCategory::Armor;
    if (s == "consumable") return ItemCategory::Consumable;
    return ItemCategory::Misc;
}

Wear parseWear(const std::string& s) {
    static const std::pair<const char*, Wear> kNames[] = {
        {"head", Wear::Head},   {"neck", Wear::Neck}, {"cape", Wear::Cape},          {"chest", Wear::Chest},
        {"hands", Wear::Hands}, {"ring", Wear::Ring}, {"legs", Wear::Legs},          {"feet", Wear::Feet},
        {"main_hand", Wear::MainHand}, {"off_hand", Wear::OffHand}, {"quick", Wear::Quick},
    };
    for (const auto& [name, wear] : kNames) {
        if (s == name) return wear;
    }
    return Wear::None;
}

}  // namespace

bool ItemCatalog::load(const std::string& path) {
    IniFile ini;
    if (!ini.load(path)) return false;
    items_.clear();
    std::vector<std::string> ids = splitWords(ini.text("items", "list", ""));
    for (const std::string& section : ini.sections("item.")) {   // oublié dans la liste : à la suite, jamais perdu
        if (std::find(ids.begin(), ids.end(), section.substr(5)) == ids.end()) ids.push_back(section.substr(5));
    }
    for (const std::string& id : ids) {
        const std::string s = "item." + id;
        ItemDef it;
        it.id = id;
        it.name = ini.text(s, "name", id);
        it.text = ini.text(s, "text", "");
        it.category = parseCategory(ini.text(s, "category", "misc"));
        it.wear = parseWear(ini.text(s, "wear", it.category == ItemCategory::Consumable ? "quick" : "none"));
        for (const char* key : {"icon1", "icon2", "icon3"}) {
            if (ini.has(s, key)) it.icon.push_back(ini.text(s, key, ""));
        }
        float rgb[3] = {200.0f, 200.0f, 200.0f};
        ini.numbers(s, "color", rgb, 3);
        it.r = static_cast<unsigned char>(std::clamp(rgb[0], 0.0f, 255.0f));
        it.g = static_cast<unsigned char>(std::clamp(rgb[1], 0.0f, 255.0f));
        it.b = static_cast<unsigned char>(std::clamp(rgb[2], 0.0f, 255.0f));
        it.rarity = std::clamp(static_cast<int>(ini.number(s, "rarity", 0.0f)), 0, 3);
        it.weight = std::max(ini.number(s, "weight", it.weight), 0.0f);
        it.value = std::max(static_cast<int>(ini.number(s, "value", 1.0f)), 0);
        it.attack = static_cast<int>(ini.number(s, "attack", 0.0f));
        it.armor = static_cast<int>(ini.number(s, "armor", 0.0f));
        it.heal = static_cast<int>(ini.number(s, "heal", 0.0f));
        it.mana = static_cast<int>(ini.number(s, "mana", 0.0f));
        it.stamina = static_cast<int>(ini.number(s, "stamina", 0.0f));
        it.stack = std::max(static_cast<int>(ini.number(s, "stack", 1.0f)), 1);
        it.cureVenom = ini.text(s, "cure", "") == "venom";
        it.useSound = ini.text(s, "sound", "");
        it.look = splitWords(ini.text(s, "look", ""));
        it.model = ini.text(s, "model", "");
        it.quest = ini.flag(s, "quest", false);
        it.book = ini.text(s, "book", "");
        it.base = id;
        // Forge : gain de chaque niveau (attaque d'une arme, armure du reste), et
        // forge<n> = « or id nombre id nombre... » pour y passer.
        float gain[3] = {0.0f, 0.0f, 0.0f};
        const int levels = ini.numbers(s, "forge", gain, 3);
        const ItemDef plain = it;
        for (int n = 1; n <= levels; ++n) {
            ItemDef next = plain;
            next.id = id + "_" + std::to_string(n);
            next.name = plain.name + " +" + std::to_string(n);
            next.rarity = std::max(plain.rarity, n);
            (plain.category == ItemCategory::Weapon ? next.attack : next.armor) += static_cast<int>(gain[n - 1]);
            const std::vector<std::string> price = splitWords(ini.text(s, "forge" + std::to_string(n), ""));
            it.forged = next.id;
            it.forgeGold = price.empty() ? 0 : std::max(std::atoi(price[0].c_str()), 0);
            for (size_t i = 1; i + 1 < price.size(); i += 2) it.forgeNeeds.emplace_back(price[i], std::max(std::atoi(price[i + 1].c_str()), 1));
            next.value = it.value + it.forgeGold;
            items_.push_back(std::move(it));
            it = std::move(next);
        }
        items_.push_back(std::move(it));
    }
    // Apparence : fichiers prêteurs de pièces, et pièces des cases vides.
    lookFiles = splitWords(ini.text("look", "files", ""));
    bareLook.clear();
    static const std::pair<const char*, Slot> kBare[] = {
        {"bare_head", Slot::Head}, {"bare_cape", Slot::Cape}, {"bare_chest", Slot::Chest},
        {"bare_hands", Slot::Hands}, {"bare_legs", Slot::Legs}, {"bare_feet", Slot::Feet},
    };
    for (const auto& [key, slot] : kBare) {
        std::vector<std::string> pieces = splitWords(ini.text("look", key, ""));
        if (!pieces.empty()) bareLook.emplace_back(slot, std::move(pieces));
    }
    // Butin : [loot] tables = noms ; <nom>_gold = min max ; <nom> = « id
    // chance [nombre] » répétés (nombre : un entier, sinon 1).
    loot_.clear();
    for (const std::string& name : splitWords(ini.text("loot", "tables", ""))) {
        LootTable t;
        float gold[2] = {0.0f, 0.0f};
        if (ini.numbers("loot", name + "_gold", gold, 2) == 2) {
            t.goldMin = std::max(static_cast<int>(gold[0]), 0);
            t.goldMax = std::max(static_cast<int>(gold[1]), t.goldMin);
        }
        const std::vector<std::string> w = splitWords(ini.text("loot", name, ""));
        for (size_t i = 0; i + 1 < w.size();) {
            Drop d;
            d.item = w[i];
            d.chance = std::clamp(static_cast<float>(std::atof(w[i + 1].c_str())), 0.0f, 1.0f);
            i += 2;
            if (i < w.size() && isCount(w[i])) d.count = std::max(std::atoi(w[i++].c_str()), 1);
            if (find(d.item) >= 0) t.drops.push_back(d);
        }
        loot_.emplace_back(name, std::move(t));
    }
    herbItem = ini.text("loot", "herb", "");
    chestCamps = std::clamp(ini.number("loot", "chest_camps", 0.0f), 0.0f, 1.0f);
    // Marchands : always = « id nombre » (nombre facultatif) ; sometimes = ids.
    auto readStock = [&](const std::string& section, const MerchantStock& base) {
        MerchantStock m = base;
        m.title = ini.text(section, "name", base.title);
        m.talk = ini.text(section, "talk", base.talk);
        m.always.clear();
        m.sometimes.clear();
        const std::vector<std::string> w = splitWords(ini.text(section, "always", ""));
        for (size_t i = 0; i < w.size();) {
            std::pair<std::string, int> e{w[i++], 1};
            if (i < w.size() && isCount(w[i])) e.second = std::max(std::atoi(w[i++].c_str()), 1);
            if (find(e.first) >= 0) m.always.push_back(e);
        }
        for (const std::string& id : splitWords(ini.text(section, "sometimes", ""))) {
            if (find(id) >= 0) m.sometimes.push_back(id);
        }
        m.sometimesCount = std::max(static_cast<int>(ini.number(section, "sometimes_count", 0.0f)), 0);
        m.gold = std::max(static_cast<int>(ini.number(section, "gold", static_cast<float>(base.gold))), 0);
        return m;
    };
    merchant = readStock("merchant", MerchantStock{});
    merchant.sellRate = std::clamp(ini.number("merchant", "sell_rate", 0.5f), 0.0f, 1.0f);
    trades.clear();
    for (const std::string& kind : splitWords(ini.text("merchant", "kinds", ""))) {
        trades.push_back(readStock("merchant." + kind, merchant));
        trades.back().kind = kind;
    }
    stallKinds.clear();
    for (const std::string& kind : splitWords(ini.text("merchant", "stalls", ""))) {
        if (&stockOf(kind) != &merchant) stallKinds.push_back(kind);
    }
    if (find(herbItem) < 0) herbItem.clear();
    // Départ : sac (« id nombre id nombre... », nombre facultatif), portés.
    startGold = std::max(static_cast<int>(ini.number("start", "gold", 0.0f)), 0);
    capacity = std::clamp(static_cast<int>(ini.number("start", "capacity", 40.0f)), 8, 200);
    maxWeight = std::max(ini.number("start", "max_weight", 40.0f), 1.0f);
    startBag.clear();
    for (const std::string& w : splitWords(ini.text("start", "bag", ""))) {
        if (isCount(w)) {
            if (!startBag.empty()) startBag.back().second = std::max(std::atoi(w.c_str()), 1);
            continue;
        }
        const int item = find(w);
        if (item >= 0) startBag.emplace_back(item, 1);
    }
    startEquipped.clear();
    for (const std::string& w : splitWords(ini.text("start", "equipped", ""))) {
        const int item = find(w);
        if (item >= 0) startEquipped.push_back(item);
    }
    return true;
}

const ItemCatalog::LootTable* ItemCatalog::loot(const std::string& name) const {
    for (const auto& [n, t] : loot_) {
        if (n == name) return &t;
    }
    return nullptr;
}

const ItemCatalog::MerchantStock& ItemCatalog::stockOf(const std::string& kind) const {
    for (const MerchantStock& m : trades) {
        if (m.kind == kind) return m;
    }
    return merchant;
}

int ItemCatalog::find(const std::string& id) const {
    for (size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

bool fits(Wear wear, Slot slot) {
    switch (slot) {
        case Slot::Head: return wear == Wear::Head;
        case Slot::Cape: return wear == Wear::Cape;
        case Slot::Chest: return wear == Wear::Chest;
        case Slot::Hands: return wear == Wear::Hands;
        case Slot::Legs: return wear == Wear::Legs;
        case Slot::Feet: return wear == Wear::Feet;
        case Slot::Neck: return wear == Wear::Neck;
        case Slot::Ring1:
        case Slot::Ring2: return wear == Wear::Ring;
        case Slot::MainHand: return wear == Wear::MainHand;
        case Slot::OffHand: return wear == Wear::OffHand;
        case Slot::Quick1:
        case Slot::Quick2:
        case Slot::Quick3:
        case Slot::Quick4: return wear == Wear::Quick;
        case Slot::Count: break;
    }
    return false;
}

void Inventory::reset(const ItemCatalog& catalog) {
    bag.assign(static_cast<size_t>(catalog.capacity), ItemStack{});
    slots.fill(ItemStack{});
    gold = catalog.startGold;
    maxWeight = catalog.maxWeight;
    for (const auto& [item, count] : catalog.startBag) add(catalog, item, count);
    for (int item : catalog.startEquipped) {
        // Déjà dans le sac (pile d'objets à utiliser) : toute la pile va en
        // raccourci ; sinon un exemplaire.
        int at = -1;
        for (size_t i = 0; i < bag.size() && at < 0; ++i) {
            if (bag[i].item == item) at = static_cast<int>(i);
        }
        const bool created = at < 0;
        if (created) {
            at = freeBagIndex();
            if (at < 0) break;
            bag[static_cast<size_t>(at)] = ItemStack{item, 1};
        }
        if (!equipAuto(catalog, at) && created) bag[static_cast<size_t>(at)] = ItemStack{};
    }
}

int Inventory::countOf(int item) const {
    int n = 0;
    for (const ItemStack& s : bag) n += s.item == item && !s.empty() ? s.count : 0;
    for (const ItemStack& s : slots) n += s.item == item && !s.empty() ? s.count : 0;
    return item < 0 ? 0 : n;
}

int Inventory::take(int item, int count) {
    int taken = 0;
    auto from = [&](ItemStack& s) {
        if (item < 0 || s.item != item || s.empty() || taken >= count) return;
        const int n = std::min(s.count, count - taken);
        s.count -= n;
        taken += n;
        if (s.count <= 0) s = ItemStack{};
    };
    for (ItemStack& s : bag) from(s);
    for (ItemStack& s : slots) from(s);
    return taken;
}

int Inventory::add(const ItemCatalog& catalog, int item, int count) {
    if (item < 0 || item >= catalog.size()) return count;
    const int stack = catalog[item].stack;
    for (ItemStack& s : bag) {
        if (count <= 0) break;
        if (s.item == item && s.count < stack) {
            const int n = std::min(count, stack - s.count);
            s.count += n;
            count -= n;
        }
    }
    for (ItemStack& s : bag) {
        if (count <= 0) break;
        if (s.empty()) {
            const int n = std::min(count, stack);
            s = ItemStack{item, n};
            count -= n;
        }
    }
    return count;
}

Inventory::Carry Inventory::canCarry(const ItemCatalog& catalog, int item) const {
    if (item < 0 || item >= catalog.size()) return Carry::NoRoom;
    if (catalog[item].weight > 0.0f && stats(catalog).weight + catalog[item].weight > maxWeight + 1e-3f) return Carry::TooHeavy;
    if (freeBagIndex() >= 0) return Carry::Ok;
    for (const ItemStack& s : bag) {
        if (s.item == item && s.count < std::max(catalog[item].stack, 1)) return Carry::Ok;
    }
    return Carry::NoRoom;
}

bool Inventory::full(const ItemCatalog& catalog) const {
    return freeBagIndex() < 0 || stats(catalog).weight >= maxWeight - 1e-3f;
}

int Inventory::freeBagIndex() const {
    for (size_t i = 0; i < bag.size(); ++i) {
        if (bag[i].empty()) return static_cast<int>(i);
    }
    return -1;
}

namespace {

// Verse `from` dans une pile du même objet, tant qu'il y a de la place ; false : rien n'a bougé.
bool pour(const ItemCatalog& catalog, ItemStack& from, ItemStack& to) {
    if (&from == &to || from.empty() || to.empty() || from.item != to.item) return false;
    const int n = std::min(from.count, catalog[to.item].stack - to.count);
    if (n <= 0) return false;
    to.count += n;
    from.count -= n;
    if (from.count <= 0) from = ItemStack{};
    return true;
}

}  // namespace

bool Inventory::equip(const ItemCatalog& catalog, int bagIndex, Slot slot) {
    if (bagIndex < 0 || static_cast<size_t>(bagIndex) >= bag.size() || slot == Slot::Count) return false;
    ItemStack& from = bag[static_cast<size_t>(bagIndex)];
    if (from.empty() || !fits(catalog[from.item].wear, slot)) return false;
    // Échange : ce qui était porté prend la place dans le sac.
    ItemStack& worn = slots[static_cast<size_t>(slot)];
    if (!pour(catalog, from, worn)) std::swap(from, worn);
    return true;
}

bool Inventory::equipAuto(const ItemCatalog& catalog, int bagIndex) {
    if (bagIndex < 0 || static_cast<size_t>(bagIndex) >= bag.size() || bag[static_cast<size_t>(bagIndex)].empty()) return false;
    const Wear wear = catalog[bag[static_cast<size_t>(bagIndex)].item].wear;
    for (ItemStack& s : slots) {
        if (pour(catalog, bag[static_cast<size_t>(bagIndex)], s)) return true;
    }
    Slot first = Slot::Count;
    for (int s = 0; s < kSlotCount; ++s) {
        const Slot slot = static_cast<Slot>(s);
        if (!fits(wear, slot)) continue;
        if (first == Slot::Count) first = slot;
        if (slots[static_cast<size_t>(s)].empty()) return equip(catalog, bagIndex, slot);   // une case libre qui convient
    }
    return first != Slot::Count && equip(catalog, bagIndex, first);
}

bool Inventory::unequip(const ItemCatalog& catalog, Slot slot, int bagIndex) {
    if (slot == Slot::Count) return false;
    ItemStack& from = slots[static_cast<size_t>(slot)];
    if (from.empty()) return false;
    int at = bagIndex >= 0 && static_cast<size_t>(bagIndex) < bag.size() ? bagIndex : -1;
    if (at >= 0 && pour(catalog, from, bag[static_cast<size_t>(at)])) return true;
    if (at < 0 || !bag[static_cast<size_t>(at)].empty()) {
        bool poured = false;
        for (ItemStack& s : bag) poured = pour(catalog, from, s) || poured;
        if (from.empty()) return true;
        at = freeBagIndex();
        if (at < 0) return poured;   // sac plein : le reste ne bouge pas
    }
    std::swap(from, bag[static_cast<size_t>(at)]);
    return true;
}

bool Inventory::moveSlot(const ItemCatalog& catalog, Slot from, Slot to) {
    if (from == to || from == Slot::Count || to == Slot::Count) return false;
    ItemStack& a = slots[static_cast<size_t>(from)];
    ItemStack& b = slots[static_cast<size_t>(to)];
    if (a.empty() || !fits(catalog[a.item].wear, to)) return false;
    if (!b.empty() && !fits(catalog[b.item].wear, from)) return false;
    if (!pour(catalog, a, b)) std::swap(a, b);
    return true;
}

int Inventory::use(const ItemCatalog& catalog, Slot slot) {
    if (slot < Slot::Quick1 || slot >= Slot::Count) return -1;
    ItemStack& s = slots[static_cast<size_t>(slot)];
    if (s.empty()) return -1;
    const ItemDef& d = catalog[s.item];
    if (d.category != ItemCategory::Consumable) return -1;
    const int item = s.item;
    if (--s.count <= 0) s = ItemStack{};
    return item;
}

void Inventory::swapBag(const ItemCatalog& catalog, int a, int b) {
    if (a < 0 || b < 0 || static_cast<size_t>(a) >= bag.size() || static_cast<size_t>(b) >= bag.size()) return;
    ItemStack& from = bag[static_cast<size_t>(a)];
    ItemStack& to = bag[static_cast<size_t>(b)];
    if (!pour(catalog, from, to)) std::swap(from, to);
}

CharacterStats Inventory::stats(const ItemCatalog& catalog) const {
    CharacterStats st;
    st.attack = 2;   // à mains nues
    st.maxWeight = maxWeight;
    for (int s = 0; s < kSlotCount; ++s) {
        const ItemStack& it = slots[static_cast<size_t>(s)];
        if (it.empty()) continue;
        const ItemDef& d = catalog[it.item];
        st.weight += d.weight * static_cast<float>(it.count);
        const Slot slot = static_cast<Slot>(s);
        if (slot >= Slot::Quick1) continue;   // raccourcis : portés, pas équipés
        st.attack += d.attack;
        st.armor += d.armor;
    }
    for (const ItemStack& it : bag) {
        if (!it.empty()) st.weight += catalog[it.item].weight * static_cast<float>(it.count);
    }
    return st;
}

const char* slotName(Slot slot) {
    switch (slot) {
        case Slot::Head: return "Tête";
        case Slot::Cape: return "Cape";
        case Slot::Chest: return "Torse";
        case Slot::Hands: return "Mains";
        case Slot::Legs: return "Jambes";
        case Slot::Feet: return "Pieds";
        case Slot::Neck: return "Cou";
        case Slot::Ring1:
        case Slot::Ring2: return "Anneau";
        case Slot::MainHand: return "Main droite";
        case Slot::OffHand: return "Main gauche";
        case Slot::Quick1: return "1";
        case Slot::Quick2: return "2";
        case Slot::Quick3: return "3";
        case Slot::Quick4: return "4";
        case Slot::Count: break;
    }
    return "";
}

const char* categoryName(ItemCategory category) {
    switch (category) {
        case ItemCategory::Weapon: return "Arme";
        case ItemCategory::Armor: return "Armure";
        case ItemCategory::Consumable: return "À utiliser";
        case ItemCategory::Misc: return "Divers";
        case ItemCategory::Count: break;
    }
    return "";
}

const char* wearName(Wear wear) {
    switch (wear) {
        case Wear::Head: return "tête";
        case Wear::Neck: return "cou";
        case Wear::Cape: return "dos";
        case Wear::Chest: return "torse";
        case Wear::Hands: return "mains";
        case Wear::Ring: return "doigt";
        case Wear::Legs: return "jambes";
        case Wear::Feet: return "pieds";
        case Wear::MainHand: return "main droite";
        case Wear::OffHand: return "main gauche";
        case Wear::Quick: return "raccourci";
        case Wear::None: break;
    }
    return "";
}

const char* rarityName(int rarity) {
    switch (rarity) {
        case 1: return "peu commun";
        case 2: return "rare";
        case 3: return "épique";
        default: return "commun";
    }
}

}  // namespace core
