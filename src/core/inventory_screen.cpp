#include "core/inventory_screen.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace core {

namespace {

// Couleurs : celles du menu (or pâli sur fond de nuit).
const Color kGold{200, 176, 120, 255};
const Color kTitle{240, 220, 170, 255};
const Color kText{214, 204, 184, 255};
const Color kDim{150, 140, 122, 255};
const Color kFaint{96, 90, 80, 255};
const Color kGood{130, 200, 120, 255};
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

const char* const kTabs[] = {"Tout", "Armes", "Armures", "À utiliser", "Divers"};
constexpr int kTabCount = 5;
constexpr int kColumns = 8, kRows = 5;

// Cases d'équipement : colonne de gauche, colonne de droite (rang), raccourcis.
struct SlotPlace {
    Slot slot;
    int column;   // 0 gauche, 1 droite, 2 raccourcis
    int row;
};
constexpr SlotPlace kPlaces[] = {
    {Slot::Head, 0, 0},     {Slot::Cape, 0, 1},  {Slot::Chest, 0, 2}, {Slot::Hands, 0, 3},   {Slot::Legs, 0, 4},
    {Slot::Feet, 0, 5},     {Slot::Neck, 1, 0},  {Slot::Ring1, 1, 1}, {Slot::Ring2, 1, 2},   {Slot::MainHand, 1, 3},
    {Slot::OffHand, 1, 4},  {Slot::Quick1, 2, 0}, {Slot::Quick2, 2, 1}, {Slot::Quick3, 2, 2}, {Slot::Quick4, 2, 3},
};

// Case vide : silhouette sombre d'un objet qui s'y porte (rappelle à quoi elle sert).
const char* ghostItem(Slot slot) {
    switch (slot) {
        case Slot::Head: return "helmet";
        case Slot::Cape: return "cape";
        case Slot::Chest: return "mail";
        case Slot::Hands: return "gloves";
        case Slot::Feet: return "boots";
        case Slot::Neck: return "amulet";
        case Slot::Ring1:
        case Slot::Ring2: return "ring";
        case Slot::MainHand: return "longsword";
        case Slot::OffHand: return "shield";
        default: return nullptr;
    }
}
std::string format(const char* fmt, double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), fmt, v);
    std::string s = buf;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

}  // namespace

bool InventoryScreen::load(const std::string& fontPath, const std::string& iconDir, const ItemCatalog& catalog) {
    // Icônes : pixel art, agrandi sans lissage (pixels nets).
    unload();
    icons_.assign(static_cast<size_t>(catalog.size()), Texture2D{});
    for (int i = 0; i < catalog.size(); ++i) {
        const std::string path = iconDir + "/" + catalog[i].id + ".png";
        if (!FileExists(path.c_str())) continue;
        icons_[static_cast<size_t>(i)] = LoadTexture(path.c_str());
        SetTextureFilter(icons_[static_cast<size_t>(i)], TEXTURE_FILTER_POINT);
    }
    std::vector<int> codepoints;
    for (int c = 32; c < 127; ++c) codepoints.push_back(c);
    for (int c = 160; c < 256; ++c) codepoints.push_back(c);
    for (int c : {0x0152, 0x0153, 0x2013, 0x2014, 0x2019, 0x2026, 0x2190, 0x2191, 0x2192, 0x2193, 0x25B8, 0x25C6, 0x00D7}) {
        codepoints.push_back(c);
    }
    // Symboles des dessins d'objets sans image.
    auto addText = [&](const std::string& s) {
        int count = 0;
        int* cps = LoadCodepoints(s.c_str(), &count);
        for (int i = 0; i < count; ++i) {
            if (std::find(codepoints.begin(), codepoints.end(), cps[i]) == codepoints.end()) codepoints.push_back(cps[i]);
        }
        UnloadCodepoints(cps);
    };
    for (int i = 0; i < catalog.size(); ++i) {
        for (const std::string& line : catalog[i].icon) addText(line);
    }
    font_ = LoadFontEx(fontPath.c_str(), 48, codepoints.data(), static_cast<int>(codepoints.size()));
    if (font_.texture.id == 0) return false;
    GenTextureMipmaps(&font_.texture);
    SetTextureFilter(font_.texture, TEXTURE_FILTER_TRILINEAR);
    return true;
}

