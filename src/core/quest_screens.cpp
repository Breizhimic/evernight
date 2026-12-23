#include "core/quest_screens.h"

#include "core/ui_common.h"

#include <algorithm>
#include <cmath>

namespace core {

namespace {

const Color kReady{130, 190, 110, 255};

bool upPressed(const Controls& c) { return IsKeyPressed(KEY_UP) || c.pressed(Action::Forward); }
bool downPressed(const Controls& c) { return IsKeyPressed(KEY_DOWN) || c.pressed(Action::Back); }

}  // namespace

// --- Boîte de dialogue ---------------------------------------------------------

bool DialogBox::load(const std::string& fontPath) {
    unload();
    font_ = loadUiFont(fontPath);
    return font_.texture.id != 0;
}

void DialogBox::unload() {
    if (font_.texture.id != 0) UnloadFont(font_);
    font_ = Font{};
}

void DialogBox::open(const std::string& speaker, const std::string& text, const std::vector<std::string>& options) {
    speaker_ = speaker;
    text_ = text;
    options_ = options;
    if (options_.empty()) options_.push_back("Au revoir");
    focus_ = 0;
    hover_ = -1;
    open_ = true;
}

DialogBox::Layout DialogBox::layout() const {
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    Layout l{};
    l.k = std::max(0.75f, sh / 720.0f);
    const float k = l.k;
    const float w = std::min(sw - 40.0f * k, 820.0f * k);
    l.textSize = 19.0f * k;
    l.lineH = 26.0f * k;
    l.optionH = 34.0f * k;
    l.lines = text_.empty() ? std::vector<std::string>{} : wrap(font_, text_, l.textSize, w - 48.0f * k);
    const float h = 18.0f * k + 36.0f * k + static_cast<float>(l.lines.size()) * l.lineH + 16.0f * k +
                    static_cast<float>(options_.size()) * l.optionH + 34.0f * k;
    l.frame = Rectangle{std::round(0.5f * (sw - w)), std::round(sh - h - 40.0f * k), w, h};
    l.optionsY = l.frame.y + 18.0f * k + 36.0f * k + static_cast<float>(l.lines.size()) * l.lineH + 16.0f * k;
    return l;
}

Rectangle DialogBox::optionRect(const Layout& l, int i) const {
    return Rectangle{l.frame.x + 18.0f * l.k, l.optionsY + static_cast<float>(i) * l.optionH, l.frame.width - 36.0f * l.k, l.optionH - 4.0f * l.k};
}

int DialogBox::update(const Controls& controls) {
    if (!open_) return kNone;
    const int count = static_cast<int>(options_.size());
    auto choose = [&](int i) {
        open_ = false;
        if (audio_ != nullptr) audio_->play(Sfx::UiSelect, 0.5f);
        return i;
    };
    if (IsKeyPressed(KEY_ESCAPE)) {
        open_ = false;
        if (audio_ != nullptr) audio_->play(Sfx::UiClose, 0.5f);
        return kClosed;
    }
    const Layout l = layout();
    hover_ = -1;
    const Vector2 mouse = GetMousePosition();
    for (int i = 0; i < count; ++i) {
        if (CheckCollisionPointRec(mouse, optionRect(l, i))) hover_ = i;
    }
    if (hover_ >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return choose(hover_);
    if (upPressed(controls) && focus_ > 0) {
        --focus_;
        if (audio_ != nullptr) audio_->play(Sfx::UiMove, 0.4f);
    }
    if (downPressed(controls) && focus_ + 1 < count) {
        ++focus_;
        if (audio_ != nullptr) audio_->play(Sfx::UiMove, 0.4f);
    }
    for (int i = 0; i < std::min(count, 4); ++i) {
        if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) return choose(i);
    }
    const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
    if (((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !alt) || controls.pressed(Action::Interact)) return choose(focus_);
    return kNone;
}

void DialogBox::text(const std::string& s, Vector2 at, float size, Color color) const {
    DrawTextEx(font_, s.c_str(), Vector2{std::round(at.x), std::round(at.y)}, size, 0.0f, color);
}

float DialogBox::measure(const std::string& s, float size) const {
    return MeasureTextEx(font_, s.c_str(), size, 0.0f).x;
}

void DialogBox::draw() const {
    if (!open_ || font_.texture.id == 0) return;
    const Layout l = layout();
    const float k = l.k;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{3, 5, 8, 110});
    frameBox(l.frame, k);
    const float x = l.frame.x + 24.0f * k;
    text(speaker_, Vector2{x, l.frame.y + 16.0f * k}, 22.0f * k, kTitle);
    float y = l.frame.y + 18.0f * k + 36.0f * k;
    for (const std::string& line : l.lines) {
        text(line, Vector2{x, y}, l.textSize, kText);
        y += l.lineH;
    }
    for (int i = 0; i < static_cast<int>(options_.size()); ++i) {
        const Rectangle r = optionRect(l, i);
        const bool focus = i == focus_, hover = i == hover_;
        DrawRectangleRec(r, hover ? Color{34, 32, 30, 240} : (focus ? Color{28, 26, 22, 240} : Color{6, 8, 12, 200}));
        if (focus) DrawRectangleLinesEx(r, std::max(1.0f, 2.0f * k), kGold);
        const std::string label = std::to_string(i + 1) + ".  " + options_[static_cast<size_t>(i)];
        const float s = 18.0f * k;
        text(label, Vector2{r.x + 12.0f * k, r.y + 0.5f * (r.height - s)}, s, focus || hover ? kTitle : kText);
    }
    const int n = std::min<int>(static_cast<int>(options_.size()), 4);
    const std::string hint = n == 1 ? "Entrée, 1 : répondre  ·  Échap : fermer"
                                    : "↑ ↓ : choisir  ·  Entrée, 1 à " + std::to_string(n) + " : répondre  ·  Échap : fermer";
    const float hs = 14.0f * k;
    text(hint, Vector2{l.frame.x + 0.5f * (l.frame.width - measure(hint, hs)), l.frame.y + l.frame.height - 26.0f * k}, hs, kFaint);
}

// --- Journal -------------------------------------------------------------------

bool JournalScreen::load(const std::string& fontPath) {
    unload();
    font_ = loadUiFont(fontPath);
    return font_.texture.id != 0;
}

void JournalScreen::unload() {
    if (font_.texture.id != 0) UnloadFont(font_);
    font_ = Font{};
}

void JournalScreen::open() {
    open_ = true;
    focus_ = 0;
    confirmAbandon_ = false;
}

Rectangle JournalScreen::frame(float& k) const {
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    k = std::max(0.75f, sh / 720.0f);
    const float w = std::min(sw - 30.0f * k, 980.0f * k), h = std::min(sh - 30.0f * k, 600.0f * k);
    return Rectangle{std::round(0.5f * (sw - w)), std::round(0.5f * (sh - h)), w, h};
}

Rectangle JournalScreen::rowRect(const Rectangle& f, float k, int i) const {
    return Rectangle{f.x + 22.0f * k, f.y + 64.0f * k + static_cast<float>(i) * 50.0f * k, 0.4f * f.width - 30.0f * k, 46.0f * k};
}

Rectangle JournalScreen::tabRect(const Rectangle& f, float k, int i) const {
    return Rectangle{f.x + 18.0f * k + static_cast<float>(i) * 124.0f * k, f.y + 14.0f * k, 116.0f * k, 32.0f * k};
}

Rectangle JournalScreen::listRect(const Rectangle& f, float k) const {
    return Rectangle{f.x + 14.0f * k, f.y + 56.0f * k, 0.4f * f.width - 14.0f * k, f.height - 56.0f * k - 44.0f * k};
}

Rectangle JournalScreen::noteRect(const Rectangle& f, float k, int row) const {
    const Rectangle list = listRect(f, k);
    return Rectangle{list.x + 8.0f * k, list.y + 8.0f * k + static_cast<float>(row) * 30.0f * k, list.width - 16.0f * k, 28.0f * k};
}

int JournalScreen::noteRows(const Rectangle& f, float k) const {
    return std::max(1, static_cast<int>((listRect(f, k).height - 16.0f * k) / (30.0f * k)));
}

JournalScreen::Command JournalScreen::update(const Controls& controls, int count, int abandonable, int notes) {
    if (!open_) return Command::None;
    if (IsKeyPressed(KEY_ESCAPE) || controls.pressed(Action::Journal)) {
        open_ = false;
        if (audio_ != nullptr) audio_->play(Sfx::UiClose, 0.55f);
        return Command::Close;
    }
    float k = 1.0f;
    const Rectangle f = frame(k);
    bool swap = IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < 2; ++i) {
            if (CheckCollisionPointRec(GetMousePosition(), tabRect(f, k, i)) && (i == 1) != codex_) swap = true;
        }
    }
    if (swap) {
        codex_ = !codex_;
        confirmAbandon_ = false;
        if (audio_ != nullptr) audio_->play(Sfx::UiMove, 0.4f);
        return Command::None;
    }
    if (codex_) {
        const int rows = noteRows(f, k);
        noteFocus_ = std::clamp(noteFocus_, 0, std::max(notes - 1, 0));
        const int before = noteFocus_;
        const float wheel = GetMouseWheelMove();
        if ((upPressed(controls) || wheel > 0.0f) && noteFocus_ > 0) --noteFocus_;
        if ((downPressed(controls) || wheel < 0.0f) && noteFocus_ + 1 < notes) ++noteFocus_;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            for (int r = 0; r < rows && noteScroll_ + r < notes; ++r) {
                if (CheckCollisionPointRec(GetMousePosition(), noteRect(f, k, r))) noteFocus_ = noteScroll_ + r;
            }
        }
        noteScroll_ = std::clamp(noteScroll_, std::max(noteFocus_ - rows + 1, 0), noteFocus_);
        if (noteFocus_ != before && audio_ != nullptr) audio_->play(Sfx::UiMove, 0.4f);
        return Command::None;
    }
    focus_ = std::clamp(focus_, 0, std::max(count - 1, 0));
    const int before = focus_;
    const bool up = upPressed(controls), down = downPressed(controls);
    if (up || down) confirmAbandon_ = false;   // même au bout de la liste
    if (up && focus_ > 0) --focus_;
    if (down && focus_ + 1 < count) ++focus_;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < count; ++i) {
            if (!CheckCollisionPointRec(GetMousePosition(), rowRect(f, k, i))) continue;
            if (i == focus_) return Command::Follow;
            focus_ = i;
        }
    }
    const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);   // Alt+Entrée : plein écran
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !alt && count > 0) return Command::Follow;
    if (focus_ != before) {
        confirmAbandon_ = false;
        if (audio_ != nullptr) audio_->play(Sfx::UiMove, 0.4f);
    }
    if (IsKeyPressed(KEY_DELETE) && count > 0) {
        if (!confirmAbandon_) {
            confirmAbandon_ = focus_ < abandonable;
            if (audio_ != nullptr) audio_->play(Sfx::UiError, 0.4f);
            return Command::None;
        }
        confirmAbandon_ = false;
        if (audio_ != nullptr) audio_->play(Sfx::UiBack, 0.5f);
        return Command::Abandon;
    }
    return Command::None;
}

