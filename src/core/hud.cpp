#include "core/hud.h"

#include "core/inventory_screen.h"
#include "core/ui_common.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace core {

namespace {

struct Gauge {
    const char* symbol;   // ♥ ◆ »
    Color dark, bright;
};
// Couleurs sourdes, dans l'ambiance de nuit du jeu.
const Gauge kGauges[3] = {
    {"♥", {84, 18, 20, 255}, {160, 46, 40, 255}},
    {"◆", {20, 36, 92, 255}, {58, 96, 168, 255}},
    {"»", {82, 68, 24, 255}, {158, 138, 66, 255}},
};
const Color kExhausted{170, 70, 40, 255};
const Color kPoisonDark{34, 70, 22, 255}, kPoisonBright{108, 160, 56, 255};   // vie empoisonnée

Color withAlpha(Color c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * static_cast<float>(c.a))};
}

Color mixColor(Color a, Color b, float t) {
    return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t), static_cast<unsigned char>(a.g + (b.g - a.g) * t),
                 static_cast<unsigned char>(a.b + (b.b - a.b) * t), static_cast<unsigned char>(a.a + (b.a - a.a) * t)};
}

}  // namespace

bool Hud::load(const std::string& fontPath) {
    font_ = loadUiFont(fontPath);
    return font_.texture.id != 0;
}

void Hud::unload() {
    if (font_.texture.id != 0) UnloadFont(font_);
    font_ = Font{};
}

void Hud::update(float dt, const Vitals& v) {
    time_ += dt;
    placeTime_ += dt;
    questTime_ += dt;
    const float target[3] = {v.health / std::max(v.healthMax, 1.0f), v.mana / std::max(v.manaMax, 1.0f),
                             v.stamina / std::max(v.staminaMax, 1.0f)};
    for (size_t i = 0; i < 3; ++i) {
        // Montée : la barre se remplit en douceur ; baisse : immédiate, la
        // traînée claire attend un instant puis rattrape.
        if (target[i] >= shown_[i]) shown_[i] += (target[i] - shown_[i]) * (1.0f - std::exp(-8.0f * dt));
        else shown_[i] = target[i];
        if (trail_[i] < shown_[i]) {
            trail_[i] = shown_[i];
            trailHold_[i] = 0.0f;
        } else {
            trailHold_[i] += dt;
            if (trailHold_[i] > 0.5f) trail_[i] = std::max(shown_[i], trail_[i] - 0.6f * dt);
        }
    }
    for (float& f : flash_) f = std::max(f - dt, 0.0f);
    hurt_ = std::max(hurt_ - dt, 0.0f);
    for (Notice& n : notices_) n.age += dt;
    notices_.erase(std::remove_if(notices_.begin(), notices_.end(), [](const Notice& n) { return n.age > kNoticeTime; }), notices_.end());
}

void Hud::notify(const std::string& message) {
    if (notices_.size() >= 4) notices_.erase(notices_.begin());
    notices_.push_back(Notice{message, 0.0f});
}

