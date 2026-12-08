#pragma once

#include "core/audio.h"
#include "core/controls.h"
#include "core/inventory.h"
#include "world/merchants.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace core {

class InventoryScreen;

// Écran de commerce avec un marchand (Interagir près de lui), dans le style
// du menu et de l'inventaire. Le jeu est en pause. Deux listes côte à côte :
//   - à gauche, ce qu'il vend (prix : la valeur de l'objet) ;
//   - à droite, le sac du joueur (prix : la part `sellRate` de la valeur).
// Sous les listes, la fiche de l'objet choisi. Une ligne = une pile ; un
// achat ou une vente = un objet. Ce qu'on lui vend, il le revend.
// Souris : survol, clic pour choisir, double-clic ou clic droit pour acheter
// ou vendre, molette pour faire défiler. Clavier : haut / bas d'une ligne à
// l'autre, gauche / droite d'une liste à l'autre, Entrée pour acheter ou
// vendre, Échap ou Interagir pour fermer.
class TradeScreen {
public:
    enum class Command { None, Close, Changed };

    bool load(const std::string& fontPath);
    void unload();

    bool isOpen() const { return open_; }
    void open();
    void setAudio(Audio* audio) { audio_ = audio; }   // sons : pièces (achat, vente), refus
    void close() { open_ = false; }

    Command update(Inventory& inventory, const ItemCatalog& catalog, world::Merchant& merchant, float sellRate, const Controls& controls,
                   float dt);
    void draw(const Inventory& inventory, const ItemCatalog& catalog, const world::Merchant& merchant, float sellRate,
              const InventoryScreen& icons) const;

private:
    struct Row {
        int item = -1;
        int count = 0;
        int index = -1;   // marchand : ligne de son stock ; sac : case du sac
    };
    struct Layout {
        float k;
        Rectangle frame, lists[2], details;
        float row;
        int visible;   // lignes visibles par liste
    };

    Layout layout() const;
    std::vector<Row> rows(int side, const Inventory& inventory, const ItemCatalog& catalog, const world::Merchant& merchant) const;
    Rectangle rowRect(const Layout& l, int side, int row) const;   // row : ligne affichée (après défilement)
    static int price(const ItemDef& d, int side, float sellRate);
    bool act(Inventory& inventory, const ItemCatalog& catalog, world::Merchant& merchant, float sellRate, int side, int row);
    void keepVisible(int side, int count, const Layout& l);

    void text(const std::string& s, Vector2 at, float size, Color color) const;
    float measure(const std::string& s, float size) const;

    Audio* audio_ = nullptr;
    Font font_{};
    bool open_ = false;
    int side_ = 0;             // liste choisie (0 : marchand, 1 : sac)
    int focus_[2] = {0, 0};    // ligne choisie dans chaque liste
    int scroll_[2] = {0, 0};   // première ligne affichée
    int hoverSide_ = -1, hoverRow_ = -1;
    double lastClick_ = -1.0;
    int lastSide_ = -1, lastRow_ = -1;
    std::string note_;
    float noteTime_ = 0.0f;
};

}  // namespace core
