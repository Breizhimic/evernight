#pragma once

#include "core/audio.h"
#include "core/settings.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace core {

// Menu du jeu (touche Échap) : le jeu est en pause derrière.
// Au lancement, écran titre (openTitle) : Continuer (la partie la plus
// récente), Nouvelle partie, Charger, Paramètres, Quitter ; Échap n'y ferme
// rien, Charger et Paramètres y reviennent.
//
//   Reprendre | Carte | Inventaire
//   Sauvegarder > Partie 1 à 3 (lieu, temps de jeu, date ; écraser : confirmer)
//   Charger     > Automatique, Partie 1 à 3 (confirmer : le jeu en cours est perdu)
//   Paramètres > Graphismes (affichage, résolution, synchro, images/s,
//                anticrénelage, mini-carte, infos techniques)
//              > Son (volumes : général, musique, effets, ambiance, créatures)
//              > Commandes (deux touches par action, molette)
//   Quitter
//
// Clavier : flèches (ou les touches d'avancer / reculer) pour choisir,
// Entrée pour valider, gauche / droite pour changer une valeur, Échap pour
// revenir. Souris : survol, clic (clic droit = valeur précédente).
// Les textes utilisent DejaVu Sans Mono (la police par défaut de raylib n'a
// pas d'accents).
class GameMenu {
public:
    enum class Page { Title, Main, Settings, Graphics, Sound, Controls, Save, Load };
    enum class Command { None, Resume, OpenMap, OpenInventory, Quit, SettingsChanged, SaveGame, LoadGame, Continue, NewGame };

    bool load(const std::string& fontPath);
    void unload();

    bool isOpen() const { return open_; }
    void open(Page page = Page::Main);
    void openTitle();                        // écran titre (lancement)
    bool onTitle() const { return open_ && title_; }
    void close() {
        open_ = false;
        title_ = false;
    }
    // Le MSAA ne se change qu'au lancement : le menu le signale.
    void setMsaaActive(bool active) { msaaActive_ = active; }
    // Carte en cours (« tivia ») : les parties d'une autre carte sont grisées ;
    // vide : pas de sauvegarde (île de test).
    void setMap(const std::string& map) { map_ = map; }
    void setAudio(Audio* audio) { audio_ = audio; }   // sons : déplacement, validation, retour, refus
    bool quitLoses = false;   // en danger, quitter ne sauvegarde pas : une 2e validation
    // Après SaveGame / LoadGame : l'emplacement choisi (0 : automatique).
    int commandSlot() const { return commandSlot_; }
    // Résultat d'une sauvegarde demandée (message, liste relue).
    void saveDone(bool ok);
    void notice(const std::string& text) { note_ = text; }   // message sous la liste

    // Clavier et souris ; modifie `settings`. Ne fait rien si fermé.
    Command update(Settings& settings);
    void draw(const Settings& settings) const;

private:
    enum class Id {
        Resume, Map, Inventory, SaveMenu, LoadMenu, Settings, Quit, Graphics, Controls, Back, Continue, NewGame,
        Display, Resolution, VSync, FpsLimit, Antialias, Minimap, Debug, Sound, MasterVolume, MusicVolume, EffectsVolume, AmbienceVolume, CreaturesVolume,
        VillagersShown,
        Key, WheelSensitivity, InvertWheel, ResetKeys, SaveSlot, LoadSlot,
    };
    struct Item {
        Id id;
        std::string label;
        std::string value;    // vide : bouton
        bool enabled = true;
        bool choice = false;  // valeur réglable (gauche / droite)
        int action = -1;      // ligne de touches : numéro de l'action
        int slot = -1;        // ligne de partie : emplacement (0 : automatique)
    };
    // Résumé d'un emplacement de partie (relu en ouvrant les pages).
    struct SlotInfo {
        bool used = false;
        bool otherMap = false;
        long long date = 0;
        std::string summary;  // « Bolceston · 1 h 05 · 30/11 21:05 »
    };
    void refreshSlots();
    struct Layout {
        float scale, x, y, w, rowH, titleY, listY;
        Rectangle row(size_t i) const { return Rectangle{x + 12.0f * scale, listY + rowH * static_cast<float>(i), w - 24.0f * scale, rowH}; }
    };

    std::vector<Item> items(const Settings& s) const;
    Layout layout(size_t count) const;
    Command activate(const Item& item, Settings& s, int direction);
    void goTo(Page page);
    void back();
    void text(const std::string& s, Vector2 at, float size, Color color) const;
    float measure(const std::string& s, float size) const;
    // Colonne de touche sous la souris sur une ligne de touches (0 ou 1), -1 ailleurs.
    int slotAt(const Layout& l, size_t row, Vector2 mouse) const;

    void drawTitle(float k) const;   // « Evernight » au-dessus du menu (écran titre)

    void sound(Sfx sfx, float volume = 0.5f) const {
        if (audio_ != nullptr) audio_->play(sfx, volume);
    }

    Audio* audio_ = nullptr;
    Font font_{};
    Font titleFont_{};          // grand titre (lettres capitales seulement)
    bool open_ = false;
    bool title_ = false;        // ouvert depuis l'écran titre (pas de partie en cours)
    bool msaaActive_ = true;
    Page page_ = Page::Main;
    size_t selected_ = 0;
    int slot_ = 0;              // ligne de touches : 1re ou 2e touche
    bool capturing_ = false;    // attend une touche à assigner
    std::string note_;          // message sous la liste (bientôt, touche déplacée...)
    Vector2 lastMouse_{-1.0f, -1.0f};
    std::string map_;
    std::vector<SlotInfo> slots_;   // 0 : automatique, 1 à 3
    int pendingSlot_ = -1;      // partie à écraser / charger : attend une 2e validation
    int commandSlot_ = -1;
};

}  // namespace core