void InventoryScreen::unload() {
    if (font_.texture.id != 0) UnloadFont(font_);
    font_ = Font{};
    for (Texture2D& t : icons_) {
        if (t.id != 0) UnloadTexture(t);
    }
    icons_.clear();
}

void InventoryScreen::open() {
    open_ = true;
    focusKind_ = Kind::Bag;
    focusIndex_ = 0;
    pressed_ = dragging_ = rotating_ = false;
    note_.clear();
}

// --- Disposition --------------------------------------------------------------

InventoryScreen::Layout InventoryScreen::layout() const {
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    Layout l{};
    l.k = std::max(0.75f, sh / 720.0f);
    const float k = l.k;
    const float w = std::min(sw - 30.0f * k, 1220.0f * k), h = std::min(sh - 30.0f * k, 640.0f * k);
    l.frame = Rectangle{std::round(0.5f * (sw - w)), std::round(0.5f * (sh - h)), w, h};
    const float top = l.frame.y + 50.0f * k, bottom = l.frame.y + h - 36.0f * k;
    const float gap = 12.0f * k, side = 14.0f * k;
    const float avail = w - 2.0f * side - 2.0f * gap;
    const float bagW = avail * 0.40f, centerW = avail * 0.30f, infoW = avail - bagW - centerW;
    l.bag = Rectangle{l.frame.x + side, top, bagW, bottom - top};
    l.center = Rectangle{l.bag.x + bagW + gap, top, centerW, bottom - top};
    l.info = Rectangle{l.center.x + centerW + gap, top, infoW, bottom - top};
    // Sac : titre, onglets, grille, pied.
    const float gridTop = l.bag.y + 72.0f * k, gridBottom = l.bag.y + l.bag.height - 34.0f * k;
    l.cell = std::floor(std::min((l.bag.width - 24.0f * k) / kColumns, (gridBottom - gridTop) / kRows));
    l.grid = Rectangle{std::round(l.bag.x + 0.5f * (l.bag.width - kColumns * l.cell)), gridTop, kColumns * l.cell, kRows * l.cell};
    // Équipement : 6 rangs + les raccourcis, chacun avec son nom dessous.
    l.slot = std::floor(std::min(58.0f * k, (l.center.height - 70.0f * k) / 7.0f - 18.0f * k));
    return l;
}

Rectangle InventoryScreen::slotRect(const Layout& l, Slot slot) const {
    const float k = l.k, s = l.slot, step = s + 18.0f * k;
    const float y0 = l.center.y + 36.0f * k;
    for (const SlotPlace& p : kPlaces) {
        if (p.slot != slot) continue;
        if (p.column == 0) return Rectangle{l.center.x + 14.0f * k, y0 + p.row * step, s, s};
        if (p.column == 1) return Rectangle{l.center.x + l.center.width - 14.0f * k - s, y0 + p.row * step, s, s};
        const float gap = 10.0f * k, width = 4.0f * s + 3.0f * gap;
        return Rectangle{std::round(l.center.x + 0.5f * (l.center.width - width)) + p.row * (s + gap), y0 + 6.0f * step + 24.0f * k, s, s};
    }
    return Rectangle{};
}

Rectangle InventoryScreen::previewRect() const {
    const Layout l = layout();
    const float k = l.k;
    const Rectangle a = slotRect(l, Slot::Head), b = slotRect(l, Slot::Neck), q = slotRect(l, Slot::Quick1);
    const float x0 = a.x + a.width + 10.0f * k, x1 = b.x - 10.0f * k;
    return Rectangle{x0, a.y, x1 - x0, q.y - a.y - 22.0f * k};
}

std::vector<InventoryScreen::Hit> InventoryScreen::hits(const Layout& l) const {
    std::vector<Hit> out;
    const float k = l.k;
    const float tabW = (l.bag.width - 24.0f * k) / kTabCount;
    for (int t = 0; t < kTabCount; ++t) {
        out.push_back({Kind::Tab, t, Rectangle{l.bag.x + 12.0f * k + t * tabW, l.bag.y + 36.0f * k, tabW - 4.0f * k, 28.0f * k}});
    }
    for (int c = 0; c < kColumns * kRows; ++c) {
        const float x = l.grid.x + static_cast<float>(c % kColumns) * l.cell, y = l.grid.y + static_cast<float>(c / kColumns) * l.cell;
        out.push_back({Kind::Bag, c, Rectangle{x + 2.0f, y + 2.0f, l.cell - 4.0f, l.cell - 4.0f}});
    }
    for (const SlotPlace& p : kPlaces) out.push_back({Kind::Slot, static_cast<int>(p.slot), slotRect(l, p.slot)});
    return out;
}

