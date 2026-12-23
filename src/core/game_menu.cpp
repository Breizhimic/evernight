#include "core/game_menu.h"

#include "core/save_game.h"
#include "core/ui_common.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace core {

namespace {

const Color kTextSelected{250, 238, 210, 255};
const Color kValue{190, 176, 150, 255};
const Color kValueSelected{236, 210, 146, 255};
const Color kDisabled{112, 106, 98, 255};

struct Size {
    int w, h;
};
constexpr Size kSizes[] = {{1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
constexpr int kFpsChoices[] = {0, 30, 60, 120, 144, 240};

// Tailles de fenêtre proposées : celles qui tiennent dans l'écran.
std::vector<Size> windowSizes() {
    const int m = GetCurrentMonitor();
    const int mw = GetMonitorWidth(m), mh = GetMonitorHeight(m);
    std::vector<Size> out;
    for (const Size& s : kSizes) {
        if (mw <= 0 || (s.w <= mw && s.h <= mh)) out.push_back(s);
    }
    if (out.empty()) out.push_back(kSizes[0]);
    return out;
}

const char* yesNo(bool v) { return v ? "Oui" : "Non"; }

std::string fpsText(int fps) { return fps == 0 ? "Sans limite" : std::to_string(fps); }

const char* pageTitle(GameMenu::Page page) {
    switch (page) {
        case GameMenu::Page::Title: return "";
        case GameMenu::Page::Main: return "Pause";
        case GameMenu::Page::Settings: return "Paramètres";
        case GameMenu::Page::Graphics: return "Graphismes";
        case GameMenu::Page::Sound: return "Son";
        case GameMenu::Page::Controls: return "Commandes";
        case GameMenu::Page::Save: return "Sauvegarder";
        case GameMenu::Page::Load: return "Charger";
    }
    return "";
}

bool slotPage(GameMenu::Page page) { return page == GameMenu::Page::Save || page == GameMenu::Page::Load; }

// « 12 min », « 1 h 05 ».
std::string playTimeText(float seconds) {
    const int minutes = static_cast<int>(seconds / 60.0f);
    char buf[32];
    if (minutes < 60) std::snprintf(buf, sizeof(buf), "%d min", minutes);
    else std::snprintf(buf, sizeof(buf), "%d h %02d", minutes / 60, minutes % 60);
    return buf;
}

// « 30/11 21:05 » (heure locale).
std::string dateText(long long date) {
    const std::time_t t = static_cast<std::time_t>(date);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &t) != 0) return "";
#else
    if (localtime_r(&t, &local) == nullptr) return "";
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%d/%m %H:%M", &local);
    return buf;
}

}  // namespace

bool GameMenu::load(const std::string& fontPath) {
    font_ = loadUiFont(fontPath);
    if (font_.texture.id == 0) return false;
    // Grand titre : capitales seulement, rendues plus grandes (nettes en 1080p).
    std::vector<int> capitals;
    for (int c = 'A'; c <= 'Z'; ++c) capitals.push_back(c);
    capitals.push_back(' ');
    titleFont_ = LoadFontEx(fontPath.c_str(), 128, capitals.data(), static_cast<int>(capitals.size()));
    if (titleFont_.texture.id != 0) {
        GenTextureMipmaps(&titleFont_.texture);
        SetTextureFilter(titleFont_.texture, TEXTURE_FILTER_TRILINEAR);
    }
    return true;
}

void GameMenu::unload() {
    if (font_.texture.id != 0) UnloadFont(font_);
    if (titleFont_.texture.id != 0) UnloadFont(titleFont_);
    font_ = Font{};
    titleFont_ = Font{};
}

void GameMenu::open(Page page) {
    open_ = true;
    title_ = false;
    goTo(page);
}

void GameMenu::openTitle() {
    open_ = true;
    title_ = true;
    goTo(Page::Title);
}

