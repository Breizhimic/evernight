#include "core/hud.h"

#include "core/inventory_screen.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace core {

namespace {

const Color kGold{200, 176, 120, 255};
const Color kTitle{240, 220, 170, 255};
const Color kText{214, 204, 184, 255};
const Color kDim{150, 140, 122, 255};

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
    std::vector<int> codepoints;
    for (int c = 32; c < 127; ++c) codepoints.push_back(c);
    for (int c = 160; c < 256; ++c) codepoints.push_back(c);
    for (int c : {0x0152, 0x0153, 0x2013, 0x2014, 0x2019, 0x2026, 0x2665, 0x25C6, 0x00BB}) codepoints.push_back(c);
    font_ = LoadFontEx(fontPath.c_str(), 48, codepoints.data(), static_cast<int>(codepoints.size()));
    if (font_.texture.id == 0) return false;
    GenTextureMipmaps(&font_.texture);
    SetTextureFilter(font_.texture, TEXTURE_FILTER_TRILINEAR);
    return true;
}

void Hud::unload() {
    if (font_.texture.id != 0) UnloadFont(font_);
    font_ = Font{};
}

void Hud::update(float dt, const Vitals& v) {
    time_ += dt;
    placeTime_ += dt;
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
    // Coupe en lignes à la largeur voulue (mots entiers).
    std::vector<std::string> lines;
    std::string line, word;
    for (size_t i = 0; i <= message.size(); ++i) {
        const char c = i < message.size() ? message[i] : ' ';
        if (c != ' ') {
            word += c;
            continue;
        }
        if (word.empty()) continue;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(candidate, size) > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    }
    if (!line.empty()) lines.push_back(line);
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

void Hud::showPlace(const std::string& name, const std::string& kind) {
    placeName_ = name;
    placeKind_ = kind;
    placeTime_ = 0.0f;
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
    const float panelW = 300.0f * k;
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
            const float bw = 180.0f * k, bh = 11.0f * k, by = y + 0.5f * (rowH - bh);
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
        const std::string key = f.controls != nullptr ? Controls::keyName(f.controls->keys[static_cast<size_t>(a)][0]) : std::to_string(i + 1);
        const float ks = 13.0f * k;
        text(key, Vector2{r.x + 0.5f * (r.width - measure(key, ks)), r.y + r.height + 3.0f * k}, ks, kDim);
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

    // Messages (ramassé, sac plein) : empilés au-dessus de l'indication,
    // le plus récent en bas ; montent un peu en s'effaçant.
    if (!notices_.empty()) {
        const float ns = 17.0f * k;
        float y = quickTop - 46.0f * k - 34.0f * k;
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

    // Lieu : apparaît, reste, s'efface.
    if (!placeName_.empty() && placeTime_ < 5.0f) {
        const float a = std::min(placeTime_ / 0.6f, 1.0f) * std::clamp((5.0f - placeTime_) / 1.2f, 0.0f, 1.0f);
        const float ns = 34.0f * k, y = 46.0f * k;
        const float tw = measure(placeName_, ns);
        if (!placeKind_.empty()) {
            const float ks = 15.0f * k;
            text(placeKind_, Vector2{0.5f * (sw - measure(placeKind_, ks)), y - 22.0f * k}, ks, withAlpha(kGold, a));
        }
        text(placeName_, Vector2{0.5f * (sw - tw) + 1.0f, y + 1.0f}, ns, Color{0, 0, 0, static_cast<unsigned char>(160.0f * a)});
        text(placeName_, Vector2{0.5f * (sw - tw), y}, ns, withAlpha(kTitle, a));
        const float ly = y + ns + 8.0f * k, half = 0.5f * tw + 30.0f * k;
        DrawLineEx(Vector2{0.5f * sw - half, ly}, Vector2{0.5f * sw - 8.0f * k, ly}, 1.0f, withAlpha(kGold, 0.7f * a));
        DrawLineEx(Vector2{0.5f * sw + 8.0f * k, ly}, Vector2{0.5f * sw + half, ly}, 1.0f, withAlpha(kGold, 0.7f * a));
        const float ds = 12.0f * k;
        text("◆", Vector2{0.5f * sw - 0.5f * measure("◆", ds), ly - 0.55f * ds}, ds, withAlpha(kGold, a));
    }

    // Moment et temps qu'il fait, sous la mini-carte (ou en haut à droite).
    if (!f.weather.empty()) {
        const float ws = 15.0f * k;
        const float tw = measure(f.weather, ws);
        float x = sw - tw - 24.0f * k, y = 20.0f * k;
        if (f.minimap.width > 0.0f) {
            x = f.minimap.x + 0.5f * (f.minimap.width - tw);
            y = f.minimap.y + f.minimap.height + 14.0f * k;
        }
        text(f.weather, Vector2{x + 1.0f, y + 1.0f}, ws, Color{0, 0, 0, 170});
        text(f.weather, Vector2{x, y}, ws, kText);
    }
}

}  // namespace core
