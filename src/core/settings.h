#pragma once

#include "core/controls.h"

#include <string>

namespace core {

// Réglages du joueur (menu Paramètres), gardés dans saves/settings.ini.
// Les options de la ligne de commande (--no-vsync, --no-aa) passent devant ;
// en capture (--screenshot, --record), ce fichier n'est ni lu ni écrit, pour
// des images reproductibles.
struct Settings {
    // Affichage.
    bool fullscreen = false;      // plein écran sans bordure (sinon fenêtré)
    int windowWidth = 1280;       // taille de la fenêtre en mode fenêtré
    int windowHeight = 720;
    bool maximized = false;       // fenêtre agrandie (bouton Agrandir de Windows), gardée d'une partie à l'autre
    bool vsync = true;            // synchro verticale
    int fpsLimit = 0;             // images par seconde au plus ; 0 = sans limite
    bool antialias = true;        // MSAA 4x (au lancement) + bords adoucis (de suite)
    // Interface.
    bool showMinimap = true;
    bool showDebug = false;       // infos techniques en haut à gauche
    int villagersShown = 16;      // habitants dessinés (les plus proches) : 8, 16 ou 24
    // Son (pour cent, par pas de 10) : général, puis musique, effets,
    // ambiance, créatures (squelettes, loups, araignées).
    int masterVolume = 80;
    int musicVolume = 70;
    int effectsVolume = 80;
    int ambienceVolume = 70;
    int creaturesVolume = 80;

    Controls controls;

    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

}  // namespace core