void GameMenu::goTo(Page page) {
    page_ = page;
    selected_ = 0;
    lastMouse_ = GetMousePosition();   // immobile, elle ne choisit pas la ligne qui s'ouvre sous elle
    slot_ = 0;
    capturing_ = false;
    note_.clear();
    pendingSlot_ = -1;
    if (page == Page::Main || page == Page::Title || slotPage(page)) refreshSlots();
    // Titre sans partie à continuer : sur Nouvelle partie.
    if (page == Page::Title && std::none_of(slots_.begin(), slots_.end(), [](const SlotInfo& s) { return s.used && !s.otherMap; })) selected_ = 1;
    // Charger : la partie la plus récente de cette carte est choisie (la
    // page commence par l'automatique : ligne n° = emplacement).
    if (page == Page::Load) {
        long long newest = -1;
        for (size_t slot = 0; slot < slots_.size(); ++slot) {
            if (slots_[slot].used && !slots_[slot].otherMap && slots_[slot].date > newest) {
                newest = slots_[slot].date;
                selected_ = slot;
            }
        }
    }
}

void GameMenu::refreshSlots() {
    slots_.assign(static_cast<size_t>(SaveGame::kSlots) + 1, SlotInfo{});
    for (int slot = 0; slot <= SaveGame::kSlots; ++slot) {
        SaveGame s;
        if (!s.read(saveSlotPath(slot))) continue;
        SlotInfo& info = slots_[static_cast<size_t>(slot)];
        info.used = true;
        info.otherMap = s.map != map_;
        info.date = s.date;
        info.summary = (info.otherMap ? "autre carte" : (s.place.empty() ? "dans la nature" : s.place)) + "  ·  " +
                       playTimeText(s.playTime) + "  ·  " + dateText(s.date);
    }
}

void GameMenu::saveDone(bool ok) {
    refreshSlots();
    note_ = ok ? "Partie sauvegardée." : "La partie n'a pas pu être écrite.";
}

void GameMenu::back() {
    switch (page_) {
        case Page::Title:
            break;   // écran titre : rien à fermer
        case Page::Main:
            open_ = false;
            break;
        case Page::Settings:
            goTo(title_ ? Page::Title : Page::Main);
            selected_ = title_ ? 3 : 5;   // « Paramètres »
            break;
        case Page::Save:
            goTo(Page::Main);
            selected_ = 3;   // « Sauvegarder »
            break;
        case Page::Load:
            goTo(title_ ? Page::Title : Page::Main);
            selected_ = title_ ? 2 : 4;   // « Charger »
            break;
        case Page::Graphics:
            goTo(Page::Settings);
            break;
        case Page::Sound:
            goTo(Page::Settings);
            selected_ = 1;
            break;
        case Page::Controls:
            goTo(Page::Settings);
            selected_ = 2;
            break;
    }
}