void Hud::drawBubble(const std::string& message, Vector2 anchor, float alpha) const {
    if (font_.texture.id == 0 || alpha <= 0.0f) return;
    const float k = std::max(0.75f, static_cast<float>(GetScreenHeight()) / 720.0f);
    const float size = 16.0f * k, maxWidth = 300.0f * k, pad = 10.0f * k, lineH = size + 4.0f * k;
    const std::vector<std::string> lines = wrap(font_, message, size, maxWidth);
    float w = 0.0f;
    for (const std::string& l : lines) w = std::max(w, measure(l, size));
    const float h = lineH * static_cast<float>(lines.size()) - 4.0f * k;
    const float sw = static_cast<float>(GetScreenWidth());
    const float x = std::clamp(anchor.x - 0.5f * w - pad, 8.0f, sw - w - 2.0f * pad - 8.0f);
    const float y = std::max(anchor.y - h - 2.0f * pad - 10.0f * k, 8.0f);
    const Rectangle box{std::round(x), std::round(y), std::round(w + 2.0f * pad), std::round(h + 2.0f * pad)};
    DrawRectangleRounded(box, 0.25f, 6, withAlpha(Color{8, 10, 14, 255}, 0.88f * alpha));
    DrawRectangleRoundedLinesEx(box, 0.25f, 6, std::max(1.0f, k), withAlpha(kGold, 0.7f * alpha));
    // Pointe vers celui qui parle.
    const float tipX = std::clamp(anchor.x, box.x + 12.0f * k, box.x + box.width - 12.0f * k);
    DrawTriangle(Vector2{tipX - 7.0f * k, box.y + box.height}, Vector2{tipX, box.y + box.height + 9.0f * k},
                 Vector2{tipX + 7.0f * k, box.y + box.height}, withAlpha(Color{8, 10, 14, 255}, 0.88f * alpha));
    float ty = box.y + pad;
    for (const std::string& l : lines) {
        text(l, Vector2{box.x + pad, ty}, size, withAlpha(kText, alpha));
        ty += lineH;
    }
}

void Hud::flashHurt(float strength) {
    hurt_ = std::max(hurt_, kHurtTime * std::clamp(strength, 0.3f, 1.0f));
}

void Hud::drawHurt() const {
    const int sw = GetScreenWidth(), sh = GetScreenHeight();
    // Venin : les bords de l'écran verdissent, en battant.
    if (poisoned_) {
        const float beat = 0.5f + 0.5f * std::sin(time_ * 5.0f);
        const Color edge{40, 120, 30, static_cast<unsigned char>(60.0f + 60.0f * beat)};
        const Color clear{40, 120, 30, 0};
        const int bw = sw / 6, bh = sh / 5;
        DrawRectangleGradientH(0, 0, bw, sh, edge, clear);
        DrawRectangleGradientH(sw - bw, 0, bw, sh, clear, edge);
        DrawRectangleGradientV(0, 0, sw, bh, edge, clear);
        DrawRectangleGradientV(0, sh - bh, sw, bh, clear, edge);
    }
    // Coup reçu : les bords de l'écran rougissent, puis pâlissent (0,45 s).
    if (hurt_ <= 0.0f) return;
    const float a = hurt_ / kHurtTime;
    const Color edge{150, 16, 12, static_cast<unsigned char>(170.0f * a)};
    const Color clear{150, 16, 12, 0};
    const int bw = sw / 5, bh = sh / 4;
    DrawRectangleGradientH(0, 0, bw, sh, edge, clear);
    DrawRectangleGradientH(sw - bw, 0, bw, sh, clear, edge);
    DrawRectangleGradientV(0, 0, sw, bh, edge, clear);
    DrawRectangleGradientV(0, sh - bh, sw, bh, clear, edge);
}

void Hud::drawCurtain(float alpha, const std::string& title, const std::string& subtitle) const {
    // Mort : l'écran s'assombrit, un titre puis une ligne apparaissent.
    if (alpha <= 0.0f || font_.texture.id == 0) return;
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    const float k = std::max(0.75f, sh / 720.0f);
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Color{2, 2, 4, static_cast<unsigned char>(235.0f * a)});
    const float ts = 44.0f * k, ss = 20.0f * k;
    const float ta = std::clamp((a - 0.3f) / 0.4f, 0.0f, 1.0f);
    text(title, Vector2{0.5f * (sw - measure(title, ts)), 0.45f * sh - ts}, ts, Color{196, 58, 46, static_cast<unsigned char>(255.0f * ta)});
    text(subtitle, Vector2{0.5f * (sw - measure(subtitle, ss)), 0.45f * sh + 14.0f * k}, ss,
         Color{214, 204, 184, static_cast<unsigned char>(220.0f * std::clamp((a - 0.6f) / 0.4f, 0.0f, 1.0f))});
}

