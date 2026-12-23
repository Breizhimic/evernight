#pragma once

#include "core/audio.h"
#include "core/controls.h"
#include "core/inventory.h"
#include "core/vitals.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace core {

// Écran d'inventaire (touche I, ou menu > Inventaire), en trois panneaux :
//   - le sac : onglets par catégorie, grille de cases, places et poids ;
//   - le personnage : cases d'équipement autour de lui, 4 raccourcis en
//     bas ; le personnage lui-même est dessiné par l'appelant, en symboles,
//     dans previewRect() ;
//   - la fiche : caractéristiques, puis l'objet survolé ou choisi.
// Souris : survol, clic pour choisir, double-clic ou clic droit pour porter
// ou retirer, glisser-déposer entre le sac et les cases ; glisser sur le
// personnage le fait tourner. Clavier : flèches (ou touches de
// déplacement) d'une case à l'autre, Entrée pour porter ou retirer, Suppr
// (ou glisser hors du cadre) pour jeter, Tab pour l'onglet suivant, Échap ou la touche d'inventaire pour fermer.
class InventoryScreen {
public:
    // Read : un livre à lire (readItem), l'écran se ferme. Drop : une pile
    // jetée (dropped), déjà retirée de l'inventaire.
    enum class Command { None, Close, Changed, Read, Drop };

    // Police DejaVu Sans Mono ; icônes des objets : <iconDir>/<id>.png (à
    // défaut, le dessin en symboles d'items.ini).
    bool load(const std::string& fontPath, const std::string& iconDir, const ItemCatalog& catalog);
    void unload();

    bool isOpen() const { return open_; }
    void open();
    void setAudio(Audio* audio) { audio_ = audio; }   // sons : porter, retirer, refus
    void close() { open_ = false; }
    int readItem() const { return read_; }
    const ItemStack& dropped() const { return dropped_; }

    Command update(Inventory& inventory, const ItemCatalog& catalog, const Controls& controls, float dt);
    void draw(const Inventory& inventory, const ItemCatalog& catalog, const Vitals& vitals,
              const std::string& bell) const;   // bell : cloche à main (coût, portée) ; vide : il ne l'a pas
    // Icône d'un objet dans r (image en pixel art, à défaut le dessin en
    // symboles) ; sert aussi aux raccourcis de l'interface de jeu.
    void drawIcon(int item, const ItemCatalog& catalog, Rectangle r, Color tint) const;

    Rectangle previewRect() const;   // zone du personnage (px)
    float previewYaw() const { return yaw_; }

private:
    enum class Kind { Bag, Slot, Tab };
    struct Hit {
        Kind kind;
        int index;        // case du sac (grille), case d'équipement, onglet
        Rectangle rect;
    };
    struct Layout {
        float k;                          // échelle (1 à 720 lignes)
        Rectangle frame, bag, center, info;
        float cell, slot;
        Rectangle grid;                   // grille du sac
    };

    Layout layout() const;
    std::vector<Hit> hits(const Layout& l) const;
    Rectangle slotRect(const Layout& l, Slot slot) const;
    int bagIndexAt(const Inventory& inventory, const ItemCatalog& catalog, int cell) const;   // case de grille -> case du sac
    const ItemStack* stackAt(const Inventory& inventory, const ItemCatalog& catalog, Kind kind, int index) const;
    bool activate(Inventory& inventory, const ItemCatalog& catalog, Kind kind, int index);
    bool drop(Inventory& inventory, const ItemCatalog& catalog, const Hit* target);
    bool throwAway(Inventory& inventory, const ItemCatalog& catalog, Kind kind, int index);   // toute la pile ; pas un objet de quête

    void text(const std::string& s, Vector2 at, float size, Color color) const;
    float measure(const std::string& s, float size) const;
    void drawItem(int item, const ItemCatalog& catalog, int count, Rectangle r, float k) const;
    void drawDetails(const Inventory& inventory, const ItemCatalog& catalog, const Layout& l, float y) const;

    // Son d'un objet qu'on porte ou retire : lame (arme), cuir et tissu (le reste).
    void equipSound(const ItemCatalog& catalog, int item) const {
        if (audio_ != nullptr && item >= 0) audio_->play(catalog[item].category == ItemCategory::Weapon ? Sfx::EquipWeapon : Sfx::EquipArmor, 0.6f);
    }
    void errorSound() const {
        if (audio_ != nullptr) audio_->play(Sfx::UiError, 0.45f);
    }

    Audio* audio_ = nullptr;
    Font font_{};
    std::vector<Texture2D> icons_;   // par objet (id 0 : pas d'image)
    bool open_ = false;
    int tab_ = 0;                 // 0 tout, puis ItemCategory + 1
    Kind focusKind_ = Kind::Bag;  // choix au clavier (ou dernier clic)
    int focusIndex_ = 0;
    int hoverIndex_ = -1;         // survol de la souris (dans les cases)
    Kind hoverKind_ = Kind::Bag;
    bool pressed_ = false, dragging_ = false, rotating_ = false;
    Kind dragKind_ = Kind::Bag;
    int dragIndex_ = -1;
    Vector2 pressAt_{};
    double lastClick_ = -1.0;
    Kind lastClickKind_ = Kind::Bag;
    int lastClickIndex_ = -1;
    float yaw_ = 0.0f;            // rotation du personnage (rad)
    float idleTime_ = 0.0f;       // s sans le tourner à la main (il tourne seul)
    std::string note_;
    float noteTime_ = 0.0f;
    ItemStack dropped_;           // pile jetée : Command::Drop
    int read_ = -1;               // livre choisi (id d'objet) : Command::Read
};

}  // namespace core