std::vector<GameMenu::Item> GameMenu::items(const Settings& s) const {
    std::vector<Item> list;
    auto add = [&](Id id, const std::string& label, const std::string& value = "", bool choice = false, bool enabled = true) {
        Item it{id, label, value, enabled, choice, -1, -1};
        list.push_back(it);
    };
    auto slotInfo = [&](int slot) { return static_cast<size_t>(slot) < slots_.size() ? slots_[static_cast<size_t>(slot)] : SlotInfo{}; };
    switch (page_) {
        case Page::Title: {
            // Continuer : la partie la plus récente de cette carte (résumé en valeur).
            int newest = -1;
            for (size_t slot = 0; slot < slots_.size(); ++slot) {
                const SlotInfo& info = slots_[slot];
                if (info.used && !info.otherMap && (newest < 0 || info.date > slots_[static_cast<size_t>(newest)].date)) newest = static_cast<int>(slot);
            }
            Item cont{Id::Continue, "Continuer", newest >= 0 ? slots_[static_cast<size_t>(newest)].summary : "", newest >= 0, false, -1, newest};
            list.push_back(cont);
            add(Id::NewGame, "Nouvelle partie");
            add(Id::LoadMenu, "Charger", "", false, newest >= 0);
            add(Id::Settings, "Paramètres");
            add(Id::Quit, "Quitter");
            break;
        }
        case Page::Main: {
            bool anySave = false;
            for (const SlotInfo& info : slots_) anySave = anySave || (info.used && !info.otherMap);
            add(Id::Resume, "Reprendre");
            add(Id::Map, "Carte");
            add(Id::Inventory, "Inventaire");
            add(Id::SaveMenu, "Sauvegarder", "", false, !map_.empty());
            add(Id::LoadMenu, "Charger", "", false, anySave);
            add(Id::Settings, "Paramètres");
            add(Id::Quit, "Quitter");
            break;
        }
        case Page::Save:
        case Page::Load: {
            const bool saving = page_ == Page::Save;
            for (int slot = saving ? 1 : 0; slot <= SaveGame::kSlots; ++slot) {
                const SlotInfo info = slotInfo(slot);
                Item it{saving ? Id::SaveSlot : Id::LoadSlot, slot == 0 ? "Automatique" : "Partie " + std::to_string(slot),
                        info.used ? info.summary : "vide", saving || (info.used && !info.otherMap), false, -1, slot};
                list.push_back(it);
            }
            add(Id::Back, "Retour");
            break;
        }
        case Page::Settings:
            add(Id::Graphics, "Graphismes");
            add(Id::Sound, "Son");
            add(Id::Controls, "Commandes");
            add(Id::Back, "Retour");
            break;
        case Page::Sound: {
            auto percent = [](int v) { return v == 0 ? std::string("Coupé") : std::to_string(v) + " %"; };
            add(Id::MasterVolume, "Volume général", percent(s.masterVolume), true);
            add(Id::MusicVolume, "Musique", percent(s.musicVolume), true);
            add(Id::EffectsVolume, "Effets (pas, coups...)", percent(s.effectsVolume), true);
            add(Id::AmbienceVolume, "Ambiance (nuit, vent, eau)", percent(s.ambienceVolume), true);
            add(Id::CreaturesVolume, "Créatures (squelettes, loups...)", percent(s.creaturesVolume), true);
            add(Id::Back, "Retour");
            break;
        }
        case Page::Graphics: {
            add(Id::Display, "Affichage", s.fullscreen ? "Plein écran" : "Fenêtré", true);
            const std::string size = s.fullscreen ? "écran entier"
                                                  : std::to_string(s.windowWidth) + " × " + std::to_string(s.windowHeight);
            add(Id::Resolution, "Taille de la fenêtre", size, true, !s.fullscreen);
            add(Id::VSync, "Synchro verticale", yesNo(s.vsync), true);
            add(Id::FpsLimit, "Images par seconde (max)", fpsText(s.fpsLimit), true);
            add(Id::Antialias, "Anticrénelage", yesNo(s.antialias), true);
            add(Id::VillagersShown, "Habitants affichés", std::to_string(s.villagersShown), true);
            add(Id::Minimap, "Mini-carte", yesNo(s.showMinimap), true);
            add(Id::Debug, "Infos techniques", yesNo(s.showDebug), true);
            add(Id::Back, "Retour");
            break;
        }
        case Page::Controls: {
            for (int a = 0; a < Controls::kActionCount; ++a) {
                Item it{Id::Key, Controls::actionName(static_cast<Action>(a)), "", true, false, a};
                list.push_back(it);
            }
            char sens[32];
            std::snprintf(sens, sizeof(sens), "× %.2f", static_cast<double>(s.controls.wheelSensitivity));
            std::string sensText = sens;
            std::replace(sensText.begin(), sensText.end(), '.', ',');
            add(Id::WheelSensitivity, "Molette : sensibilité du zoom", sensText, true);
            add(Id::InvertWheel, "Molette : sens inversé", yesNo(s.controls.invertWheel), true);
            add(Id::ResetKeys, "Touches par défaut");
            add(Id::Back, "Retour");
            break;
        }
    }
    return list;
}

GameMenu::Layout GameMenu::layout(size_t count) const {
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    Layout l{};
    const bool controls = page_ == Page::Controls;
    // Tailles en points d'un écran de 720 de haut, mises à l'échelle.
    const float rowH = controls ? 29.0f : (slotPage(page_) ? 40.0f : 36.0f);
    const float top = page_ == Page::Title ? 24.0f : 74.0f;   // écran titre : pas de titre dans le cadre
    const float total = top + 4.0f + rowH * static_cast<float>(count) + 86.0f;
    // Échelle de l'écran, réduite si le panneau dépasserait (page Commandes :
    // plus de 20 lignes) : il garde une marge de 3 % en haut et en bas.
    l.scale = std::min(std::max(0.75f, sh / 720.0f), 0.94f * sh / total);
    l.w = (controls ? 660.0f : (slotPage(page_) ? 760.0f : (page_ == Page::Title ? 700.0f : 540.0f))) * l.scale;   // titre : résumé de la partie à côté de « Continuer »
    l.rowH = rowH * l.scale;
    const float h = total * l.scale;
    l.x = std::round(0.5f * (sw - l.w));
    l.y = std::round(0.5f * (sh - h));
    if (page_ == Page::Title) l.y = std::round(std::max(l.y, 0.47f * sh));   // sous le grand titre
    l.titleY = l.y + 18.0f * l.scale;
    l.listY = l.y + top * l.scale;   // en points d'écran de 720, comme le reste
    return l;
}