int InventoryScreen::bagIndexAt(const Inventory& inventory, const ItemCatalog& catalog, int cell) const {
    if (cell < 0) return -1;
    if (tab_ == 0) return static_cast<size_t>(cell) < inventory.bag.size() ? cell : -1;
    // Onglet : les cases du sac de cette catégorie, dans l'ordre.
    int n = 0;
    for (size_t i = 0; i < inventory.bag.size(); ++i) {
        const ItemStack& s = inventory.bag[i];
        if (s.empty() || static_cast<int>(catalog[s.item].category) != tab_ - 1) continue;
        if (n++ == cell) return static_cast<int>(i);
    }
    return -1;
}

const ItemStack* InventoryScreen::stackAt(const Inventory& inventory, const ItemCatalog& catalog, Kind kind, int index) const {
    if (kind == Kind::Bag) {
        const int i = bagIndexAt(inventory, catalog, index);
        if (i < 0 || inventory.bag[static_cast<size_t>(i)].empty()) return nullptr;
        return &inventory.bag[static_cast<size_t>(i)];
    }
    if (kind == Kind::Slot && index >= 0 && index < Inventory::kSlotCount) {
        const ItemStack& s = inventory.slots[static_cast<size_t>(index)];
        return s.empty() ? nullptr : &s;
    }
    return nullptr;
}

// --- Actions ------------------------------------------------------------------

bool InventoryScreen::activate(Inventory& inventory, const ItemCatalog& catalog, Kind kind, int index) {
    if (kind == Kind::Tab) {
        tab_ = index;
        return false;
    }
    if (kind == Kind::Bag) {
        const int i = bagIndexAt(inventory, catalog, index);
        if (i < 0 || inventory.bag[static_cast<size_t>(i)].empty()) return false;
        const int item = inventory.bag[static_cast<size_t>(i)].item;
        const ItemDef& d = catalog[item];
        if (d.wear == Wear::None) {
            note_ = d.name + " : ne se porte pas.";
            noteTime_ = 2.5f;
            errorSound();
            return false;
        }
        if (!inventory.equipAuto(catalog, i)) return false;
        equipSound(catalog, item);
        return true;
    }
    if (kind == Kind::Slot) {
        const int item = inventory.slots[static_cast<size_t>(index)].item;
        if (inventory.slots[static_cast<size_t>(index)].empty()) return false;
        if (inventory.unequip(static_cast<Slot>(index))) {
            equipSound(catalog, item);
            return true;
        }
        note_ = "Le sac est plein.";
        noteTime_ = 2.5f;
        errorSound();
    }
    return false;
}

bool InventoryScreen::drop(Inventory& inventory, const ItemCatalog& catalog, const Hit* target) {
    if (target == nullptr || target->kind == Kind::Tab) return false;
    if (dragKind_ == Kind::Bag) {
        const int from = bagIndexAt(inventory, catalog, dragIndex_);
        if (from < 0) return false;
        if (target->kind == Kind::Slot) {
            const int item = inventory.bag[static_cast<size_t>(from)].item;
            if (inventory.equip(catalog, from, static_cast<Slot>(target->index))) {
                equipSound(catalog, item);
                return true;
            }
            note_ = catalog[item].name + " : ne se porte pas là.";
            noteTime_ = 2.5f;
            errorSound();
            return false;
        }
        const int to = bagIndexAt(inventory, catalog, target->index);
        if (to < 0 || to == from) return false;
        inventory.swapBag(from, to);
        return false;
    }
    if (dragKind_ == Kind::Slot) {
        const Slot from = static_cast<Slot>(dragIndex_);
        const int item = inventory.slots[static_cast<size_t>(from)].item;
        if (target->kind == Kind::Slot) return inventory.moveSlot(catalog, from, static_cast<Slot>(target->index));
        if (inventory.unequip(from, bagIndexAt(inventory, catalog, target->index))) {
            equipSound(catalog, item);
            return true;
        }
        note_ = "Le sac est plein.";
        noteTime_ = 2.5f;
        errorSound();
    }
    return false;
}