void Hud::drawCinema(float black, float bars, const std::string& message, int typed, float textAlpha) const {
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    const Color night{2, 2, 4, 255};
    if (black > 0.0f) DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Fade(night, std::clamp(black, 0.0f, 1.0f)));
    const float bar = std::round(0.14f * sh * std::clamp(bars, 0.0f, 1.0f));
    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(bar), night);
    DrawRectangle(0, static_cast<int>(sh - bar), static_cast<int>(sw), static_cast<int>(bar) + 1, night);
    if (font_.texture.id == 0) return;
    const float k = std::max(0.75f, sh / 720.0f);
    const std::string skip = "Échap : passer";
    const float ks = 14.0f * k;
    text(skip, Vector2{sw - measure(skip, ks) - 24.0f * k, 20.0f * k}, ks, Fade(kDim, std::clamp(bars, 0.0f, 1.0f)));
    if (message.empty() || typed <= 0 || textAlpha <= 0.0f) return;
    const float size = 21.0f * k, lineH = size + 6.0f * k, maxWidth = std::min(0.8f * sw, 1100.0f * k);
    // Lignes (mots entiers) d'après le texte complet.
    const std::vector<std::string> lines = wrap(font_, message, size, maxWidth);
    // Lettres écrites : points de code UTF-8 (les accents tiennent sur 2 octets).
    int left = typed;
    const Color ink{214, 204, 184, static_cast<unsigned char>(235.0f * std::clamp(textAlpha, 0.0f, 1.0f))};
    float y = sh - 0.5f * (0.14f * sh) - 0.5f * lineH * static_cast<float>(lines.size()) + 3.0f * k;
    for (const std::string& l : lines) {
        if (left <= 0) break;
        size_t end = 0;
        while (end < l.size() && left > 0) {
            ++end;
            while (end < l.size() && (static_cast<unsigned char>(l[end]) & 0xC0) == 0x80) ++end;
            --left;
        }
        --left;   // l'espace entre deux lignes
        const float x = 0.5f * (sw - measure(l, size));   // place de la ligne entière : elle ne glisse pas
        text(l.substr(0, end), Vector2{x, y}, size, ink);
        y += lineH;
    }
}

void Hud::showPlace(const std::string& name, const std::string& kind) {
    placeName_ = name;
    placeKind_ = kind;
    placeTime_ = 0.0f;
}

void Hud::showQuest(const std::string& label, const std::string& title) {
    questLabel_ = label;
    questTitle_ = title;
    questTime_ = 0.0f;
}

void Hud::drawLabel(const std::string& message, Vector2 anchor, Color color) const {
    if (font_.texture.id == 0) return;
    const float k = std::max(0.75f, static_cast<float>(GetScreenHeight()) / 720.0f);
    const float size = 15.0f * k, w = measure(message, size);
    const Vector2 at{anchor.x - 0.5f * w, anchor.y - size};
    text(message, Vector2{at.x + 1.0f, at.y + 1.0f}, size, Color{0, 0, 0, 200});
    text(message, at, size, color);
}

void Hud::drawMark(Vector2 anchor) const {
    const float k = std::max(0.75f, static_cast<float>(GetScreenHeight()) / 720.0f);
    const Vector2 at{anchor.x, anchor.y - (16.0f + 3.0f * std::sin(time_ * 3.0f)) * k};
    DrawPoly(at, 4, 10.5f * k, 0.0f, Color{30, 22, 14, 230});
    DrawPoly(at, 4, 8.0f * k, 0.0f, kMark);
}

