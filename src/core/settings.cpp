#include "core/settings.h"

#include "core/ini_file.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace core {

bool Settings::load(const std::string& path) {
    IniFile ini;
    if (!ini.load(path)) return false;
    fullscreen = ini.text("display", "mode", fullscreen ? "fullscreen" : "windowed") == "fullscreen";
    float size[2] = {static_cast<float>(windowWidth), static_cast<float>(windowHeight)};
    if (ini.numbers("display", "window_size", size, 2) == 2) {
        windowWidth = std::clamp(static_cast<int>(size[0]), 640, 7680);
        windowHeight = std::clamp(static_cast<int>(size[1]), 360, 4320);
    }
    maximized = ini.flag("display", "maximized", maximized);
    vsync = ini.flag("display", "vsync", vsync);
    fpsLimit = std::clamp(static_cast<int>(ini.number("display", "fps_limit", static_cast<float>(fpsLimit))), 0, 1000);
    antialias = ini.flag("display", "antialias", antialias);
    showMinimap = ini.flag("interface", "minimap", showMinimap);
    showDebug = ini.flag("interface", "debug_info", showDebug);
    villagersShown = std::clamp(static_cast<int>(ini.number("display", "villagers_shown", static_cast<float>(villagersShown))) / 8 * 8, 8, 24);
    auto volume = [&](const char* key, int fallback) {
        return std::clamp(static_cast<int>(ini.number("sound", key, static_cast<float>(fallback))), 0, 100);
    };
    masterVolume = volume("master", masterVolume);
    musicVolume = volume("music", musicVolume);
    effectsVolume = volume("effects", effectsVolume);
    ambienceVolume = volume("ambience", ambienceVolume);
    creaturesVolume = volume("creatures", creaturesVolume);
    controls.read(ini);
    return true;
}

bool Settings::save(const std::string& path) const {
    std::error_code ignored;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ignored);
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << "# Réglages du jeu (menu Échap > Paramètres), réécrits par le jeu.\n\n";
    out << "[display]\n";
    out << "# windowed (fenêtré) ou fullscreen (plein écran sans bordure)\n";
    out << "mode = " << (fullscreen ? "fullscreen" : "windowed") << "\n";
    out << "window_size = " << windowWidth << " " << windowHeight << "\n";
    out << "# fenêtre agrandie (bouton Agrandir) ; F11 ou Alt+Entrée : plein écran\n";
    out << "maximized = " << (maximized ? "oui" : "non") << "\n";
    out << "vsync = " << (vsync ? "oui" : "non") << "\n";
    out << "# images par seconde au plus (0 = sans limite)\n";
    out << "fps_limit = " << fpsLimit << "\n";
    out << "# MSAA 4x (pris en compte au lancement) et bords des glyphes adoucis\n";
    out << "antialias = " << (antialias ? "oui" : "non") << "\n";
    out << "# habitants dessinés à l'écran (les plus proches) : 8, 16 ou 24\n";
    out << "villagers_shown = " << villagersShown << "\n\n";
    out << "[interface]\n";
    out << "minimap = " << (showMinimap ? "oui" : "non") << "\n";
    out << "debug_info = " << (showDebug ? "oui" : "non") << "\n\n";
    out << "[sound]\n";
    out << "# volumes en pour cent (0 à 100) : général, puis musique, effets, ambiance, créatures\n";
    out << "master = " << masterVolume << "\n";
    out << "music = " << musicVolume << "\n";
    out << "effects = " << effectsVolume << "\n";
    out << "ambience = " << ambienceVolume << "\n";
    out << "creatures = " << creaturesVolume << "\n\n";
    out << controls.write();
    return static_cast<bool>(out);
}

}  // namespace core