InventoryScreen::Command InventoryScreen::update(Inventory& inventory, const ItemCatalog& catalog, const Controls& controls, float dt) {
    if (!open_) return Command::None;
    noteTime_ = std::max(noteTime_ - dt, 0.0f);
    if (IsKeyPressed(KEY_ESCAPE) || controls.pressed(Action::Inventory)) {
        open_ = false;
        return Command::Close;
    }
    const Layout l = layout();
    const std::vector<Hit> hs = hits(l);
    const Vector2 mouse = GetMousePosition();
    const Hit* hover = nullptr;
    for (const Hit& h : hs) {
        if (CheckCollisionPointRec(mouse, h.rect)) hover = &h;
    }
    hoverIndex_ = hover != nullptr ? hover->index : -1;
    hoverKind_ = hover != nullptr ? hover->kind : Kind::Bag;
    Command result = Command::None;

    // Clavier : d'une case à la plus proche dans la direction demandée.
    auto hit = [](int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); };
    Vector2 dir{0.0f, 0.0f};
    if (hit(KEY_UP) || controls.pressed(Action::Forward)) dir = Vector2{0.0f, -1.0f};
    if (hit(KEY_DOWN) || controls.pressed(Action::Back)) dir = Vector2{0.0f, 1.0f};
    if (hit(KEY_LEFT) || controls.pressed(Action::Left)) dir = Vector2{-1.0f, 0.0f};
    if (hit(KEY_RIGHT) || controls.pressed(Action::Right)) dir = Vector2{1.0f, 0.0f};
    if (dir.x != 0.0f || dir.y != 0.0f) {
        const Hit* current = nullptr;
        for (const Hit& h : hs) {
            if (h.kind == focusKind_ && h.index == focusIndex_) current = &h;
        }
        if (current == nullptr) current = &hs[kTabCount];
        const Vector2 p{current->rect.x + 0.5f * current->rect.width, current->rect.y + 0.5f * current->rect.height};
        float best = 1e9f;
        for (const Hit& h : hs) {
            if (&h == current || h.kind == Kind::Tab) continue;
            const Vector2 c{h.rect.x + 0.5f * h.rect.width, h.rect.y + 0.5f * h.rect.height};
            const Vector2 d = Vector2Subtract(c, p);
            const float along = d.x * dir.x + d.y * dir.y, across = std::fabs(d.x * dir.y - d.y * dir.x);
            if (along <= 1.0f) continue;
            const float score = along + 2.5f * across;
            if (score < best) {
                best = score;
                focusKind_ = h.kind;
                focusIndex_ = h.index;
            }
        }
    }
    if (IsKeyPressed(KEY_TAB)) tab_ = (tab_ + 1) % kTabCount;
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT)) {
        if (activate(inventory, catalog, focusKind_, focusIndex_)) result = Command::Changed;
    }

    // Souris.
    const Rectangle preview = previewRect();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (hover != nullptr && hover->kind == Kind::Tab) {
            tab_ = hover->index;
        } else if (hover != nullptr) {
            const double now = GetTime();
            const bool twice = now - lastClick_ < 0.35 && lastClickKind_ == hover->kind && lastClickIndex_ == hover->index;
            focusKind_ = hover->kind;
            focusIndex_ = hover->index;
            if (twice) {
                if (activate(inventory, catalog, hover->kind, hover->index)) result = Command::Changed;
                lastClick_ = -1.0;
            } else {
                lastClick_ = now;
                lastClickKind_ = hover->kind;
                lastClickIndex_ = hover->index;
                pressed_ = stackAt(inventory, catalog, hover->kind, hover->index) != nullptr;
                pressAt_ = mouse;
                dragKind_ = hover->kind;
                dragIndex_ = hover->index;
            }
        } else if (CheckCollisionPointRec(mouse, preview)) {
            rotating_ = true;
        }
    }
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        if (pressed_ && !dragging_ && Vector2Distance(mouse, pressAt_) > 6.0f) dragging_ = true;
        if (rotating_) {
            yaw_ += GetMouseDelta().x * 0.012f;
            idleTime_ = 0.0f;
        }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        if (dragging_ && drop(inventory, catalog, hover)) result = Command::Changed;
        pressed_ = dragging_ = rotating_ = false;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && hover != nullptr && hover->kind != Kind::Tab) {
        focusKind_ = hover->kind;
        focusIndex_ = hover->index;
        if (activate(inventory, catalog, hover->kind, hover->index)) result = Command::Changed;
    }
    // Le personnage tourne seul, doucement, quand on ne le tourne pas.
    idleTime_ += dt;
    if (!rotating_ && idleTime_ > 2.0f) yaw_ += 0.35f * dt;
    return result;
}