void Hud::drawWarning(Vector2 anchor, bool now) const {
    const float k = std::max(0.75f, static_cast<float>(GetScreenHeight()) / 720.0f) * (now ? 1.35f : 1.0f);
    // Un coin et un point, cernés de noir : lisible sur l'herbe comme sur la neige.
    const auto shape = [&](float grow, Color color) {
        const float w = 4.5f * k + grow, top = anchor.y - 24.0f * k - grow, tip = anchor.y - 8.0f * k + grow;
        const float narrow = 1.6f * k + grow;
        DrawTriangle(Vector2{anchor.x - w, top}, Vector2{anchor.x - narrow, tip}, Vector2{anchor.x + w, top}, color);
        DrawTriangle(Vector2{anchor.x + w, top}, Vector2{anchor.x - narrow, tip}, Vector2{anchor.x + narrow, tip}, color);
        DrawCircleV(Vector2{anchor.x, anchor.y - 3.0f * k}, 2.8f * k + grow, color);
    };
    shape(2.0f * k, Color{12, 8, 6, 235});
    shape(0.0f, now ? Color{255, 248, 220, 255} : Color{255, 150, 40, 255});
}

void Hud::drawSymbol(const char* symbol, Vector2 at, float degrees, float size, Color color) const {
    const Vector2 box = MeasureTextEx(font_, symbol, size, 0.0f);
    DrawTextPro(font_, symbol, at, Vector2{0.5f * box.x, 0.5f * box.y}, degrees, size, 0.0f, color);
}

void Hud::flashQuick(int index) {
    if (index >= 0 && index < 4) flash_[static_cast<size_t>(index)] = 0.35f;
}

void Hud::text(const std::string& s, Vector2 at, float size, Color color) const {
    DrawTextEx(font_, s.c_str(), Vector2{std::round(at.x), std::round(at.y)}, size, 0.0f, color);
}

float Hud::measure(const std::string& s, float size) const {
    return MeasureTextEx(font_, s.c_str(), size, 0.0f).x;
}

void Hud::drawVitals(const Frame& f, float k) const {
    const Vitals& v = *f.vitals;
    const float sh = static_cast<float>(GetScreenHeight());
    const float values[3] = {v.health, v.mana, v.stamina}, maxima[3] = {v.healthMax, v.manaMax, v.staminaMax};
    const float rowH = 24.0f * k, x0 = 26.0f * k;
    const float y0 = sh - 26.0f * k - 3.0f * rowH;
    // Fond discret derrière les trois rangs.
    // Une barre s'allonge avec son maximum (deux fois moins vite, pour ne pas toucher les raccourcis).
    const auto longer = [&](int i) { return 90.0f * k * std::max(maxima[i] / 100.0f - 1.0f, 0.0f); };
    const float panelW = 300.0f * k + std::max({longer(0), longer(1), longer(2)});
    DrawRectangleRounded(Rectangle{x0 - 12.0f * k, y0 - 10.0f * k, panelW, 3.0f * rowH + 16.0f * k}, 0.12f, 6, Color{4, 6, 10, 150});
    for (int i = 0; i < 3; ++i) {
        const Gauge& g = kGauges[i];
        const float y = y0 + static_cast<float>(i) * rowH;
        const bool tired = i == 2 && v.exhausted;
        const bool poisoned = i == 0 && poisoned_;
        // Essoufflé : l'endurance clignote en orangé ; empoisonné : la vie verdit.
        const float pulse = tired ? 0.5f + 0.5f * std::sin(time_ * 9.0f) : 0.0f;
        const Color bright = tired ? mixColor(g.bright, kExhausted, 0.6f + 0.4f * pulse) : (poisoned ? kPoisonBright : g.bright);
        const Color dark = poisoned ? kPoisonDark : g.dark;
        const float ss = 18.0f * k;
        text(g.symbol, Vector2{x0, y + 0.5f * (rowH - ss) - 1.0f * k}, ss, bright);
        const float bx = x0 + 22.0f * k;
        const std::string number = std::to_string(static_cast<int>(std::ceil(values[i]))) + " / " +
                                   std::to_string(static_cast<int>(maxima[i]));
        const float ns = 14.0f * k;
        {
            // Barre pleine : fond, traînée claire, remplissage en dégradé, reflet, cadre.
            const float bw = 180.0f * k + longer(i), bh = 11.0f * k, by = y + 0.5f * (rowH - bh);
            DrawRectangleRec(Rectangle{bx, by, bw, bh}, Color{14, 14, 18, 230});
            DrawRectangleRec(Rectangle{bx, by, bw * trail_[static_cast<size_t>(i)], bh}, withAlpha(Color{200, 186, 160, 255}, 0.35f));
            const float fill = bw * shown_[static_cast<size_t>(i)];
            if (fill > 0.5f) {
                DrawRectangleGradientH(static_cast<int>(bx), static_cast<int>(by), static_cast<int>(fill), static_cast<int>(bh), dark, bright);
                DrawRectangle(static_cast<int>(bx), static_cast<int>(by), static_cast<int>(fill), std::max(1, static_cast<int>(bh * 0.3f)),
                              Color{255, 255, 255, 22});
            }
            // Graduations tous les 25 %.
            for (int q = 1; q < 4; ++q) {
                const float gx = std::round(bx + bw * 0.25f * static_cast<float>(q));
                DrawLineEx(Vector2{gx, by + 1.0f}, Vector2{gx, by + bh - 1.0f}, 1.0f, Color{0, 0, 0, 120});
            }
            DrawRectangleLinesEx(Rectangle{bx - 1.0f, by - 1.0f, bw + 2.0f, bh + 2.0f}, 1.0f, Color{200, 176, 120, 110});
            text(number, Vector2{bx + bw + 10.0f * k, y + 0.5f * (rowH - ns)}, ns, kDim);
        }
    }
}

