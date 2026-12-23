#pragma once

#include <array>
#include <string>

namespace core {

class IniFile;

// Actions du joueur qu'on peut assigner à des touches (menu Paramètres >
// Commandes). Échap (menu) et les touches de développement (F2 à F5, V, R,
// T) restent fixes. Ajouter une action : ici, avant Count, et dans
// kActions (controls.cpp), même ordre.
enum class Action {
    Forward,
    Back,
    Left,
    Right,
    Run,
    Jump,
    Map,
    Minimap,
    Lantern,
    MapCenter,   // grande carte : revenir sur soi
    Interact,    // monter dans une barque, en descendre...
    CallHorse,   // appeler son cheval (apprivoisé)
    Inventory,   // ouvrir / fermer l'inventaire
    Journal,     // ouvrir / fermer le journal des quêtes
    Guide,       // montrer le chemin de la quête suivie
    Quick1,      // utiliser l'objet du raccourci 1 (2, 3, 4)
    Quick2,
    Quick3,
    Quick4,
    Attack,      // coup d'arme (ou de poing)
    Block,       // tenue : bouclier levé
    Dodge,       // roulade dans la direction de marche
    Bell,        // sonner la cloche à main
    Count
};

// Touches (deux par action) et réglages de la souris. Les touches sont des
// codes raylib (KEY_*), qui désignent une place sur le clavier QWERTY :
// KEY_W est la touche Z d'un clavier AZERTY. keyName() donne le nom de la
// touche dans la disposition du clavier de l'utilisateur. Les boutons de la
// souris s'assignent aussi : code kMouseBase + MOUSE_BUTTON_* de raylib.
struct Controls {
    static constexpr int kSlots = 2;
    static constexpr int kActionCount = static_cast<int>(Action::Count);
    static constexpr int kMouseBase = 1000;   // codes des boutons de la souris
    static bool isMouse(int key) { return key >= kMouseBase && key < kMouseBase + 7; }

    std::array<std::array<int, kSlots>, kActionCount> keys{};   // 0 = aucune
    float wheelSensitivity = 1.0f;   // multiplie les crans de molette (zoom)
    bool invertWheel = false;

    Controls() { resetKeys(); }
    void resetKeys();

    bool down(Action action) const;      // tenue
    bool pressed(Action action) const;   // enfoncée à cette image
    // Crans de molette de cette image, sensibilité et sens appliqués.
    float wheel() const;

    // Avant d'assigner `key` à `target` : la retire des actions qui ne
    // peuvent pas la partager avec elle ; renvoie la dernière qui l'avait,
    // ou Action::Count. « Carte : revenir sur soi » ne sert que carte
    // ouverte, où l'on ne joue pas : elle peut partager une touche de jeu
    // (Espace sert aussi à sauter).
    Action unbind(int key, Action target);
    static bool canShare(Action a, Action b);

    void read(const IniFile& ini);
    std::string write() const;   // section [controls] pour settings.ini

    static const char* actionName(Action action);   // libellé du menu
    static std::string keyName(int key);            // « Z », « Maj gauche », « Espace »...
    // Touche à montrer pour cette action : la première, sinon la seconde.
    std::string keyName(Action action) const {
        const auto& k = keys[static_cast<size_t>(action)];
        return keyName(k[0] != 0 ? k[0] : k[1]);
    }
};

}  // namespace core