void JournalScreen::text(const std::string& s, Vector2 at, float size, Color color) const {
    DrawTextEx(font_, s.c_str(), Vector2{std::round(at.x), std::round(at.y)}, size, 0.0f, color);
}

float JournalScreen::measure(const std::string& s, float size) const {
    return MeasureTextEx(font_, s.c_str(), size, 0.0f).x;
}

void JournalScreen::draw(const std::vector<Entry>& entries, int finished, const std::vector<Note>& notes, int noteTotal) const {
    if (!open_ || font_.texture.id == 0) return;
    float k = 1.0f;
    const Rectangle f = frame(k);
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{3, 5, 8, 200});
    frameBox(f, k);
    const std::string title = "Journal";
    text(title, Vector2{f.x + 0.5f * (f.width - measure(title, 28.0f * k)), f.y + 14.0f * k}, 28.0f * k, kTitle);
    // Onglets en haut à gauche.
    for (int i = 0; i < 2; ++i) {
        const Rectangle r = tabRect(f, k, i);
        const bool on = (i == 1) == codex_;
        DrawRectangleRec(r, on ? Color{28, 26, 22, 240} : Color{6, 8, 12, 200});
        DrawRectangleLinesEx(r, std::max(1.0f, (on ? 2.0f : 1.0f) * k), on ? kGold : Color{200, 176, 120, 90});
        const std::string label = i == 0 ? "Quêtes" : "Codex";
        text(label, Vector2{r.x + 0.5f * (r.width - measure(label, 18.0f * k)), r.y + 6.0f * k}, 18.0f * k, on ? kTitle : kDim);
    }
    if (codex_) {
        drawCodex(f, k, notes, noteTotal);
        return;
    }

    // Liste à gauche.
    const Rectangle list = listRect(f, k);
    DrawRectangleRec(list, Color{16, 18, 25, 235});
    DrawRectangleLinesEx(list, 1.0f, Color{200, 176, 120, 110});
    if (entries.empty()) {
        const std::vector<std::string> lines =
            wrap(font_, "Aucune quête en cours. Les forgerons, aubergistes, prêtres et gardes des villes ont souvent du travail.", 16.0f * k,
                 list.width - 28.0f * k);
        float y = list.y + 14.0f * k;
        for (const std::string& line : lines) {
            text(line, Vector2{list.x + 14.0f * k, y}, 16.0f * k, kFaint);
            y += 22.0f * k;
        }
    }
    const int focus = std::clamp(focus_, 0, std::max(static_cast<int>(entries.size()) - 1, 0));
    for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
        const Entry& e = entries[static_cast<size_t>(i)];
        const Rectangle r = rowRect(f, k, i);
        if (r.y + r.height > list.y + list.height) break;
        const bool on = i == focus;
        DrawRectangleRec(r, on ? Color{28, 26, 22, 240} : Color{6, 8, 12, 200});
        if (on) DrawRectangleLinesEx(r, std::max(1.0f, 2.0f * k), kGold);
        text(e.ready ? "◆" : "▸", Vector2{r.x + 10.0f * k, r.y + 12.0f * k}, 18.0f * k, e.ready ? kReady : kGold);
        text(e.title, Vector2{r.x + 34.0f * k, r.y + 5.0f * k}, 18.0f * k, on ? kTitle : kText);
        text(e.chapter.empty() ? e.giver : e.chapter, Vector2{r.x + 34.0f * k, r.y + 26.0f * k}, 14.0f * k, e.chapter.empty() ? kDim : kGold);
        if (e.followed) {
            DrawRectangleRec(Rectangle{r.x, r.y, 4.0f * k, r.height}, kMark);
            text("suivie", Vector2{r.x + r.width - 10.0f * k - measure("suivie", 14.0f * k), r.y + 7.0f * k}, 14.0f * k, kMark);
        }
    }

    // Fiche à droite.
    const Rectangle card{list.x + list.width + 12.0f * k, list.y, f.x + f.width - 14.0f * k - (list.x + list.width + 12.0f * k), list.height};
    DrawRectangleRec(card, Color{16, 18, 25, 235});
    DrawRectangleLinesEx(card, 1.0f, Color{200, 176, 120, 70});
    if (!entries.empty()) {
        const Entry& e = entries[static_cast<size_t>(focus)];
        const float x = card.x + 18.0f * k, width = card.width - 36.0f * k;
        float y = card.y + 14.0f * k;
        text(e.title, Vector2{x, y}, 24.0f * k, kTitle);
        y += 34.0f * k;
        if (!e.chapter.empty()) {
            text(e.chapter, Vector2{x, y}, 16.0f * k, kGold);
            y += 26.0f * k;
        }
        text("Donnée par : " + e.giver, Vector2{x, y}, 16.0f * k, kDim);
        y += 34.0f * k;
        for (const std::string& line : wrap(font_, e.objective, 18.0f * k, width)) {
            text(line, Vector2{x, y}, 18.0f * k, e.ready ? kReady : kText);
            y += 25.0f * k;
        }
        y += 10.0f * k;
        text(e.where, Vector2{x, y}, 16.0f * k, kGold);
        y += 30.0f * k;
        if (!e.reward.empty()) {
            for (const std::string& line : wrap(font_, "Récompense : " + e.reward, 16.0f * k, width)) {
                text(line, Vector2{x, y}, 16.0f * k, kGold);
                y += 22.0f * k;
            }
        }
        const char* note = !e.followed ? "Entrée : suivre cette quête (son chemin sur les cartes)."
                           : e.marked  ? "Quête suivie : son chemin est tracé sur les cartes."
                                       : "Quête suivie : elle n'a pas de lieu précis.";
        text(note, Vector2{x, card.y + card.height - 30.0f * k}, 14.0f * k, e.followed ? kMark : kFaint);
    }

    // Pied : quêtes terminées, aide (ou demande de confirmation).
    const float fy = f.y + f.height - 32.0f * k;
    text("Quêtes terminées : " + std::to_string(finished), Vector2{f.x + 22.0f * k, fy}, 15.0f * k, kDim);
    const bool taken = !entries.empty() && entries[static_cast<size_t>(focus)].taken;
    const std::string hint = confirmAbandon_ ? "Suppr encore une fois : abandonner cette quête  ·  ↑ ↓ : annuler"
                                             : std::string("↑ ↓ : choisir  ·  Entrée : suivre  ·  ") + (taken ? "Suppr : abandonner  ·  " : "") + "Tab : codex  ·  Échap : fermer";
    const float hs = 14.0f * k;
    text(hint, Vector2{f.x + f.width - 22.0f * k - measure(hint, hs), fy + 1.0f * k}, hs, confirmAbandon_ ? kNote : kFaint);
}

