#include "core/trade_screen.h"

#include "core/inventory_screen.h"

#include <algorithm>
#include <cmath>

namespace core {

namespace {

// Couleurs : celles du menu et de l'inventaire.
const Color kGold{200, 176, 120, 255};
const Color kTitle{240, 220, 170, 255};
const Color kText{214, 204, 184, 255};
const Color kDim{150, 140, 122, 255};
const Color kFaint{96, 90, 80, 255};
const Color kBad{220, 110, 90, 255};
const Color kNote{226, 196, 130, 255};

Color rarityColor(int rarity) {
    switch (rarity) {
        case 1: return Color{110, 170, 100, 255};
        case 2: return Color{96, 146, 214, 255};
        case 3: return Color{176, 110, 214, 255};
        default: return Color{92, 86, 76, 255};
    }
}


}  // namespace

bool TradeScreen::load(const std::string& fontPath) {
    unload();
    std::vector<int> codepoints;
    for (int c = 32; c < 127; ++c) codepoints.push_back(c);
    for (int c = 160; c < 256; ++c) codepoints.push_back(c);
    for (int c : {0x0152, 0x0153, 0x2013, 0x2014, 0x2019, 0x2026, 0x2190, 0x2191, 0x2192, 0x2193, 0x25B8, 0x25C6, 0x00D7}) codepoints.push_back(c);
    font_ = LoadFontEx(fontPath.c_str(), 48, codepoints.data(), static_cast<int>(codepoints.size()));
    if (font_.texture.id == 0) return false;
    GenTextureMipmaps(&font_.texture);
    SetTextureFilter(font_.texture, TEXTURE_FILTER_TRILINEAR);
    return true;
}

void TradeScreen::unload() {
    if (font_.texture.id != 0) UnloadFont(font_);
    font_ = Font{};
}

void TradeScreen::open() {
    open_ = true;
    side_ = 0;
    focus_[0] = focus_[1] = 0;
    scroll_[0] = scroll_[1] = 0;
    note_.clear();
    noteTime_ = 0.0f;
    lastClick_ = -1.0;
}

// --- Disposition --------------------------------------------------------------

TradeScreen::Layout TradeScreen::layout() const {
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    Layout l{};
    l.k = std::max(0.75f, sh / 720.0f);
    const float k = l.k;
    const float w = std::min(sw - 30.0f * k, 1060.0f * k), h = std::min(sh - 30.0f * k, 640.0f * k);
    l.frame = Rectangle{std::round(0.5f * (sw - w)), std::round(0.5f * (sh - h)), w, h};
    const float side = 14.0f * k, gap = 12.0f * k;
    const float top = l.frame.y + 56.0f * k, detailsH = 118.0f * k, bottom = l.frame.y + h - 34.0f * k;
    const float listW = 0.5f * (w - 2.0f * side - gap);
    const float listH = bottom - detailsH - gap - top;
    l.lists[0] = Rectangle{l.frame.x + side, top, listW, listH};
    l.lists[1] = Rectangle{l.lists[0].x + listW + gap, top, listW, listH};
    l.details = Rectangle{l.frame.x + side, top + listH + gap, w - 2.0f * side, detailsH};
    l.row = std::round(42.0f * k);
    l.visible = std::max(1, static_cast<int>((listH - 40.0f * k - 30.0f * k) / l.row));
    return l;
}

Rectangle TradeScreen::rowRect(const Layout& l, int side, int row) const {
    const Rectangle& r = l.lists[side];
    return Rectangle{r.x + 8.0f * l.k, r.y + 36.0f * l.k + static_cast<float>(row) * l.row, r.width - 16.0f * l.k, l.row - 3.0f * l.k};
}

std::vector<TradeScreen::Row> TradeScreen::rows(int side, const Inventory& inventory, const ItemCatalog& catalog,
                                                const world::Merchant& merchant) const {
    std::vector<Row> out;
    if (side == 0) {
        for (size_t i = 0; i < merchant.stock.size(); ++i) {
            const int item = catalog.find(merchant.stock[i].first);
            if (item >= 0 && merchant.stock[i].second > 0) out.push_back(Row{item, merchant.stock[i].second, static_cast<int>(i)});
        }
    } else {
        for (size_t i = 0; i < inventory.bag.size(); ++i) {
            const ItemStack& s = inventory.bag[i];
            if (!s.empty()) out.push_back(Row{s.item, s.count, static_cast<int>(i)});
        }
    }
    return out;
}

int TradeScreen::price(const ItemDef& d, int side, float sellRate) {
    // Il vend à la valeur ; il achète à une part de la valeur (au moins 1).
    if (side == 0) return std::max(d.value, 1);
    return std::max(static_cast<int>(std::floor(static_cast<float>(d.value) * sellRate)), 1);
}

void TradeScreen::keepVisible(int side, int count, const Layout& l) {
    focus_[side] = std::clamp(focus_[side], 0, std::max(count - 1, 0));
    if (focus_[side] < scroll_[side]) scroll_[side] = focus_[side];
    if (focus_[side] >= scroll_[side] + l.visible) scroll_[side] = focus_[side] - l.visible + 1;
    scroll_[side] = std::clamp(scroll_[side], 0, std::max(count - l.visible, 0));
}

// --- Actions ------------------------------------------------------------------

bool TradeScreen::act(Inventory& inventory, const ItemCatalog& catalog, world::Merchant& merchant, float sellRate, int side, int row) {
    const std::vector<Row> list = rows(side, inventory, catalog, merchant);
    if (row < 0 || static_cast<size_t>(row) >= list.size()) return false;
    const Row& r = list[static_cast<size_t>(row)];
    const ItemDef& d = catalog[r.item];
    const int cost = price(d, side, sellRate);
    // Message ; refus : un son d'erreur (un achat ou une vente : les pièces).
    auto say = [&](const std::string& s, bool refused = true) {
        note_ = s;
        noteTime_ = 2.5f;
        if (audio_ != nullptr) audio_->play(refused ? Sfx::UiError : Sfx::Coins, refused ? 0.45f : 0.7f);
    };
    if (side == 0) {
        // Acheter un objet.
        if (inventory.gold < cost) {
            say("Pas assez d'or pour " + d.name + ".");
            return false;
        }
        // Sac plein (plus de place, ou trop lourd) : pas d'achat.
        const Inventory::Carry carry = inventory.canCarry(catalog, r.item);
        if (carry == Inventory::Carry::TooHeavy) {
            say("Le sac est plein : " + d.name + " est trop lourd.");
            return false;
        }
        if (carry == Inventory::Carry::NoRoom || inventory.add(catalog, r.item, 1) > 0) {
            say("Le sac est plein : plus de place.");
            return false;
        }
        inventory.gold -= cost;
        merchant.gold += cost;
        merchant.traded = true;
        auto& entry = merchant.stock[static_cast<size_t>(r.index)];
        if (--entry.second <= 0) merchant.stock.erase(merchant.stock.begin() + r.index);
        say("Acheté : " + d.name + " (" + std::to_string(cost) + " or).", false);
        return true;
    }
    // Vendre un objet du sac.
    if (merchant.gold < cost) {
        say("Le marchand n'a plus assez d'or.");
        return false;
    }
    ItemStack& s = inventory.bag[static_cast<size_t>(r.index)];
    if (--s.count <= 0) s = ItemStack{};
    inventory.gold += cost;
    merchant.gold -= cost;
    merchant.traded = true;
    bool merged = false;
    for (auto& e : merchant.stock) {
        if (e.first == d.id) {
            ++e.second;
            merged = true;
            break;
        }
    }
    if (!merged) merchant.stock.emplace_back(d.id, 1);
    say("Vendu : " + d.name + " (" + std::to_string(cost) + " or).", false);
    return true;
}

TradeScreen::Command TradeScreen::update(Inventory& inventory, const ItemCatalog& catalog, world::Merchant& merchant, float sellRate,
                                         const Controls& controls, float dt) {
    if (!open_) return Command::None;
    noteTime_ = std::max(noteTime_ - dt, 0.0f);
    if (IsKeyPressed(KEY_ESCAPE) || controls.pressed(Action::Interact)) {
        open_ = false;
        return Command::Close;
    }
    const Layout l = layout();
    int counts[2] = {static_cast<int>(rows(0, inventory, catalog, merchant).size()), static_cast<int>(rows(1, inventory, catalog, merchant).size())};
    Command result = Command::None;

    // Clavier.
    auto hit = [](int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); };
    if (hit(KEY_UP) || controls.pressed(Action::Forward)) --focus_[side_];
    if (hit(KEY_DOWN) || controls.pressed(Action::Back)) ++focus_[side_];
    if (hit(KEY_LEFT) || controls.pressed(Action::Left)) side_ = 0;
    if (hit(KEY_RIGHT) || controls.pressed(Action::Right)) side_ = 1;
    if (IsKeyPressed(KEY_TAB)) side_ = 1 - side_;
    keepVisible(side_, counts[side_], l);
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT) && act(inventory, catalog, merchant, sellRate, side_, focus_[side_])) {
        result = Command::Changed;
    }

    // Souris : survol, molette, clic, double-clic ou clic droit.
    const Vector2 mouse = GetMousePosition();
    hoverSide_ = hoverRow_ = -1;
    for (int side = 0; side < 2; ++side) {
        if (!CheckCollisionPointRec(mouse, l.lists[side])) continue;
        const float wheel = GetMouseWheelMove();
        if (wheel != 0.0f) scroll_[side] = std::clamp(scroll_[side] - static_cast<int>(wheel), 0, std::max(counts[side] - l.visible, 0));
        for (int r = 0; r < l.visible; ++r) {
            const int row = scroll_[side] + r;
            if (row < counts[side] && CheckCollisionPointRec(mouse, rowRect(l, side, r))) {
                hoverSide_ = side;
                hoverRow_ = row;
            }
        }
    }
    if (hoverRow_ >= 0 && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) {
        side_ = hoverSide_;
        focus_[side_] = hoverRow_;
        const double now = GetTime();
        const bool twice = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && now - lastClick_ < 0.35 && lastSide_ == hoverSide_ && lastRow_ == hoverRow_;
        if (twice || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
            if (act(inventory, catalog, merchant, sellRate, hoverSide_, hoverRow_)) result = Command::Changed;
            lastClick_ = -1.0;
        } else {
            lastClick_ = now;
            lastSide_ = hoverSide_;
            lastRow_ = hoverRow_;
        }
    }
    // Après une vente ou un achat, les listes ont changé : garder un choix valable.
    counts[0] = static_cast<int>(rows(0, inventory, catalog, merchant).size());
    counts[1] = static_cast<int>(rows(1, inventory, catalog, merchant).size());
    for (int side = 0; side < 2; ++side) keepVisible(side, counts[side], l);
    return result;
}