namespace {
// Cases des deux touches d'une ligne de touches.
Rectangle keyBox(const Rectangle& row, float scale, int slot) {
    const float w = 136.0f * scale, gap = 10.0f * scale, h = row.height - 6.0f * scale;
    const float right = row.x + row.width - 8.0f * scale;
    const float x = right - w - static_cast<float>(1 - slot) * (w + gap);
    return Rectangle{x, row.y + 3.0f * scale, w, h};
}
}  // namespace

int GameMenu::slotAt(const Layout& l, size_t row, Vector2 mouse) const {
    for (int slot = 0; slot < Controls::kSlots; ++slot) {
        if (CheckCollisionPointRec(mouse, keyBox(l.row(row), l.scale, slot))) return slot;
    }
    return -1;
}

GameMenu::Command GameMenu::activate(const Item& item, Settings& s, int direction) {
    constexpr int kQuitPending = 1000;   // pendingSlot_ : aucun emplacement, Quitter
    switch (item.id) {
        case Id::Continue:
            if (!item.enabled) {
                note_ = "Aucune partie sauvegardée.";
                return Command::None;
            }
            commandSlot_ = item.slot;
            close();
            return Command::Continue;
        case Id::NewGame:
            // Elle écrasera la sauvegarde automatique : une 2e validation.
            if (!slots_.empty() && slots_[0].used && pendingSlot_ != 0) {
                pendingSlot_ = 0;
                note_ = "Elle remplacera la sauvegarde automatique. Commencer ?   Entrée : oui   ·   Échap : non";
                return Command::None;
            }
            close();
            return Command::NewGame;
        case Id::Resume:
            open_ = false;
            return Command::Resume;
        case Id::Map:
            open_ = false;
            return Command::OpenMap;
        case Id::Inventory:
            open_ = false;
            return Command::OpenInventory;
        case Id::SaveMenu:
            if (!item.enabled) {
                note_ = "Pas de sauvegarde sur l'île de test.";
                return Command::None;
            }
            goTo(Page::Save);
            return Command::None;
        case Id::LoadMenu:
            if (!item.enabled) {
                note_ = "Aucune partie sauvegardée.";
                return Command::None;
            }
            goTo(Page::Load);
            return Command::None;
        case Id::SaveSlot: {
            // Emplacement occupé : une 2e validation l'écrase.
            const bool used = static_cast<size_t>(item.slot) < slots_.size() && slots_[static_cast<size_t>(item.slot)].used;
            if (used && pendingSlot_ != item.slot) {
                pendingSlot_ = item.slot;
                note_ = "Écraser « " + item.label + " » ?   Entrée : oui   ·   Échap : non";
                return Command::None;
            }
            pendingSlot_ = -1;
            commandSlot_ = item.slot;
            return Command::SaveGame;
        }
        case Id::LoadSlot:
            if (!item.enabled) {
                note_ = item.value == "vide" ? "Emplacement vide." : "Partie d'une autre carte.";
                return Command::None;
            }
            // Le jeu en cours depuis la dernière sauvegarde serait perdu : une
            // 2e validation charge (pas depuis l'écran titre : rien à perdre).
            if (!title_ && pendingSlot_ != item.slot) {
                pendingSlot_ = item.slot;
                note_ = "Charger ? Ce qui n'est pas sauvegardé sera perdu.   Entrée : oui";
                return Command::None;
            }
            pendingSlot_ = -1;
            commandSlot_ = item.slot;
            close();
            return Command::LoadGame;
        case Id::Settings:
            goTo(Page::Settings);
            return Command::None;
        case Id::Quit:
            if (quitLoses && pendingSlot_ != kQuitPending) {
                pendingSlot_ = kQuitPending;
                note_ = "En danger, la partie ne se sauvegarde pas seule. Quitter ?   Entrée : oui   ·   Échap : non";
                return Command::None;
            }
            return Command::Quit;
        case Id::Graphics:
            goTo(Page::Graphics);
            return Command::None;
        case Id::Sound:
            goTo(Page::Sound);
            return Command::None;
        case Id::VillagersShown:   // 8, 16, 24 (en boucle) : les plus proches du centre de l'écran
            s.villagersShown = (s.villagersShown / 8 - 1 + direction + 3) % 3 * 8 + 8;
            return Command::SettingsChanged;
        case Id::MasterVolume:
        case Id::MusicVolume:
        case Id::EffectsVolume:
        case Id::AmbienceVolume:
        case Id::CreaturesVolume: {
            // Par pas de 10 %, de 0 (coupé) à 100 ; s'arrête aux bouts.
            int& v = item.id == Id::MasterVolume     ? s.masterVolume
                     : item.id == Id::MusicVolume    ? s.musicVolume
                     : item.id == Id::EffectsVolume  ? s.effectsVolume
                     : item.id == Id::AmbienceVolume ? s.ambienceVolume
                                                     : s.creaturesVolume;
            v = std::clamp(v + 10 * direction, 0, 100);
            return Command::SettingsChanged;
        }
        case Id::Controls:
            goTo(Page::Controls);
            return Command::None;
        case Id::Back:
            back();
            return Command::None;
        case Id::Display:
            s.fullscreen = !s.fullscreen;
            return Command::SettingsChanged;
        case Id::Resolution: {
            if (s.fullscreen) {
                note_ = "En plein écran, le jeu prend tout l'écran.";
                return Command::None;
            }
            const std::vector<Size> sizes = windowSizes();
            int i = -1;
            for (size_t k = 0; k < sizes.size(); ++k) {
                if (sizes[k].w == s.windowWidth && sizes[k].h == s.windowHeight) i = static_cast<int>(k);
            }
            const int n = static_cast<int>(sizes.size());
            i = i < 0 ? 0 : (i + direction + n) % n;
            s.windowWidth = sizes[static_cast<size_t>(i)].w;
            s.windowHeight = sizes[static_cast<size_t>(i)].h;
            return Command::SettingsChanged;
        }
        case Id::VSync:
            s.vsync = !s.vsync;
            return Command::SettingsChanged;
        case Id::FpsLimit: {
            constexpr int n = static_cast<int>(sizeof(kFpsChoices) / sizeof(kFpsChoices[0]));
            int i = 0;
            for (int k = 0; k < n; ++k) {
                if (kFpsChoices[k] == s.fpsLimit) i = k;
            }
            s.fpsLimit = kFpsChoices[(i + direction + n) % n];
            return Command::SettingsChanged;
        }
        case Id::Antialias:
            s.antialias = !s.antialias;
            note_ = s.antialias != msaaActive_ ? "Bords adoucis : tout de suite ; MSAA : au prochain lancement." : "";
            return Command::SettingsChanged;
        case Id::Minimap:
            s.showMinimap = !s.showMinimap;
            return Command::SettingsChanged;
        case Id::Debug:
            s.showDebug = !s.showDebug;
            return Command::SettingsChanged;
        case Id::Key:
            capturing_ = true;
            note_.clear();
            return Command::None;
        case Id::WheelSensitivity: {
            const float v = std::round((s.controls.wheelSensitivity + 0.25f * static_cast<float>(direction)) * 4.0f) / 4.0f;
            s.controls.wheelSensitivity = std::clamp(v, 0.25f, 3.0f);
            return Command::SettingsChanged;
        }
        case Id::InvertWheel:
            s.controls.invertWheel = !s.controls.invertWheel;
            return Command::SettingsChanged;
        case Id::ResetKeys:
            s.controls.resetKeys();
            note_ = "Touches par défaut remises.";
            return Command::SettingsChanged;
    }
    return Command::None;
}