// --- Dessin -------------------------------------------------------------------

void InventoryScreen::text(const std::string& s, Vector2 at, float size, Color color) const {
    DrawTextEx(font_, s.c_str(), Vector2{std::round(at.x), std::round(at.y)}, size, 0.0f, color);
}

float InventoryScreen::measure(const std::string& s, float size) const {
    return MeasureTextEx(font_, s.c_str(), size, 0.0f).x;
}

void InventoryScreen::drawIcon(int item, const ItemCatalog& catalog, Rectangle r, Color tint) const {
    if (item < 0 || item >= catalog.size()) return;
    if (static_cast<size_t>(item) < icons_.size() && icons_[static_cast<size_t>(item)].id != 0) {
        // Image : agrandie d'un nombre entier de fois (pixels nets), centrée.
        const Texture2D& t = icons_[static_cast<size_t>(item)];
        const float scale = std::max(1.0f, std::floor(0.9f * r.height / static_cast<float>(t.height)));
        const float w = static_cast<float>(t.width) * scale, h = static_cast<float>(t.height) * scale;
        DrawTexturePro(t, Rectangle{0.0f, 0.0f, static_cast<float>(t.width), static_cast<float>(t.height)},
                       Rectangle{std::round(r.x + 0.5f * (r.width - w)), std::round(r.y + 0.5f * (r.height - h)), w, h}, Vector2{}, 0.0f, tint);
        return;
    }
    // À défaut : le dessin en symboles d'items.ini.
    const ItemDef& def = catalog[item];
    const float alpha = static_cast<float>(tint.a) / 255.0f;
    if (def.icon.empty()) return;
    const float size = r.height * (def.icon.size() > 2 ? 0.27f : 0.32f);
    const float line = size * 0.9f;
    const float total = line * static_cast<float>(def.icon.size());
    float y = r.y + 0.5f * (r.height - total) - 0.04f * r.height;
    const Color c{def.r, def.g, def.b, static_cast<unsigned char>(255.0f * alpha)};
    for (const std::string& row : def.icon) {
        text(row, Vector2{r.x + 0.5f * (r.width - measure(row, size)), y}, size, c);
        y += line;
    }
}

void InventoryScreen::drawItem(int item, const ItemCatalog& catalog, int count, Rectangle r, float k) const {
    drawIcon(item, catalog, r, WHITE);
    if (count > 1) {
        const std::string n = std::to_string(count);
        const float s = 14.0f * k;
        text(n, Vector2{r.x + r.width - measure(n, s) - 4.0f * k, r.y + r.height - s - 2.0f * k}, s, kText);
    }
}

