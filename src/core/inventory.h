#pragma once

#include <array>
#include <string>
#include <vector>

namespace core {

// Objets et inventaire du personnage (données seules, sans affichage).
// Les objets sont décrits dans assets/data/items.ini.

enum class ItemCategory { Weapon, Armor, Consumable, Misc, Count };

// Où un objet se porte.
enum class Wear { None, Head, Neck, Cape, Chest, Hands, Ring, Legs, Feet, MainHand, OffHand, Quick };

// Cases d'équipement du personnage (Quick1..4 : raccourcis pour les objets
// à utiliser).
enum class Slot { Head, Cape, Chest, Hands, Legs, Feet, Neck, Ring1, Ring2, MainHand, OffHand, Quick1, Quick2, Quick3, Quick4, Count };

struct ItemDef {
    std::string id;
    std::string name;
    std::string text;                 // description
    ItemCategory category = ItemCategory::Misc;
    Wear wear = Wear::None;
    std::vector<std::string> icon;    // dessin en symboles, une chaîne par ligne
    unsigned char r = 200, g = 200, b = 200;   // couleur du dessin
    int rarity = 0;                   // 0 commun, 1 peu commun, 2 rare, 3 épique
    float weight = 0.1f;              // kg
    int value = 1;                    // pièces d'or
    int attack = 0, armor = 0, heal = 0;
    int mana = 0, stamina = 0;        // rendus quand on l'utilise
    bool cureVenom = false;           // arrête le venin (cure = venom)
    std::string useSound;             // son quand on l'utilise : drink, eat, herb (sound = ...)
    int stack = 1;                    // nombre max par case
    std::vector<std::string> look;    // maillages du personnage montrés quand porté (Knight_Helmet...)
    std::string model;                // tenu en main : modèle (assets/models/kaykit/items/<model>.gltf)
    bool quest = false;               // objet de quête : ne se vend pas
    std::string book;                 // livre : [book.<id>] de lore.ini (se lit depuis l'inventaire)
    // Forge (forge, forge1..3) : chaque niveau est un objet à part, « longsword_1 »,
    // fait au chargement d'après celui de base (dont il garde l'image et le modèle).
    std::string base;                 // id de l'objet de base (le sien s'il n'est pas renforcé)
    std::string forged;               // id du niveau suivant (vide : pas de suite)
    int forgeGold = 0;                // ce qu'il faut pour y passer : or, et objets (id, nombre)
    std::vector<std::pair<std::string, int>> forgeNeeds;
};

class ItemCatalog {
public:
    // Lit items.ini : [items] list = ids..., une section [item.<id>] par objet.
    bool load(const std::string& path);
    int find(const std::string& id) const;   // -1 si inconnu
    int size() const { return static_cast<int>(items_.size()); }
    const ItemDef& operator[](int index) const { return items_[static_cast<size_t>(index)]; }

    // Contenu de départ (section [start]).
    int startGold = 0;
    int capacity = 40;
    float maxWeight = 40.0f;
    std::vector<std::pair<int, int>> startBag;   // objet, nombre
    std::vector<int> startEquipped;              // objets portés au départ

    // Apparence (section [look]) : personnages KayKit dont le héros emprunte
    // des pièces ; pièces montrées quand une case est vide (torse nu...).
    std::vector<std::string> lookFiles;
    std::vector<std::pair<Slot, std::vector<std::string>>> bareLook;

    // Butin (section [loot]) : ce que laisse un ennemi d'une sorte
    // (skeleton, wolf, spider) : or (de min à max) et objets, chacun avec sa
    // chance et son nombre.
    struct Drop {
        std::string item;
        float chance = 1.0f;
        int count = 1;
    };
    struct LootTable {
        int goldMin = 0, goldMax = 0;
        std::vector<Drop> drops;
    };
    const LootTable* loot(const std::string& name) const;
    std::string herbItem;   // objet des touffes au bord de l'eau ([loot] herb)
    float chestCamps = 0.0f;   // part des camps de squelettes qui ont un coffre ([loot] chest_camps)