GameMenu::Command GameMenu::update(Settings& s) {
    if (!open_) return Command::None;
    std::vector<Item> list = items(s);
    if (list.empty()) return Command::None;
    selected_ = std::min(selected_, list.size() - 1);
    const Layout l = layout(list.size());

    // Attente d'une touche à assigner.
    if (capturing_) {
        const Item& it = list[selected_];
        const auto action = static_cast<Action>(it.action);
        auto& slot = s.controls.keys[static_cast<size_t>(it.action)][static_cast<size_t>(slot_)];
        // Un bouton de la souris compte comme une touche (Attaquer : clic gauche).
        int pressedKey = GetKeyPressed();
        for (int b = MOUSE_BUTTON_LEFT; b <= MOUSE_BUTTON_BACK && pressedKey == 0; ++b) {
            if (IsMouseButtonPressed(b)) pressedKey = Controls::kMouseBase + b;
        }
        for (int key = pressedKey; key != 0; key = GetKeyPressed()) {
            capturing_ = false;
            if (key == KEY_ESCAPE) return Command::None;
            if (key == KEY_BACKSPACE || key == KEY_DELETE) {
                slot = 0;
                note_ = "Touche effacée.";
                return Command::SettingsChanged;
            }
            // Touches de développement et plein écran (App::update) : fixes, elles feraient les deux.
            if (key == KEY_R || key == KEY_T || key == KEY_V || (key >= KEY_F2 && key <= KEY_F5) || key == KEY_F11) {
                note_ = "« " + Controls::keyName(key) + " » est une touche réservée.";
                return Command::None;
            }
            const Action owner = s.controls.unbind(key, action);
            slot = key;
            if (owner != Action::Count && owner != action) {
                note_ = "« " + Controls::keyName(key) + " » retirée de « " + Controls::actionName(owner) + " ».";
            }
            return Command::SettingsChanged;
        }
        return Command::None;
    }

    // Confirmation en attente (écraser, charger) : Échap l'annule ; changer de
    // ligne aussi.
    if (pendingSlot_ >= 0 && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE))) {
        pendingSlot_ = -1;
        note_.clear();
        sound(Sfx::UiBack);
        return Command::None;
    }
    const size_t before = selected_;

    // Souris : survol (quand elle bouge, ou qu'on clique), clic.
    const Vector2 mouse = GetMousePosition();
    const bool moved = mouse.x != lastMouse_.x || mouse.y != lastMouse_.y;
    lastMouse_ = mouse;
    int hovered = -1;
    for (size_t i = 0; i < list.size(); ++i) {
        if (CheckCollisionPointRec(mouse, l.row(i))) hovered = static_cast<int>(i);
    }
    if (hovered >= 0 && (moved || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) {
        selected_ = static_cast<size_t>(hovered);
        if (list[selected_].action >= 0) {
            const int slot = slotAt(l, selected_, mouse);
            if (slot >= 0) slot_ = slot;
        }
    }

    // Clavier.
    auto hit = [](int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); };
    const size_t n = list.size();
    if (hit(KEY_UP) || s.controls.pressed(Action::Forward)) {
        selected_ = (selected_ + n - 1) % n;
        note_.clear();
    }
    if (hit(KEY_DOWN) || s.controls.pressed(Action::Back)) {
        selected_ = (selected_ + 1) % n;
        note_.clear();
    }
    if (selected_ != before && pendingSlot_ >= 0) {
        pendingSlot_ = -1;
        note_.clear();
    }
    const Item item = list[selected_];
    if (selected_ != before) sound(Sfx::UiMove, 0.35f);
    // Valider : son de choix (grisé : refus) ; changer une valeur : un tic.
    auto press = [&](int direction, bool value) {
        if (!item.enabled && !value) sound(Sfx::UiError, 0.45f);
        else sound(value ? Sfx::UiMove : Sfx::UiSelect, value ? 0.45f : 0.5f);
        return activate(item, s, direction);
    };
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE)) {
        if (page_ != Page::Title) sound(Sfx::UiBack);
        back();
        return open_ ? Command::None : Command::Resume;
    }
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT)) return press(+1, false);   // grisé : un message
    const bool left = hit(KEY_LEFT) || s.controls.pressed(Action::Left);
    const bool right = hit(KEY_RIGHT) || s.controls.pressed(Action::Right);
    if (left || right) {
        if (item.action >= 0) slot_ = left ? 0 : 1;
        else if (item.choice) return press(left ? -1 : +1, true);
    }
    if (hovered >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (item.action >= 0) {
            const int slot = slotAt(l, selected_, mouse);
            if (slot < 0) return Command::None;
            slot_ = slot;
        }
        return press(+1, item.choice);
    }
    if (hovered >= 0 && item.choice && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) return press(-1, true);
    return Command::None;
}

