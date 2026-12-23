#include "core/controls.h"

#include "core/ini_file.h"

#include <raylib.h>

#include <cctype>
#include <cmath>
#include <sstream>

// GLFW est compilé dans raylib : son nom de touche suit la disposition du
// clavier (KEY_W donne « z » sur un clavier AZERTY).
extern "C" const char* glfwGetKeyName(int key, int scancode);

namespace core {

namespace {

struct ActionInfo {
    const char* id;
    const char* name;
    int keys[Controls::kSlots];
};

// Touches par défaut : place sur le clavier (ZQSD en AZERTY = WASD en QWERTY).
constexpr ActionInfo kActions[Controls::kActionCount] = {
    {"forward", "Avancer", {KEY_W, KEY_UP}},
    {"back", "Reculer", {KEY_S, KEY_DOWN}},
    {"left", "Aller à gauche", {KEY_A, KEY_LEFT}},
    {"right", "Aller à droite", {KEY_D, KEY_RIGHT}},
    {"run", "Courir", {KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT}},
    {"jump", "Sauter", {KEY_SPACE, 0}},
    {"map", "Carte", {KEY_SEMICOLON, 0}},   // touche M en AZERTY
    {"minimap", "Mini-carte", {KEY_N, 0}},
    {"lantern", "Lanterne", {KEY_L, 0}},
    {"map_center", "Carte : revenir sur soi", {KEY_SPACE, 0}},
    {"interact", "Interagir (barque, cheval...)", {KEY_E, 0}},
    {"call_horse", "Appeler son cheval", {KEY_H, 0}},
    {"inventory", "Inventaire", {KEY_I, 0}},
    {"journal", "Journal des quêtes", {KEY_J, 0}},
    {"guide", "Montrer la direction", {KEY_G, 0}},
    {"quick1", "Raccourci 1", {KEY_ONE, KEY_KP_1}},
    {"quick2", "Raccourci 2", {KEY_TWO, KEY_KP_2}},
    {"quick3", "Raccourci 3", {KEY_THREE, KEY_KP_3}},
    {"quick4", "Raccourci 4", {KEY_FOUR, KEY_KP_4}},
    {"attack", "Attaquer", {Controls::kMouseBase + MOUSE_BUTTON_LEFT, 0}},
    {"block", "Parer (bouclier)", {Controls::kMouseBase + MOUSE_BUTTON_RIGHT, 0}},
    {"dodge", "Esquiver", {KEY_LEFT_CONTROL, 0}},
    {"bell", "Sonner la cloche à main", {KEY_F, 0}},
};

const ActionInfo& info(Action action) { return kActions[static_cast<int>(action)]; }

}  // namespace

void Controls::resetKeys() {
    for (int a = 0; a < kActionCount; ++a) {
        for (int s = 0; s < kSlots; ++s) keys[static_cast<size_t>(a)][static_cast<size_t>(s)] = kActions[a].keys[s];
    }
}

bool Controls::down(Action action) const {
    for (const int key : keys[static_cast<size_t>(action)]) {
        if (key == 0) continue;
        if (isMouse(key) ? IsMouseButtonDown(key - kMouseBase) : IsKeyDown(key)) return true;
    }
    return false;
}

bool Controls::pressed(Action action) const {
    for (const int key : keys[static_cast<size_t>(action)]) {
        if (key == 0) continue;
        if (isMouse(key) ? IsMouseButtonPressed(key - kMouseBase) : IsKeyPressed(key)) return true;
    }
    return false;
}

float Controls::wheel() const {
    return GetMouseWheelMove() * wheelSensitivity * (invertWheel ? -1.0f : 1.0f);
}

bool Controls::canShare(Action a, Action b) {
    auto inGame = [](Action x) { return x != Action::Map && x != Action::Minimap && x != Action::MapCenter; };
    return (a == Action::MapCenter && inGame(b)) || (b == Action::MapCenter && inGame(a));
}

Action Controls::unbind(int key, Action target) {
    Action owner = Action::Count;
    for (int a = 0; a < kActionCount; ++a) {
        if (canShare(static_cast<Action>(a), target)) continue;
        for (int& k : keys[static_cast<size_t>(a)]) {
            if (k == key) {
                k = 0;
                owner = static_cast<Action>(a);
            }
        }
    }
    return owner;
}

void Controls::read(const IniFile& ini) {
    for (int a = 0; a < kActionCount; ++a) {
        float codes[kSlots] = {};
        const int n = ini.numbers("controls", kActions[a].id, codes, kSlots);
        if (n == 0) continue;   // absente : touches par défaut
        for (int s = 0; s < kSlots; ++s) {
            keys[static_cast<size_t>(a)][static_cast<size_t>(s)] = s < n ? static_cast<int>(codes[s]) : 0;
        }
    }
    wheelSensitivity = ini.number("controls", "wheel_sensitivity", wheelSensitivity);
    if (!(wheelSensitivity >= 0.25f && wheelSensitivity <= 3.0f)) wheelSensitivity = 1.0f;
    invertWheel = ini.flag("controls", "invert_wheel", invertWheel);
}

std::string Controls::write() const {
    std::ostringstream out;
    out << "[controls]\n";
    out << "# Codes de touches raylib (place sur un clavier QWERTY), deux par action ;\n";
    out << "# 0 = aucune. Le nom de la touche sur votre clavier suit le #.\n";
    for (int a = 0; a < kActionCount; ++a) {
        const auto& k = keys[static_cast<size_t>(a)];
        out << kActions[a].id << " = " << k[0] << " " << k[1] << "   # " << (k[0] ? keyName(k[0]) : "-") << " / "
            << (k[1] ? keyName(k[1]) : "-") << "\n";
    }
    out << "wheel_sensitivity = " << wheelSensitivity << "\n";
    out << "invert_wheel = " << (invertWheel ? "oui" : "non") << "\n";
    return out.str();
}

const char* Controls::actionName(Action action) { return info(action).name; }

std::string Controls::keyName(int key) {
    if (isMouse(key)) {
        switch (key - kMouseBase) {
            case MOUSE_BUTTON_LEFT: return "Clic gauche";
            case MOUSE_BUTTON_RIGHT: return "Clic droit";
            case MOUSE_BUTTON_MIDDLE: return "Clic milieu";
            default: return "Bouton souris " + std::to_string(key - kMouseBase + 1);
        }
    }
    switch (key) {
        case 0: return "-";
        case KEY_SPACE: return "Espace";
        case KEY_ESCAPE: return "Échap";
        case KEY_ENTER: return "Entrée";
        case KEY_TAB: return "Tab";
        case KEY_BACKSPACE: return "Retour arrière";
        case KEY_INSERT: return "Inser";
        case KEY_DELETE: return "Suppr";
        case KEY_RIGHT: return "Droite";
        case KEY_LEFT: return "Gauche";
        case KEY_DOWN: return "Bas";
        case KEY_UP: return "Haut";
        case KEY_PAGE_UP: return "Page haut";
        case KEY_PAGE_DOWN: return "Page bas";
        case KEY_HOME: return "Début";
        case KEY_END: return "Fin";
        case KEY_CAPS_LOCK: return "Verr. maj";
        case KEY_LEFT_SHIFT: return "Maj gauche";
        case KEY_RIGHT_SHIFT: return "Maj droite";
        case KEY_LEFT_CONTROL: return "Ctrl gauche";
        case KEY_RIGHT_CONTROL: return "Ctrl droite";
        case KEY_LEFT_ALT: return "Alt";
        case KEY_RIGHT_ALT: return "Alt Gr";
        case KEY_KP_ENTER: return "Entrée (pavé)";
        default: break;
    }
    if (key >= KEY_F1 && key <= KEY_F12) return "F" + std::to_string(key - KEY_F1 + 1);
    if (key >= KEY_KP_0 && key <= KEY_KP_9) return std::to_string(key - KEY_KP_0) + " (pavé)";
    // Rangée des chiffres : le chiffre gravé sur la touche (en AZERTY, GLFW
    // donnerait le caractère sans Maj : & é " '...).
    if (key >= KEY_ZERO && key <= KEY_NINE) return std::to_string(key - KEY_ZERO);
    // Touche imprimable : nom selon la disposition du clavier, en majuscule.
    if (const char* name = glfwGetKeyName(key, 0)) {
        std::string s = name;
        if (s.size() == 1) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
        return s;
    }
    return "Touche " + std::to_string(key);
}

}  // namespace core