    // Marchands (section [merchant]) : ce que tous vendent (objet, nombre),
    // objets dont chacun tire `sometimesCount` (un de chaque), son or, et la
    // part de la valeur qu'il paie quand on lui vend. Marchands de métier
    // (sections [merchant.<sorte>], sortes dans [merchant] kinds) : forgeron,
    // aubergiste, prêtre, et les sortes d'étals ([merchant] stalls).
    struct MerchantStock {
        std::string kind;                    // sorte ("" : marchand de la ville)
        std::string title = "Marchand";      // titre (écran d'échange)
        std::string talk = "parler au marchand";   // invite (Interagir)
        std::vector<std::pair<std::string, int>> always;
        std::vector<std::string> sometimes;
        int sometimesCount = 0;
        int gold = 300;
        float sellRate = 0.5f;
    };
    MerchantStock merchant;
    std::vector<MerchantStock> trades;       // marchands de métier
    std::vector<std::string> stallKinds;     // sortes des étals (tirées par étal)
    // Stock de cette sorte (celui du marchand de la ville si elle manque).
    const MerchantStock& stockOf(const std::string& kind) const;

private:
    std::vector<ItemDef> items_;
    std::vector<std::pair<std::string, LootTable>> loot_;
};

struct ItemStack {
    int item = -1;
    int count = 0;
    bool empty() const { return item < 0 || count <= 0; }
};

struct CharacterStats {
    int attack = 0, armor = 0;
    float weight = 0.0f, maxWeight = 40.0f;
};

class Inventory {
public:
    static constexpr int kSlotCount = static_cast<int>(Slot::Count);

    // Sac vide de `capacity` cases, rien sur soi, puis le contenu de départ.
    void reset(const ItemCatalog& catalog);

    // Ajoute aux piles existantes, puis dans les cases libres. Renvoie le
    // nombre qui n'a pas trouvé de place.
    int add(const ItemCatalog& catalog, int item, int count);
    // Porter l'objet de la case `bagIndex` sur `slot` (échange avec ce qui y
    // était). Les objets à utiliser vont dans un raccourci (toute la pile).
    // Partout ici, deux piles du même objet se versent l'une dans l'autre au
    // lieu de s'échanger, tant qu'il y a de la place.
    bool equip(const ItemCatalog& catalog, int bagIndex, Slot slot);
    // Idem, sur la case qui lui convient (une pile du même objet à compléter,
    // sinon la première libre pour les anneaux et les raccourcis).
    bool equipAuto(const ItemCatalog& catalog, int bagIndex);
    // Remettre dans le sac (dans `bagIndex` si elle est libre, sinon les
    // piles du même objet, puis la première case libre).
    bool unequip(const ItemCatalog& catalog, Slot slot, int bagIndex = -1);
    // Déplacer d'une case d'équipement à une autre (anneaux, raccourcis).
    bool moveSlot(const ItemCatalog& catalog, Slot from, Slot to);
    void swapBag(const ItemCatalog& catalog, int a, int b);   // de a vers b
    // Utiliser l'objet d'un raccourci : en retire un ; renvoie l'objet
    // utilisé (-1 : case vide, ou objet qui ne s'utilise pas).
    int use(const ItemCatalog& catalog, Slot slot);
    int freeBagIndex() const;
    // Combien en porte-t-on (sac et équipement) ; en retirer jusqu'à `count`
    // (le sac d'abord), renvoie le nombre retiré.
    int countOf(int item) const;
    int take(int item, int count);
    // Peut-on prendre un objet de plus : Room (une case libre, ou une pile de
    // cet objet pas encore pleine) et Weight (le poids porté plus le sien ne
    // dépasse pas maxWeight). Ok : les deux.
    enum class Carry { Ok, NoRoom, TooHeavy };
    Carry canCarry(const ItemCatalog& catalog, int item) const;
    bool full(const ItemCatalog& catalog) const;   // plus aucune case libre, ou poids porté au maximum

    CharacterStats stats(const ItemCatalog& catalog) const;

    std::vector<ItemStack> bag;
    std::array<ItemStack, kSlotCount> slots{};
    int gold = 0;
    float maxWeight = 40.0f;
};

bool fits(Wear wear, Slot slot);
const char* slotName(Slot slot);
const char* categoryName(ItemCategory category);
const char* wearName(Wear wear);
const char* rarityName(int rarity);

}  // namespace core