void GameMenu::text(const std::string& s, Vector2 at, float size, Color color) const {
    DrawTextEx(font_, s.c_str(), Vector2{std::round(at.x), std::round(at.y)}, size, 0.0f, color);
}

float GameMenu::measure(const std::string& s, float size) const {
    return MeasureTextEx(font_, s.c_str(), size, 0.0f).x;
}

void GameMenu::drawTitle(float k) const {
    // « EVERNIGHT » en capitales espacées, or pâli, avec une ombre et un
    // halo doux ; un filet à losange dessous.
    const Font& f = titleFont_.texture.id != 0 ? titleFont_ : font_;
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    const std::string title = "EVERNIGHT";
    const float size = 92.0f * k, spacing = 0.32f * size;
    const float w = MeasureTextEx(f, title.c_str(), size, spacing).x;
    const Vector2 at{std::round(0.5f * (sw - w)), std::round(0.2f * sh)};
    for (int r = 3; r >= 1; --r) {   // halo : trois passes décalées, très pâles
        const float d = static_cast<float>(r) * 2.0f * k;
        const Color glow{200, 176, 120, static_cast<unsigned char>(14 * (4 - r))};
        for (const Vector2 o : {Vector2{d, 0.0f}, Vector2{-d, 0.0f}, Vector2{0.0f, d}, Vector2{0.0f, -d}}) {
            DrawTextEx(f, title.c_str(), Vector2{at.x + o.x, at.y + o.y}, size, spacing, glow);
        }
    }
    DrawTextEx(f, title.c_str(), Vector2{at.x + 3.0f * k, at.y + 4.0f * k}, size, spacing, Color{0, 0, 0, 190});
    DrawTextEx(f, title.c_str(), at, size, spacing, kTitle);
    const float ruleY = at.y + size + 18.0f * k, cx = 0.5f * sw, half = 0.5f * w;
    DrawLineEx(Vector2{cx - half, ruleY}, Vector2{cx - 14.0f * k, ruleY}, 1.0f, Color{200, 176, 120, 150});
    DrawLineEx(Vector2{cx + 14.0f * k, ruleY}, Vector2{cx + half, ruleY}, 1.0f, Color{200, 176, 120, 150});
    const float diamond = 16.0f * k;
    text("◆", Vector2{cx - 0.5f * measure("◆", diamond), ruleY - 0.55f * diamond}, diamond, kGold);
}