// --- Dessin -------------------------------------------------------------------

void TradeScreen::text(const std::string& s, Vector2 at, float size, Color color) const {
    DrawTextEx(font_, s.c_str(), Vector2{std::round(at.x), std::round(at.y)}, size, 0.0f, color);
}

float TradeScreen::measure(const std::string& s, float size) const {
    return MeasureTextEx(font_, s.c_str(), size, 0.0f).x;
}

void TradeScreen::draw(const Inventory& inventory, const ItemCatalog& catalog, const world::Merchant& merchant, float sellRate,
                       const InventoryScreen& icons) const {
    if (!open_ || font_.texture.id == 0) return;
    const Layout l = layout();
    const float k = l.k;
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());

    // Voile, cadre à double trait, titre.
    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Color{3, 5, 8, 200});
    DrawRectangleRec(l.frame, Color{10, 12, 17, 246});
    DrawRectangleLinesEx(l.frame, std::max(1.0f, 2.0f * k), kGold);
    DrawRectangleLinesEx(Rectangle{l.frame.x + 6.0f * k, l.frame.y + 6.0f * k, l.frame.width - 12.0f * k, l.frame.height - 12.0f * k}, 1.0f,
                         Color{200, 176, 120, 60});
    const std::string title = "Marchand  ·  " + merchant.place;
    const float ts = 28.0f * k;
    text(title, Vector2{l.frame.x + 0.5f * (l.frame.width - measure(title, ts)), l.frame.y + 14.0f * k}, ts, kTitle);

    const char* const names[2] = {"À vendre", "Ton sac"};
    const std::string golds[2] = {"Or du marchand  " + std::to_string(merchant.gold), "Ton or  " + std::to_string(inventory.gold)};
    for (int side = 0; side < 2; ++side) {
        const Rectangle& r = l.lists[side];
        DrawRectangleRec(r, Color{16, 18, 25, 235});
        DrawRectangleLinesEx(r, 1.0f, side == side_ ? Color{200, 176, 120, 150} : Color{200, 176, 120, 70});
        text(names[side], Vector2{r.x + 14.0f * k, r.y + 8.0f * k}, 19.0f * k, kTitle);
        const float gs = 16.0f * k;
        text(golds[side], Vector2{r.x + r.width - 14.0f * k - measure(golds[side], gs), r.y + 10.0f * k}, gs, kGold);

        const std::vector<Row> list = rows(side, inventory, catalog, merchant);
        if (list.empty()) {
            text(side == 0 ? "Il n'a plus rien à vendre." : "Ton sac est vide.", Vector2{r.x + 14.0f * k, r.y + 44.0f * k}, 16.0f * k, kFaint);
        }
        for (int v = 0; v < l.visible; ++v) {
            const int row = scroll_[side] + v;
            if (row >= static_cast<int>(list.size())) break;
            const Row& e = list[static_cast<size_t>(row)];
            const ItemDef& d = catalog[e.item];
            const Rectangle rr = rowRect(l, side, v);
            const bool focus = side == side_ && row == focus_[side], hover = side == hoverSide_ && row == hoverRow_;
            DrawRectangleRec(rr, hover ? Color{34, 32, 30, 240} : (focus ? Color{28, 26, 22, 240} : Color{6, 8, 12, 200}));
            if (focus) DrawRectangleLinesEx(rr, std::max(1.0f, 2.0f * k), kGold);
            const Rectangle box{rr.x + 3.0f * k, rr.y + 2.0f * k, rr.height - 4.0f * k, rr.height - 4.0f * k};
            DrawRectangleLinesEx(box, 1.0f, rarityColor(d.rarity));
            icons.drawIcon(e.item, catalog, box, WHITE);
            const float ns = 17.0f * k;
            const std::string name = e.count > 1 ? d.name + "  ×" + std::to_string(e.count) : d.name;
            text(name, Vector2{box.x + box.width + 10.0f * k, rr.y + 0.5f * (rr.height - ns)}, ns, d.rarity == 0 ? kText : rarityColor(d.rarity));
            // Prix : rouge s'il ne peut pas être payé (par le joueur ou le
            // marchand), ou si le sac ne peut pas le prendre (place, poids).
            const int cost = price(d, side, sellRate);
            const bool payable = side == 0 ? inventory.gold >= cost && inventory.canCarry(catalog, e.item) == Inventory::Carry::Ok : merchant.gold >= cost;
            const std::string p = std::to_string(cost) + " or";
            text(p, Vector2{rr.x + rr.width - 10.0f * k - measure(p, ns), rr.y + 0.5f * (rr.height - ns)}, ns, payable ? kGold : kBad);
        }
        // Défilement : flèches quand il y a plus de lignes que de place.
        if (scroll_[side] > 0) text("↑", Vector2{r.x + r.width - 24.0f * k, r.y + 34.0f * k}, 16.0f * k, kDim);
        if (scroll_[side] + l.visible < static_cast<int>(list.size())) {
            text("↓", Vector2{r.x + r.width - 24.0f * k, r.y + r.height - 26.0f * k}, 16.0f * k, kDim);
        }
        const std::string foot = side == 0 ? "Prix : la valeur de l'objet" : "Il paie " + std::to_string(static_cast<int>(std::lround(sellRate * 100.0f))) + " % de la valeur";
        text(foot, Vector2{r.x + 14.0f * k, r.y + r.height - 24.0f * k}, 14.0f * k, kFaint);
    }

    // Fiche de l'objet survolé, sinon choisi.
    DrawRectangleRec(l.details, Color{16, 18, 25, 235});
    DrawRectangleLinesEx(l.details, 1.0f, Color{200, 176, 120, 70});
    const int showSide = hoverRow_ >= 0 ? hoverSide_ : side_;
    const int showRow = hoverRow_ >= 0 ? hoverRow_ : focus_[side_];
    const std::vector<Row> list = rows(showSide, inventory, catalog, merchant);
    const float x = l.details.x + 14.0f * k;
    if (showRow >= 0 && showRow < static_cast<int>(list.size())) {
        const ItemDef& d = catalog[list[static_cast<size_t>(showRow)].item];
        float y = l.details.y + 10.0f * k;
        text(d.name, Vector2{x, y}, 21.0f * k, d.rarity == 0 ? kTitle : rarityColor(d.rarity));
        std::string facts = std::string(categoryName(d.category)) + "  ·  " + rarityName(d.rarity);
        if (d.attack != 0) facts += "  ·  attaque " + std::to_string(d.attack);
        if (d.armor != 0) facts += "  ·  armure " + std::to_string(d.armor);
        if (d.heal != 0) facts += "  ·  vie +" + std::to_string(d.heal);
        if (d.mana != 0) facts += "  ·  mana +" + std::to_string(d.mana);
        if (d.stamina != 0) facts += "  ·  endurance +" + std::to_string(d.stamina);
        facts += "  ·  valeur " + std::to_string(d.value) + " or";
        text(facts, Vector2{x + measure(d.name, 21.0f * k) + 16.0f * k, y + 4.0f * k}, 15.0f * k, kDim);
        y += 32.0f * k;
        // Description, coupée à la largeur de la fiche (deux lignes au plus).
        const float s = 16.0f * k, width = l.details.width - 28.0f * k;
        std::string line, word;
        int lines = 0;
        for (size_t i = 0; i <= d.text.size() && lines < 2; ++i) {
            const char c = i < d.text.size() ? d.text[i] : ' ';
            if (c != ' ') {
                word += c;
                continue;
            }
            if (word.empty()) continue;
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (measure(candidate, s) > width && !line.empty()) {
                text(line, Vector2{x, y}, s, kDim);
                y += 21.0f * k;
                ++lines;
                line = word;
            } else {
                line = candidate;
            }
            word.clear();
        }
        if (!line.empty() && lines < 2) text(line, Vector2{x, y}, s, kDim);
        const std::string action = showSide == 0 ? "Entrée, double-clic, clic droit : acheter" : "Entrée, double-clic, clic droit : vendre";
        text(action, Vector2{l.details.x + l.details.width - 14.0f * k - measure(action, 15.0f * k), l.details.y + l.details.height - 24.0f * k},
             15.0f * k, kGold);
    } else {
        text("Survole un objet pour le voir.", Vector2{x, l.details.y + 12.0f * k}, 16.0f * k, kFaint);
    }

    // Message (achat, vente, refus), aide.
    if (noteTime_ > 0.0f && !note_.empty()) {
        const float s = 17.0f * k;
        const unsigned char a = static_cast<unsigned char>(255.0f * std::min(noteTime_ / 0.5f, 1.0f));
        text(note_, Vector2{l.details.x + 14.0f * k, l.details.y + l.details.height - 26.0f * k}, s, Color{kNote.r, kNote.g, kNote.b, a});
    }
    const std::string hint = "Clic : choisir  ·  double-clic, clic droit, Entrée : acheter / vendre  ·  molette : défiler  ·  Échap, E : fermer";
    const float hs = 14.0f * k;
    text(hint, Vector2{l.frame.x + 0.5f * (l.frame.width - measure(hint, hs)), l.frame.y + l.frame.height - 26.0f * k}, hs, kFaint);
}

}  // namespace core