void JournalScreen::drawCodex(const Rectangle& f, float k, const std::vector<Note>& notes, int noteTotal) const {
    // Liste des entrées connues à gauche (groupe à droite de chaque ligne),
    // texte de l'entrée choisie à droite.
    const Rectangle list = listRect(f, k);
    DrawRectangleRec(list, Color{16, 18, 25, 235});
    DrawRectangleLinesEx(list, 1.0f, Color{200, 176, 120, 110});
    const int focus = std::clamp(noteFocus_, 0, std::max(static_cast<int>(notes.size()) - 1, 0));
    const int rows = noteRows(f, k);
    for (int r = 0; r < rows && noteScroll_ + r < static_cast<int>(notes.size()); ++r) {
        const int i = noteScroll_ + r;
        const Note& n = notes[static_cast<size_t>(i)];
        const Rectangle rr = noteRect(f, k, r);
        const bool on = i == focus;
        if (on) {
            DrawRectangleRec(rr, Color{28, 26, 22, 240});
            DrawRectangleLinesEx(rr, std::max(1.0f, 2.0f * k), kGold);
        }
        text(n.title, Vector2{rr.x + 10.0f * k, rr.y + 4.0f * k}, 17.0f * k, on ? kTitle : kText);
        text(n.group, Vector2{rr.x + rr.width - 10.0f * k - measure(n.group, 13.0f * k), rr.y + 7.0f * k}, 13.0f * k, kDim);
    }
    if (noteScroll_ > 0) text("▲", Vector2{list.x + list.width - 22.0f * k, list.y + 2.0f * k}, 12.0f * k, kFaint);
    if (noteScroll_ + rows < static_cast<int>(notes.size())) text("▼", Vector2{list.x + list.width - 22.0f * k, list.y + list.height - 16.0f * k}, 12.0f * k, kFaint);

    const Rectangle card{list.x + list.width + 12.0f * k, list.y, f.x + f.width - 14.0f * k - (list.x + list.width + 12.0f * k), list.height};
    DrawRectangleRec(card, Color{16, 18, 25, 235});
    DrawRectangleLinesEx(card, 1.0f, Color{200, 176, 120, 70});
    if (!notes.empty()) {
        const Note& n = notes[static_cast<size_t>(focus)];
        const float x = card.x + 18.0f * k, width = card.width - 36.0f * k;
        float y = card.y + 14.0f * k;
        text(n.title, Vector2{x, y}, 24.0f * k, kTitle);
        y += 34.0f * k;
        text(n.group, Vector2{x, y}, 16.0f * k, kGold);
        y += 34.0f * k;
        for (const std::string& line : wrap(font_, n.text, 18.0f * k, width)) {
            text(line, Vector2{x, y}, 18.0f * k, kText);
            y += 25.0f * k;
        }
    }

    const float fy = f.y + f.height - 32.0f * k;
    text("Codex : " + std::to_string(notes.size()) + " entrées sur " + std::to_string(noteTotal), Vector2{f.x + 22.0f * k, fy}, 15.0f * k, kDim);
    const std::string hint = "↑ ↓, molette, clic : choisir  ·  Tab : quêtes  ·  Échap : fermer";
    const float hs = 14.0f * k;
    text(hint, Vector2{f.x + f.width - 22.0f * k - measure(hint, hs), fy + 1.0f * k}, hs, kFaint);
}

}  // namespace core