void GameMenu::draw(const Settings& s) const {
    if (!open_ || font_.texture.id == 0) return;
    const std::vector<Item> list = items(s);
    const Layout l = layout(list.size());
    const float k = l.scale;
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());

    // Voile sur le jeu en pause (plus léger sur l'écran titre : le monde vit
    // derrière), panneau à double cadre.
    const bool titlePage = page_ == Page::Title;
    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Color{3, 5, 8, static_cast<unsigned char>(titlePage ? 110 : 190)});
    if (titlePage) drawTitle(k);
    const float panelH = (l.listY - l.y) + l.rowH * static_cast<float>(list.size()) + 86.0f * k;
    const Rectangle panel{l.x, l.y, l.w, panelH};
    DrawRectangleRec(panel, Color{12, 14, 20, 242});
    DrawRectangleLinesEx(panel, std::max(1.0f, 2.0f * k), kGold);
    DrawRectangleLinesEx(Rectangle{panel.x + 6.0f * k, panel.y + 6.0f * k, panel.width - 12.0f * k, panel.height - 12.0f * k},
                         1.0f, Color{200, 176, 120, 70});

    // Titre et filet (pas sur l'écran titre : le grand titre est au-dessus).
    const float cx = l.x + 0.5f * l.w;
    if (!titlePage) {
        const std::string title = pageTitle(page_);
        const float titleSize = 32.0f * k;
        text(title, Vector2{l.x + 0.5f * (l.w - measure(title, titleSize)), l.titleY}, titleSize, kTitle);
        const float ruleY = l.titleY + titleSize + 10.0f * k;
        DrawLineEx(Vector2{cx - 0.3f * l.w, ruleY}, Vector2{cx - 12.0f * k, ruleY}, 1.0f, Color{200, 176, 120, 140});
        DrawLineEx(Vector2{cx + 12.0f * k, ruleY}, Vector2{cx + 0.3f * l.w, ruleY}, 1.0f, Color{200, 176, 120, 140});
        const float diamond = 14.0f * k;
        text("◆", Vector2{cx - 0.5f * measure("◆", diamond), ruleY - 0.55f * diamond}, diamond, kGold);
    }

    // Lignes.
    const float size = (page_ == Page::Controls ? 19.0f : 22.0f) * k;
    for (size_t i = 0; i < list.size(); ++i) {
        const Item& it = list[i];
        const Rectangle r = l.row(i);
        const bool sel = i == selected_;
        const float ty = r.y + 0.5f * (r.height - size);
        if (sel) {
            DrawRectangleRec(r, Color{200, 176, 120, 34});
            text("▸", Vector2{r.x + 8.0f * k, ty}, size, kGold);
        }
        const Color labelColor = !it.enabled ? kDisabled : (sel ? kTextSelected : kText);
        text(it.label, Vector2{r.x + 30.0f * k, ty}, size, labelColor);

        if (it.action >= 0) {
            // Deux touches.
            for (int slot = 0; slot < Controls::kSlots; ++slot) {
                const Rectangle box = keyBox(r, k, slot);
                const bool active = sel && slot == slot_;
                const int key = s.controls.keys[static_cast<size_t>(it.action)][static_cast<size_t>(slot)];
                DrawRectangleRec(box, active ? Color{200, 176, 120, 40} : Color{0, 0, 0, 90});
                DrawRectangleLinesEx(box, 1.0f, active ? kGold : Color{90, 84, 74, 255});
                std::string name = Controls::keyName(key);
                if (active && capturing_) name = std::fmod(GetTime(), 1.0) < 0.5 ? "…" : "";
                const float ks = 17.0f * k;
                text(name, Vector2{box.x + 0.5f * (box.width - measure(name, ks)), box.y + 0.5f * (box.height - ks)}, ks,
                     key == 0 && !capturing_ ? kDisabled : (active ? kValueSelected : kValue));
            }
            continue;
        }
        if (!it.value.empty()) {
            const std::string v = it.choice && sel && it.enabled ? "◂ " + it.value + " ▸" : it.value;
            const Color vc = !it.enabled ? kDisabled : (sel ? kValueSelected : kValue);
            text(v, Vector2{r.x + r.width - 14.0f * k - measure(v, size), ty}, size, vc);
        }
    }

    // Message, puis aide en bas.
    const float listEnd = l.listY + l.rowH * static_cast<float>(list.size());
    // Taille voulue, ou moins : le texte tient dans le cadre.
    const auto sized = [&](const std::string& s, float size) { return std::min(size * k, size * (l.w - 30.0f * k) / measure(s, size)); };
    if (!note_.empty()) {
        const float ns = sized(note_, 17.0f);
        text(note_, Vector2{cx - 0.5f * measure(note_, ns), listEnd + 14.0f * k}, ns, kNote);
    }
    std::string hint;
    if (capturing_) hint = "Appuyez sur une touche ou un bouton de la souris   ·   Échap : annuler   ·   Suppr : effacer";
    else if (titlePage) hint = "↑↓ choisir   ·   Entrée valider";
    else if (page_ == Page::Main) hint = "↑↓ choisir   ·   Entrée valider   ·   Échap reprendre";
    else if (page_ == Page::Controls) hint = "↑↓ choisir   ·   ←→ 1re / 2e touche   ·   Entrée changer   ·   Échap retour";
    else if (page_ == Page::Save) hint = "↑↓ choisir   ·   Entrée sauvegarder   ·   Échap retour";
    else if (page_ == Page::Load) hint = "↑↓ choisir   ·   Entrée charger   ·   Échap retour";
    else hint = "↑↓ choisir   ·   ←→ changer   ·   Entrée valider   ·   Échap retour";
    const float hs = sized(hint, 15.0f);
    text(hint, Vector2{cx - 0.5f * measure(hint, hs), panel.y + panel.height - 30.0f * k}, hs, kDim);
}

}  // namespace core