void InventoryScreen::drawDetails(const Inventory& inventory, const ItemCatalog& catalog, const Layout& l, float y) const {
    const float k = l.k, x = l.info.x + 14.0f * k, width = l.info.width - 28.0f * k;
    // Objet montré : celui sous la souris, sinon celui choisi.
    Kind kind = hoverIndex_ >= 0 ? hoverKind_ : focusKind_;
    int index = hoverIndex_ >= 0 ? hoverIndex_ : focusIndex_;
    if (dragging_) {
        kind = dragKind_;
        index = dragIndex_;
    }
    const ItemStack* stack = stackAt(inventory, catalog, kind, index);
    if (stack == nullptr) {
        text("Survole un objet pour le voir.", Vector2{x, y}, 16.0f * k, kFaint);
        return;
    }
    const ItemDef& d = catalog[stack->item];
    const Color rc = d.rarity == 0 ? kTitle : rarityColor(d.rarity);
    text(d.name, Vector2{x, y}, 22.0f * k, rc);
    y += 28.0f * k;
    std::string kindLine = std::string(categoryName(d.category)) + "  ·  " + rarityName(d.rarity);
    if (d.wear != Wear::None && d.wear != Wear::Quick) kindLine += std::string("  ·  ") + wearName(d.wear);
    text(kindLine, Vector2{x, y}, 15.0f * k, kDim);
    y += 26.0f * k;

    // Comparaison avec ce qui est porté au même endroit (objet du sac).
    const ItemStack* worn = nullptr;
    if (kind == Kind::Bag && d.wear != Wear::None && d.wear != Wear::Quick) {
        for (int s = 0; s < Inventory::kSlotCount && worn == nullptr; ++s) {
            if (fits(d.wear, static_cast<Slot>(s)) && !inventory.slots[static_cast<size_t>(s)].empty()) worn = &inventory.slots[static_cast<size_t>(s)];
        }
    }
    auto row = [&](const char* label, const std::string& value, int delta, bool showDelta) {
        const float s = 17.0f * k;
        text(label, Vector2{x, y}, s, kText);
        const float vx = x + width - measure(value, s);
        text(value, Vector2{vx, y}, s, kTitle);
        // Écart avec ce qui est porté : vert si mieux, rouge si moins bien.
        if (showDelta && delta != 0) {
            const std::string dd = (delta > 0 ? "(+" : "(") + std::to_string(delta) + ")";
            text(dd, Vector2{vx - measure(dd, s) - 8.0f * k, y}, s, delta > 0 ? kGood : kBad);
        }
        y += 24.0f * k;
    };
    const int wornAttack = worn != nullptr ? catalog[worn->item].attack : 0;
    const int wornArmor = worn != nullptr ? catalog[worn->item].armor : 0;
    if (d.attack != 0 || (worn != nullptr && wornAttack != 0)) row("Attaque", std::to_string(d.attack), d.attack - wornAttack, worn != nullptr);
    if (d.armor != 0 || (worn != nullptr && wornArmor != 0)) row("Armure", std::to_string(d.armor), d.armor - wornArmor, worn != nullptr);
    if (d.heal != 0) row("Vie", "+" + std::to_string(d.heal), 0, false);
    if (d.mana != 0) row("Mana", "+" + std::to_string(d.mana), 0, false);
    if (d.stamina != 0) row("Endurance", "+" + std::to_string(d.stamina), 0, false);
    row("Poids", format("%.1f kg", static_cast<double>(d.weight)) + (stack->count > 1 ? format("  (%.1f)", static_cast<double>(d.weight * static_cast<float>(stack->count))) : std::string()), 0, false);
    row("Valeur", std::to_string(d.value) + " or", 0, false);
    y += 8.0f * k;

    // Description, coupée à la largeur du panneau.
    const float ts = 16.0f * k;
    std::string line, word;
    auto flush = [&]() {
        if (line.empty()) return;
        text(line, Vector2{x, y}, ts, kDim);
        y += 21.0f * k;
        line.clear();
    };
    for (size_t i = 0; i <= d.text.size(); ++i) {
        const char c = i < d.text.size() ? d.text[i] : ' ';
        if (c != ' ') {
            word += c;
            continue;
        }
        if (word.empty()) continue;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (measure(candidate, ts) > width && !line.empty()) {
            flush();
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    }
    flush();
    y += 10.0f * k;
    // Ce que fait Entrée / le double-clic ici.
    std::string action;
    if (kind == Kind::Slot) action = "Entrée, double-clic : retirer";
    else if (d.wear == Wear::Quick) action = "Entrée, double-clic : mettre en raccourci";
    else if (d.wear != Wear::None) action = "Entrée, double-clic : porter";
    if (!action.empty()) text(action, Vector2{x, y}, 15.0f * k, kGold);
}

void InventoryScreen::draw(const Inventory& inventory, const ItemCatalog& catalog, const Vitals& vitals) const {
    if (!open_ || font_.texture.id == 0) return;
    const Layout l = layout();
    const float k = l.k;
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());

    // Voile, cadre à double trait, titre et or.
    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Color{3, 5, 8, 200});
    DrawRectangleRec(l.frame, Color{10, 12, 17, 246});
    DrawRectangleLinesEx(l.frame, std::max(1.0f, 2.0f * k), kGold);
    DrawRectangleLinesEx(Rectangle{l.frame.x + 6.0f * k, l.frame.y + 6.0f * k, l.frame.width - 12.0f * k, l.frame.height - 12.0f * k}, 1.0f,
                         Color{200, 176, 120, 60});
    const std::string title = "Inventaire";
    const float ts = 30.0f * k;
    text(title, Vector2{l.frame.x + 0.5f * (l.frame.width - measure(title, ts)), l.frame.y + 12.0f * k}, ts, kTitle);
    const std::string gold = "Or  " + std::to_string(inventory.gold);
    text(gold, Vector2{l.frame.x + l.frame.width - 24.0f * k - measure(gold, 20.0f * k), l.frame.y + 18.0f * k}, 20.0f * k, kGold);

    auto panel = [&](Rectangle r, const char* name) {
        DrawRectangleRec(r, Color{16, 18, 25, 235});
        DrawRectangleLinesEx(r, 1.0f, Color{200, 176, 120, 80});
        text(name, Vector2{r.x + 14.0f * k, r.y + 8.0f * k}, 19.0f * k, kTitle);
    };
    panel(l.bag, "Sac");
    panel(l.center, "Équipement");
    panel(l.info, "Personnage");

    const std::vector<Hit> hs = hits(l);
    const Vector2 mouse = GetMousePosition();
    auto isFocus = [&](const Hit& h) { return h.kind == focusKind_ && h.index == focusIndex_; };
    auto isHover = [&](const Hit& h) { return CheckCollisionPointRec(mouse, h.rect); };

    // Onglets.
    for (const Hit& h : hs) {
        if (h.kind != Kind::Tab) continue;
        const bool on = h.index == tab_;
        const unsigned char shade = isHover(h) ? 120 : 70;
        DrawRectangleRec(h.rect, on ? Color{200, 176, 120, 46} : Color{0, 0, 0, shade});
        DrawRectangleLinesEx(h.rect, 1.0f, on ? kGold : Color{90, 84, 74, 255});
        const float s = 15.0f * k;
        const std::string name = kTabs[h.index];
        text(name, Vector2{h.rect.x + 0.5f * (h.rect.width - measure(name, s)), h.rect.y + 0.5f * (h.rect.height - s)}, s, on ? kTitle : kDim);
    }

    // Cases (sac et équipement).
    auto cell = [&](const Hit& h, const ItemStack* stack, Color border) {
        const bool focus = isFocus(h), hover = isHover(h);
        DrawRectangleRec(h.rect, hover ? Color{34, 32, 30, 240} : Color{6, 8, 12, 230});
        DrawRectangleLinesEx(h.rect, focus ? std::max(1.0f, 2.0f * k) : 1.0f, focus ? kGold : border);
        const bool lifted = dragging_ && h.kind == dragKind_ && h.index == dragIndex_;
        if (stack != nullptr && !lifted) drawItem(stack->item, catalog, stack->count, h.rect, k);
    };
    for (const Hit& h : hs) {
        if (h.kind != Kind::Bag) continue;
        const ItemStack* s = stackAt(inventory, catalog, Kind::Bag, h.index);
        cell(h, s, s != nullptr ? rarityColor(catalog[s->item].rarity) : Color{48, 46, 42, 255});
    }
    for (const Hit& h : hs) {
        if (h.kind != Kind::Slot) continue;
        const Slot slot = static_cast<Slot>(h.index);
        const ItemStack* s = stackAt(inventory, catalog, Kind::Slot, h.index);
        // Pendant un glisser : les cases où l'objet peut aller s'éclairent.
        Color border = s != nullptr ? rarityColor(catalog[s->item].rarity) : Color{70, 66, 58, 255};
        if (dragging_) {
            const ItemStack* moving = stackAt(inventory, catalog, dragKind_, dragIndex_);
            if (moving != nullptr && fits(catalog[moving->item].wear, slot)) border = kGold;
        }
        cell(h, s, border);
        if (s == nullptr) {
            if (const char* ghostId = ghostItem(slot)) drawIcon(catalog.find(ghostId), catalog, h.rect, Color{38, 38, 42, 170});
        }
        const std::string name = slotName(slot);
        const float ns = 13.0f * k;
        text(name, Vector2{h.rect.x + 0.5f * (h.rect.width - measure(name, ns)), h.rect.y + h.rect.height + 2.0f * k}, ns, kFaint);
    }
    const Rectangle quick = slotRect(l, Slot::Quick1);
    const std::string quickTitle = "Raccourcis";
    text(quickTitle, Vector2{l.center.x + 0.5f * (l.center.width - measure(quickTitle, 14.0f * k)), quick.y - 19.0f * k}, 14.0f * k, kDim);

    // Pied du sac : places et poids.
    const CharacterStats st = inventory.stats(catalog);
    int used = 0;
    for (const ItemStack& s : inventory.bag) used += s.empty() ? 0 : 1;
    const std::string places = "Places " + std::to_string(used) + " / " + std::to_string(inventory.bag.size());
    const std::string weight = format("Poids %.1f", static_cast<double>(st.weight)) + format(" / %.0f kg", static_cast<double>(st.maxWeight));
    const float fy = l.bag.y + l.bag.height - 26.0f * k;
    text(places, Vector2{l.bag.x + 14.0f * k, fy}, 16.0f * k, kDim);
    text(weight, Vector2{l.bag.x + l.bag.width - 14.0f * k - measure(weight, 16.0f * k), fy}, 16.0f * k,
         st.weight > st.maxWeight ? kBad : kDim);

    // Fiche : caractéristiques, puis l'objet.
    float y = l.info.y + 40.0f * k;
    auto stat = [&](const char* label, const std::string& value, Color color) {
        const float s = 18.0f * k;
        text(label, Vector2{l.info.x + 14.0f * k, y}, s, kText);
        text(value, Vector2{l.info.x + l.info.width - 14.0f * k - measure(value, s), y}, s, color);
        y += 26.0f * k;
    };
    auto pair = [](float a, float b) { return std::to_string(static_cast<int>(std::ceil(a))) + " / " + std::to_string(static_cast<int>(b)); };
    stat("Vie", pair(vitals.health, vitals.healthMax), kTitle);
    stat("Mana", pair(vitals.mana, vitals.manaMax), kTitle);
    stat("Endurance", pair(vitals.stamina, vitals.staminaMax), kTitle);
    stat("Attaque", std::to_string(st.attack), kTitle);
    stat("Armure", std::to_string(st.armor), kTitle);
    stat("Poids porté", format("%.1f kg", static_cast<double>(st.weight)), st.weight > st.maxWeight ? kBad : kTitle);
    y += 6.0f * k;
    DrawLineEx(Vector2{l.info.x + 14.0f * k, y}, Vector2{l.info.x + l.info.width - 14.0f * k, y}, 1.0f, Color{200, 176, 120, 90});
    y += 14.0f * k;
    drawDetails(inventory, catalog, l, y);

    // Message, aide.
    if (noteTime_ > 0.0f && !note_.empty()) {
        const float s = 17.0f * k;
        const unsigned char a = static_cast<unsigned char>(255.0f * std::min(noteTime_ / 0.5f, 1.0f));
        text(note_, Vector2{l.frame.x + 0.5f * (l.frame.width - measure(note_, s)), l.frame.y + l.frame.height - 60.0f * k}, s,
             Color{kNote.r, kNote.g, kNote.b, a});
    }
    const std::string hint = "Clic : choisir  ·  double-clic, clic droit, Entrée : porter / retirer  ·  glisser : déplacer  ·  Tab : onglet  ·  Échap : fermer";
    const float hs2 = 14.0f * k;
    text(hint, Vector2{l.frame.x + 0.5f * (l.frame.width - measure(hint, hs2)), l.frame.y + l.frame.height - 26.0f * k}, hs2, kFaint);

    // Objet qu'on déplace, sous la souris.
    if (dragging_) {
        if (const ItemStack* s = stackAt(inventory, catalog, dragKind_, dragIndex_)) {
            const Rectangle r{mouse.x - 0.5f * l.cell, mouse.y - 0.5f * l.cell, l.cell, l.cell};
            DrawRectangleRec(r, Color{20, 18, 16, 180});
            DrawRectangleLinesEx(r, 1.0f, kGold);
            drawIcon(s->item, catalog, r, Color{255, 255, 255, 230});
        }
    }
}

}  // namespace core