void Hud::drawQuickBar(const Frame& f, float k, float& top) const {
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    const float cell = 52.0f * k, gap = 8.0f * k;
    const float x0 = std::round(0.5f * (sw - (4.0f * cell + 3.0f * gap)));
    const float y = sh - 30.0f * k - cell;
    top = y;
    for (int i = 0; i < 4; ++i) {
        const Rectangle r{x0 + static_cast<float>(i) * (cell + gap), y, cell, cell};
        const ItemStack& s = f.inventory->slots[static_cast<size_t>(Slot::Quick1) + static_cast<size_t>(i)];
        const float fl = flash_[static_cast<size_t>(i)] / 0.35f;
        DrawRectangleRec(r, mixColor(Color{6, 8, 12, 190}, Color{90, 78, 48, 230}, fl));
        const unsigned char edge = s.empty() ? 70 : 160;
        DrawRectangleLinesEx(r, std::max(1.0f, (1.0f + fl) * k), mixColor(Color{200, 176, 120, edge}, kTitle, fl));
        if (!s.empty() && f.icons != nullptr) {
            f.icons->drawIcon(s.item, *f.catalog, Rectangle{r.x + 3.0f * k, r.y + 3.0f * k, r.width - 6.0f * k, r.height - 6.0f * k}, WHITE);
            if (s.count > 1) {
                const std::string n = std::to_string(s.count);
                const float ns = 14.0f * k;
                text(n, Vector2{r.x + r.width - measure(n, ns) - 4.0f * k, r.y + r.height - ns - 2.0f * k}, ns, kText);
            }
        }
        // Touche sous la case.
        const Action a = static_cast<Action>(static_cast<int>(Action::Quick1) + i);
        const std::string key = f.controls != nullptr ? f.controls->keyName(a) : std::to_string(i + 1);
        const float ks = 13.0f * k;
        text(key, Vector2{r.x + 0.5f * (r.width - measure(key, ks)), r.y + r.height + 3.0f * k}, ks, kDim);
    }
}

void Hud::drawNotices(float bottom) const {
    // Le plus récent en bas ; ils montent un peu en s'effaçant.
    const float sw = static_cast<float>(GetScreenWidth());
    const float k = std::max(0.75f, static_cast<float>(GetScreenHeight()) / 720.0f);
    const float ns = 17.0f * k;
    float y = bottom;
    for (auto it = notices_.rbegin(); it != notices_.rend(); ++it) {
        const float a = std::min(it->age / 0.15f, 1.0f) * std::clamp((kNoticeTime - it->age) / 0.6f, 0.0f, 1.0f);
        const float rise = 10.0f * k * std::clamp((it->age - (kNoticeTime - 0.6f)) / 0.6f, 0.0f, 1.0f);
        const float tw = measure(it->text, ns);
        const Vector2 at{0.5f * (sw - tw), y - rise};
        DrawRectangleRounded(Rectangle{at.x - 10.0f * k, at.y - 4.0f * k, tw + 20.0f * k, ns + 8.0f * k}, 0.3f, 6, Color{4, 6, 10, static_cast<unsigned char>(150.0f * a)});
        text(it->text, Vector2{at.x + 1.0f, at.y + 1.0f}, ns, Color{0, 0, 0, static_cast<unsigned char>(190.0f * a)});
        text(it->text, at, ns, withAlpha(it->text.rfind("+ ", 0) == 0 ? kTitle : kText, a));
        y -= ns + 6.0f * k;
    }
}

void Hud::draw(const Frame& f) const {
    if (font_.texture.id == 0 || f.vitals == nullptr || f.inventory == nullptr || f.catalog == nullptr) return;
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    const float k = std::max(0.75f, sh / 720.0f);

    drawVitals(f, k);
    float quickTop = sh;
    drawQuickBar(f, k, quickTop);

    // Ce que fait Interagir ici.
    if (!f.hint.empty()) {
        const float hs = 20.0f * k;
        const float tw = measure(f.hint, hs);
        const float y = quickTop - 46.0f * k;
        DrawRectangleRounded(Rectangle{0.5f * (sw - tw) - 14.0f * k, y - 6.0f * k, tw + 28.0f * k, hs + 12.0f * k}, 0.3f, 6, Color{4, 6, 10, 170});
        text(f.hint, Vector2{0.5f * (sw - tw), y}, hs, kTitle);
        // Jauge d'apprivoisement : sous le texte.
        if (f.progress >= 0.0f) {
            const float bw = std::max(tw, 160.0f * k), bh = 6.0f * k;
            const Rectangle bar{0.5f * (sw - bw), y + hs + 10.0f * k, bw, bh};
            DrawRectangleRec(bar, Color{14, 14, 18, 230});
            DrawRectangleRec(Rectangle{bar.x, bar.y, bw * std::clamp(f.progress, 0.0f, 1.0f), bh}, Color{176, 150, 84, 255});
            DrawRectangleLinesEx(Rectangle{bar.x - 1.0f, bar.y - 1.0f, bw + 2.0f, bh + 2.0f}, 1.0f, Color{200, 176, 120, 120});
        }
    }

    drawNotices(quickTop - 80.0f * k);   // messages (ramassé, sac plein) : au-dessus de l'indication

    // Lieu : apparaît, reste, s'efface.
    if (!placeName_.empty() && placeTime_ < 5.0f) {
        const float a = std::min(placeTime_ / 0.6f, 1.0f) * std::clamp((5.0f - placeTime_) / 1.2f, 0.0f, 1.0f);
        const float ns = 34.0f * k, y = 46.0f * k;
        const float tw = measure(placeName_, ns);
        if (!placeKind_.empty()) {
            const float ks = 15.0f * k;
            const Vector2 at{0.5f * (sw - measure(placeKind_, ks)), y - 22.0f * k};
            text(placeKind_, Vector2{at.x + 1.0f, at.y + 1.0f}, ks, Color{0, 0, 0, static_cast<unsigned char>(200.0f * a)});
            text(placeKind_, at, ks, withAlpha(kGold, a));
        }
        text(placeName_, Vector2{0.5f * (sw - tw) + 1.0f, y + 1.0f}, ns, Color{0, 0, 0, static_cast<unsigned char>(160.0f * a)});
        text(placeName_, Vector2{0.5f * (sw - tw), y}, ns, withAlpha(kTitle, a));
        const float ly = y + ns + 8.0f * k, half = 0.5f * tw + 30.0f * k;
        DrawLineEx(Vector2{0.5f * sw - half, ly}, Vector2{0.5f * sw - 8.0f * k, ly}, 1.0f, withAlpha(kGold, 0.7f * a));
        DrawLineEx(Vector2{0.5f * sw + 8.0f * k, ly}, Vector2{0.5f * sw + half, ly}, 1.0f, withAlpha(kGold, 0.7f * a));
        const float ds = 12.0f * k;
        text("◆", Vector2{0.5f * sw - 0.5f * measure("◆", ds), ly - 0.55f * ds}, ds, withAlpha(kGold, a));
    }

    // Quête : sous le nom du lieu ; apparaît, reste, s'efface.
    if (!questTitle_.empty() && questTime_ < 4.0f) {
        const float a = std::min(questTime_ / 0.3f, 1.0f) * std::clamp((4.0f - questTime_) / 0.8f, 0.0f, 1.0f);
        const float ts = 26.0f * k, ls = 15.0f * k, y = 132.0f * k;
        const float tw = measure(questTitle_, ts), lw = measure(questLabel_, ls);
        const float half = 0.5f * std::max(tw, lw) + 26.0f * k;
        DrawRectangleRounded(Rectangle{0.5f * sw - half, y - 28.0f * k, 2.0f * half, ts + 40.0f * k}, 0.25f, 6,
                             Color{4, 6, 10, static_cast<unsigned char>(170.0f * a)});
        text(questLabel_, Vector2{0.5f * (sw - lw), y - 22.0f * k}, ls, withAlpha(kGold, a));
        text(questTitle_, Vector2{0.5f * (sw - tw) + 1.0f, y + 1.0f}, ts, Color{0, 0, 0, static_cast<unsigned char>(160.0f * a)});
        text(questTitle_, Vector2{0.5f * (sw - tw), y}, ts, withAlpha(kTitle, a));
    }

    // Heure et moment, puis temps qu'il fait, sous la mini-carte (ou en haut
    // à droite), sur le même fond que l'objectif : lisibles sur la neige.
    const float ws = 15.0f * k;
    float under = f.minimap.width > 0.0f ? f.minimap.y + f.minimap.height + 14.0f * k : 24.0f * k;
    const float half = 0.5f * std::max(measure(f.clock, ws), measure(f.weather, ws)) + 10.0f * k;
    const float middle = f.minimap.width > 0.0f ? f.minimap.x + 0.5f * f.minimap.width : sw - 24.0f - half;
    DrawRectangleRounded(Rectangle{middle - half, under - 6.0f * k, 2.0f * half, 2.0f * ws + 17.0f * k}, 0.25f, 6, Color{4, 6, 10, 170});
    for (const std::string* line : {&f.clock, &f.weather}) {
        text(*line, Vector2{middle - 0.5f * measure(*line, ws), under}, ws, line == &f.clock ? kTitle : kText);
        under += ws + 5.0f * k;
    }

    // Objectif de la quête en cours, dessous : le texte, puis où c'est.
    if (!f.objective.empty()) {
        const float pad = 10.0f * k, lineH = ws + 4.0f * k, w = 250.0f * k;
        const std::vector<std::string> lines = wrap(font_, f.objective, ws, w - 2.0f * pad);
        const std::vector<std::string> where = wrap(font_, f.where, ws, w - 2.0f * pad);
        const float rows = static_cast<float>(lines.size() + where.size());
        const Rectangle box{sw - 24.0f - w, under + 7.0f * k, w, rows * lineH + 2.0f * pad - 4.0f * k};
        DrawRectangleRounded(box, 0.12f, 6, Color{4, 6, 10, 170});
        DrawRectangleRec(Rectangle{box.x, box.y + pad, 2.0f * k, box.height - 2.0f * pad}, kMark);
        float y = box.y + pad;
        for (const std::string& l : lines) {
            text(l, Vector2{box.x + pad, y}, ws, kText);
            y += lineH;
        }
        for (const std::string& l : where) {
            text(l, Vector2{box.x + pad, y}, ws, kMark);
            y += lineH;
        }
    }
}

}  // namespace core
